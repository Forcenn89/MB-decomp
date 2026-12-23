#include "platform.hpp"
#include <algorithm>
#include <cstdio>
#include <vector>
namespace {
struct MusicDeleter {void operator()(Mix_Music* music) const noexcept{if(music)Mix_FreeMusic(music);}};
}
struct JMidiState {
    std::vector<std::string> files;
    std::filesystem::path midi,enhanced;
    std::unique_ptr<Mix_Music,MusicDeleter> track;
    int volume=100;
    void Stop(){if(magebros::vulkan::LinuxAudioReady())Mix_HaltMusic();track.reset();}
    void Play(int i){
        if(i<0||static_cast<std::size_t>(i)>=files.size())return;
        Stop();
        if(!magebros::vulkan::LinuxAudioReady())return;
        auto file=std::filesystem::path(files[i]);file.replace_extension(".mp3");
        std::error_code ec;auto candidate=enhanced/file;
        auto attempt=[&](const std::filesystem::path& path){
            track.reset(Mix_LoadMUS(path.c_str()));
            if(!track)return false;
            Mix_VolumeMusic(volume*MIX_MAX_VOLUME/100);
            if(Mix_PlayMusic(track.get(),-1)==0)return true;
            track.reset();return false;
        };
        if(std::filesystem::is_regular_file(candidate,ec)&&attempt(candidate))return;
        if(!attempt(midi/files[i]))std::fprintf(stderr,"Music %s unavailable: %s\n",files[i].c_str(),Mix_GetError());
    }
};
JMidiList::JMidiList(HWND window):hWind(window),reservedPaused(0),reservedCurrentMidiIndex(-1),midiState(new JMidiState){}
JMidiList::~JMidiList(){midiState->Stop();delete midiState;}
void JMidiList::Append(const char* name){midiState->files.emplace_back(name);}
void JMidiList::SetDirectory(const wchar_t* path){midiState->midi=std::filesystem::u8path(magebros::vulkan::Utf8(path));}
void JMidiList::SetEnhancedMusicDirectory(const wchar_t* path){midiState->enhanced=std::filesystem::u8path(magebros::vulkan::Utf8(path));}
void JMidiList::Play(int i){
    if(i<0||static_cast<std::size_t>(i)>=midiState->files.size())return;
    // Menu page constructors request the same title track. Keep its playback
    // position, including when paused, until an explicit Stop or Replay.
    if(i==reservedCurrentMidiIndex&&midiState->track&&magebros::vulkan::LinuxAudioReady()&&
       (Mix_PlayingMusic()||Mix_PausedMusic()))return;
    reservedCurrentMidiIndex=i;reservedPaused=0;midiState->Play(i);
}
void JMidiList::Stop(){midiState->Stop();reservedCurrentMidiIndex=-1;reservedPaused=0;}
void JMidiList::Pause(){if(magebros::vulkan::LinuxAudioReady())Mix_PauseMusic();reservedPaused=1;}
void JMidiList::Resume(){if(magebros::vulkan::LinuxAudioReady())Mix_ResumeMusic();reservedPaused=0;}
void JMidiList::Replay(){
    // Replay is an explicit restart, unlike a repeated Play request.
    if(reservedCurrentMidiIndex>=0){
        reservedPaused=0;
        midiState->Play(reservedCurrentMidiIndex);
    }
}
void JMidiList::Replay(DWORD){Replay();}
void JMidiList::SetVolume(int percent){
    midiState->volume=std::clamp(percent,0,100);
    if(magebros::vulkan::LinuxAudioReady())Mix_VolumeMusic(midiState->volume*MIX_MAX_VOLUME/100);
}
