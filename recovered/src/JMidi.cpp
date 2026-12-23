#include "recovered_services.hpp"
#include "recovered_map.hpp"
#include "startup_diagnostics.hpp"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <cwchar>
#include <thread>
#include <utility>
#include <chrono>
#if defined(_WIN32) && !defined(MAGEBROS_ANALYSIS_TEST) && defined(MAGEBROS_VULKAN_MENU_ONLY)
#include <objbase.h>
#include "../vulkan/menu/isolated_music.hpp"
#endif

#ifdef MAGEBROS_ANALYSIS_TEST
extern "C" UINT WINAPI mciGetDeviceIDA(const char*);
#endif

namespace recovered_midi_detail {
constexpr char kCloseMidi[] = "close MUSIC";
constexpr char kPlayFromStart[] = "play MUSIC from 0 notify";
constexpr char kPause[] = "pause MUSIC";
// MCISEQ does not implement resume; without a from-position play continues
// at the current position and requests a new completion notification.
constexpr char kResume[] = "play MUSIC notify";

inline int send(const char* command, HWND callbackWindow = nullptr) {
    return mciSendStringA(command, nullptr, 0, callbackWindow) == 0 ? 1 : 0;
}

int OpenMidi(const char* fileName) {
    if (!fileName) return 0;
    const std::string command = std::string("open ") + fileName +
                                " type sequencer alias MUSIC";
    (void)send(kCloseMidi);
    return send(command.c_str());
}

int OpenMidi(const wchar_t* fileName) {
    if (!fileName) return 0;
    const std::wstring command = std::wstring(L"open \"") + fileName +
                                 L"\" type sequencer alias MUSIC";
#ifdef MAGEBROS_ANALYSIS_TEST
    // Portable checks model the WinMM queue using ASCII command strings.
    (void)send(kCloseMidi);
    return send(std::string(command.begin(), command.end()).c_str());
#else
    (void)mciSendStringW(L"close MUSIC", nullptr, 0, nullptr);
    return mciSendStringW(command.c_str(), nullptr, 0, nullptr) == 0 ? 1 : 0;
#endif
}

int OpenMp3(const wchar_t* fileName) {
    if (!fileName) return 0;
    const std::wstring command = std::wstring(L"open \"") + fileName +
                                 L"\" type mpegvideo alias MUSIC";
#ifdef MAGEBROS_ANALYSIS_TEST
    (void)send(kCloseMidi);
    return send(std::string(command.begin(), command.end()).c_str());
#else
    (void)mciSendStringW(L"close MUSIC", nullptr, 0, nullptr);
    return mciSendStringW(command.c_str(), nullptr, 0, nullptr) == 0 ? 1 : 0;
#endif
}

int SetMp3Volume(int percent) {
    const auto command = std::string("setaudio MUSIC volume to ") +
                         std::to_string((std::clamp)(percent, 0, 100) * 10);
    return send(command.c_str());
}
} // namespace recovered_midi_detail

// MCI may take seconds to open the system MIDI synthesizer. Keep every MCI
// operation on one worker, so the game thread can render and process input.
// The original list of file names is accessed only by the game thread.
struct JMidiState {
    enum class Action { Play, Stop, Pause, Resume, Replay, Volume };
    struct Command {
        Action action;
        int index = -1;
        DWORD notificationDeviceId = 0;
        std::wstring path;
        std::wstring fallbackPath;
        int volumePercent = 100;
    };

    HWND window;
    std::unique_ptr<JStringList> files;
    std::mutex mutex;
    std::condition_variable ready;
    std::deque<Command> queue;
    bool stopping = false;
    // These fields are used exclusively by the worker thread.
    bool paused = false;
    int activeIndex = -1;
    bool activeIsMp3 = false;
    UINT activeDeviceId = 0;
    int volumePercent = 100;
    std::wstring musicDirectory;
    std::wstring enhancedMusicDirectory;
#ifdef _WIN32
    UINT volumeDeviceId = MIDI_MAPPER;
    DWORD originalDeviceVolume = 0;
    bool originalDeviceVolumeSaved = false;
#endif
    std::thread worker; // declared last: all other state exists before it starts

#ifdef _WIN32
    static HMIDIOUT VolumeHandle(UINT deviceId) {
        return reinterpret_cast<HMIDIOUT>(static_cast<UINT_PTR>(deviceId));
    }

    bool GetActiveOutputDevice(UINT& deviceId) const {
        const UINT midiDevice = mciGetDeviceIDA("MUSIC");
        if (!midiDevice) return false;
        MCI_STATUS_PARMS status{};
        status.dwItem = MCI_SEQ_STATUS_PORT;
        if (mciSendCommandA(midiDevice, MCI_STATUS, MCI_STATUS_ITEM,
                            reinterpret_cast<DWORD_PTR>(&status)) != 0) return false;
        const DWORD port = static_cast<DWORD>(status.dwReturn);
        deviceId = static_cast<UINT>(port);
        if ((port & 0xffffu) == 0xffffu) deviceId = MIDI_MAPPER;
        MIDIOUTCAPSA caps{};
        return midiOutGetDevCapsA(static_cast<UINT_PTR>(deviceId), &caps, sizeof(caps)) == MMSYSERR_NOERROR &&
               (caps.dwSupport & MIDICAPS_VOLUME) != 0;
    }

    void RestoreVolume() {
        if (!originalDeviceVolumeSaved) return;
        (void)midiOutSetVolume(VolumeHandle(volumeDeviceId), originalDeviceVolume);
        originalDeviceVolumeSaved = false;
    }

    void ApplyVolume() {
        if (activeIndex < 0 || (volumePercent == 100 && !originalDeviceVolumeSaved)) return;
        UINT deviceId = MIDI_MAPPER;
        if (!GetActiveOutputDevice(deviceId)) return;
        if (originalDeviceVolumeSaved && deviceId != volumeDeviceId) RestoreVolume();
        if (!originalDeviceVolumeSaved) {
            if (midiOutGetVolume(VolumeHandle(deviceId), &originalDeviceVolume) != MMSYSERR_NOERROR) return;
            volumeDeviceId = deviceId;
            originalDeviceVolumeSaved = true;
        }
        const DWORD left = originalDeviceVolume & 0xffffu;
        const DWORD right = (originalDeviceVolume >> 16) & 0xffffu;
        const DWORD scaledLeft = (left * static_cast<DWORD>(volumePercent) + 50u) / 100u;
        const DWORD scaledRight = (right * static_cast<DWORD>(volumePercent) + 50u) / 100u;
        (void)midiOutSetVolume(VolumeHandle(volumeDeviceId), (scaledRight << 16) | scaledLeft);
    }
#endif

    explicit JMidiState(HWND hwnd)
        : window(hwnd), files(std::make_unique<JStringList>()),
          worker(&JMidiState::Run, this) {}

    ~JMidiState() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            queue.clear();
        }
        ready.notify_one();
        if (worker.joinable()) worker.join();
    }

    void Enqueue(Command command) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stopping) return;
            queue.push_back(std::move(command));
        }
        ready.notify_one();
    }

    void SetMusicDirectory(const wchar_t* directory) {
        std::lock_guard<std::mutex> lock(mutex);
        musicDirectory = directory ? directory : L"";
    }

    void SetEnhancedMusicDirectory(const wchar_t* directory) {
        std::lock_guard<std::mutex> lock(mutex);
        enhancedMusicDirectory = directory ? directory : L"";
    }

    std::pair<std::wstring, std::wstring> ResolveMusicPaths(const char* filename) {
        if (!filename) return {};
        std::wstring midiDirectory, mp3Directory;
        {
            std::lock_guard<std::mutex> lock(mutex);
            midiDirectory = musicDirectory;
            mp3Directory = enhancedMusicDirectory;
        }
        std::wstring filenameWide;
        for (const char* character = filename; character && *character; ++character)
            filenameWide.push_back(static_cast<unsigned char>(*character));
        std::wstring midiPath = midiDirectory;
        if (midiPath.empty()) {
            const JString full = ConvertToFullPath(JString(filename), 0);
#ifdef MAGEBROS_ANALYSIS_TEST
            midiPath = std::wstring(full.c_str(), full.c_str() + std::char_traits<char>::length(full.c_str()));
#else
            const int count = MultiByteToWideChar(CP_ACP, 0, full.c_str(), -1, nullptr, 0);
            if (count <= 1) return {};
            midiPath.resize(static_cast<std::size_t>(count));
            MultiByteToWideChar(CP_ACP, 0, full.c_str(), -1, midiPath.data(), count);
            midiPath.resize(static_cast<std::size_t>(count - 1));
#endif
        } else {
            if (midiPath.back() != L'\\' && midiPath.back() != L'/') midiPath.push_back(L'\\');
            midiPath += filenameWide;
        }
        if (mp3Directory.empty()) return {{}, std::move(midiPath)};
        if (mp3Directory.back() != L'\\' && mp3Directory.back() != L'/') mp3Directory.push_back(L'\\');
        std::wstring mp3Name = std::move(filenameWide);
        const auto extension = mp3Name.find_last_of(L'.');
        if (extension != std::wstring::npos) mp3Name.resize(extension);
        mp3Name += L".mp3";
        return {mp3Directory + mp3Name, std::move(midiPath)};
    }

    void Run() {
#if defined(_WIN32) && !defined(MAGEBROS_ANALYSIS_TEST) && defined(MAGEBROS_VULKAN_MENU_ONLY)
        const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        {
            magebros::vulkan::IsolatedMusic player;
            Command requested{};
            bool hasRequest=false;
            auto retryAt=std::chrono::steady_clock::time_point::min();
            auto tryOpen=[&](){
                if(!hasRequest)return;
                player.Close();activeIndex=-1;
                if((!requested.path.empty()&&player.OpenMp3(requested.path))||
                   (!requested.fallbackPath.empty()&&player.OpenMidi(requested.fallbackPath))){
                    bool superseded=false;
                    {std::lock_guard<std::mutex> lock(mutex);
                     superseded=stopping||std::any_of(queue.begin(),queue.end(),[&](const Command& next){
                        return next.action==Action::Stop||(next.action==Action::Play&&next.index!=requested.index);
                     });}
                    if(superseded){player.Close();}
                    else {activeIndex=requested.index;startup_diagnostics::Mark("music.isolated.playing");}
                }else startup_diagnostics::Mark("music.isolated.failed");
                retryAt=std::chrono::steady_clock::now()+std::chrono::seconds(1);
            };
            for(;;){
                Command command{};bool have=false;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    ready.wait_for(lock,std::chrono::milliseconds(25),[this]{return stopping||!queue.empty();});
                    if(stopping)break;
                    if(!queue.empty()){command=std::move(queue.front());queue.pop_front();have=true;}
                }
                if(have)switch(command.action){
                case Action::Play:
                    if(command.index==activeIndex)break;
                    requested=std::move(command);hasRequest=true;tryOpen();break;
                case Action::Stop:hasRequest=false;player.Close();activeIndex=-1;break;
                case Action::Pause:player.Pause();break;
                case Action::Resume:player.Resume();break;
                case Action::Replay:break;
                case Action::Volume:player.SetVolume(command.volumePercent);break;
                }
                if(activeIndex>=0&&!player.Poll()){
                    activeIndex=-1;
                    retryAt=std::chrono::steady_clock::now()+std::chrono::seconds(1);
                    startup_diagnostics::Mark("music.isolated.interrupted");
                }
                if(hasRequest&&activeIndex<0&&std::chrono::steady_clock::now()>=retryAt)tryOpen();
            }
            player.Close();
        }
        if(SUCCEEDED(com))CoUninitialize();
#else
        for (;;) {
            Command command;
            {
                std::unique_lock<std::mutex> lock(mutex);
                ready.wait(lock, [this] { return stopping || !queue.empty(); });
                if (stopping) break;
                command = std::move(queue.front());
                queue.pop_front();
            }
            switch (command.action) {
            case Action::Play: {
                if (command.index == activeIndex) break;
#ifdef _WIN32
                RestoreVolume();
#endif
                activeIndex = -1;
                activeIsMp3 = false;
                activeDeviceId = 0;
                (void)StopMidi();
                startup_diagnostics::Mark("midi.worker.play.begin");
                bool openedAsMp3 = !command.path.empty() &&
                                   recovered_midi_detail::OpenMp3(command.path.c_str()) != 0;
                const bool opened = openedAsMp3 || (!command.fallbackPath.empty() &&
                    recovered_midi_detail::OpenMidi(command.fallbackPath.c_str()) != 0);
                if (!opened) {
                    startup_diagnostics::Mark("midi.worker.play.failed");
                    break;
                }
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    const bool superseded = stopping || std::any_of(queue.begin(), queue.end(),
                        [&command](const Command& next) {
                            return next.action == Action::Stop ||
                                (next.action == Action::Play && next.index != command.index);
                        });
                    if (superseded) {
                        // Close outside the lock so input and shutdown never wait for MCI.
                        command.index = -1;
                    }
                }
                if (command.index < 0) {
                    (void)StopMidi();
                    startup_diagnostics::Mark("midi.worker.play.cancelled");
                    break;
                }
                bool started = recovered_midi_detail::send(recovered_midi_detail::kPlayFromStart, window) != 0;
                if (!started && openedAsMp3 && !command.fallbackPath.empty()) {
                    (void)StopMidi();
                    openedAsMp3 = false;
                    if (recovered_midi_detail::OpenMidi(command.fallbackPath.c_str()))
                        started = recovered_midi_detail::send(recovered_midi_detail::kPlayFromStart, window) != 0;
                }
                if (started) {
                    activeIndex = command.index;
                    activeIsMp3 = openedAsMp3;
                    activeDeviceId = mciGetDeviceIDA("MUSIC");
                    if (paused) (void)PauseMidi();
#ifdef _WIN32
                    if (activeIsMp3) (void)recovered_midi_detail::SetMp3Volume(volumePercent);
                    else ApplyVolume();
#endif
                    startup_diagnostics::Mark("midi.worker.play.end");
                } else {
                    (void)StopMidi();
                    startup_diagnostics::Mark("midi.worker.play.failed");
                }
                break;
            }
            case Action::Stop:
#ifdef _WIN32
                RestoreVolume();
#endif
                activeIndex = -1;
                activeIsMp3 = false;
                activeDeviceId = 0;
                (void)StopMidi();
                break;
            case Action::Pause:
                paused = true;
                if (activeIndex >= 0) (void)PauseMidi();
                break;
            case Action::Resume:
                paused = false;
                if (activeIndex >= 0) (void)ResumeMidi(window);
                break;
            case Action::Replay:
                // A completion message from a previously closed MCI device
                // must not restart whichever track is active now.
                if (activeIndex >= 0 &&
                    (!command.notificationDeviceId || !activeDeviceId ||
                     command.notificationDeviceId == activeDeviceId)) {
                    (void)ReplayMidi(window);
                    if (paused) (void)PauseMidi();
#ifdef _WIN32
                    if (activeIsMp3) (void)recovered_midi_detail::SetMp3Volume(volumePercent);
                    else ApplyVolume();
#endif
                }
                break;
            case Action::Volume:
                volumePercent = std::clamp(command.volumePercent, 0, 100);
                if (activeIndex >= 0 && activeIsMp3)
                    (void)recovered_midi_detail::SetMp3Volume(volumePercent);
#ifdef _WIN32
                if (!activeIsMp3) ApplyVolume();
#endif
                break;
            }
        }
#ifdef _WIN32
        RestoreVolume();
#endif
        (void)StopMidi();
#endif
    }
};

JMidiList::JMidiList(HWND window)
    : hWind(window), reservedPaused(0), reservedCurrentMidiIndex(-1),
      midiState(new JMidiState(window)) {}

JMidiList::~JMidiList() {
    delete midiState; // waits until any in-progress MCI call has returned
    midiState = nullptr;
}

void JMidiList::Append(const char* midiFileName) {
    JString fileName(midiFileName);
    midiState->files->Append(fileName);
}

void JMidiList::SetDirectory(const wchar_t* directory) {
    midiState->SetMusicDirectory(directory);
}

void JMidiList::SetEnhancedMusicDirectory(const wchar_t* directory) {
    midiState->SetEnhancedMusicDirectory(directory);
}

void JMidiList::Play(int index) {
    if (index < 0 || index >= static_cast<int>(midiState->files->Count())) return;
    const auto paths = midiState->ResolveMusicPaths(
        midiState->files->GetString(static_cast<DWORD>(index)).c_str());
    midiState->Enqueue({JMidiState::Action::Play, index, 0, paths.first, paths.second});
}

void JMidiList::Replay() { Replay(0); }

void JMidiList::Replay(DWORD notificationDeviceId) {
    midiState->Enqueue({JMidiState::Action::Replay, -1, notificationDeviceId, {}});
}

void JMidiList::Pause() { midiState->Enqueue({JMidiState::Action::Pause, -1, 0, {}}); }
void JMidiList::Resume() { midiState->Enqueue({JMidiState::Action::Resume, -1, 0, {}}); }
void JMidiList::Stop() { midiState->Enqueue({JMidiState::Action::Stop, -1, 0, {}}); }

void JMidiList::SetVolume(int percent) {
    JMidiState::Command command{JMidiState::Action::Volume, -1, 0, {}};
    command.volumePercent = std::clamp(percent, 0, 100);
    midiState->Enqueue(std::move(command));
}

int PlayMidi(HWND hWnd, const char* fileName) {
    using namespace recovered_midi_detail;
    if (!OpenMidi(fileName)) return 0;
    if (send(kPlayFromStart, hWnd)) return 1;
    (void)send(kCloseMidi);
    return 0;
}

int PauseMidi() { return recovered_midi_detail::send(recovered_midi_detail::kPause); }
int ResumeMidi(HWND hWnd) { return recovered_midi_detail::send(recovered_midi_detail::kResume, hWnd); }
int StopMidi() { return recovered_midi_detail::send(recovered_midi_detail::kCloseMidi); }
int ReplayMidi(HWND hWnd) { return recovered_midi_detail::send(recovered_midi_detail::kPlayFromStart, hWnd); }
