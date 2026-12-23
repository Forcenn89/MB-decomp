#include "music_converter.hpp"

#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfobjects.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <cwchar>
#include <iterator>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

#define TSF_IMPLEMENTATION
#include "tsf.h"

namespace magebros::vulkan {
namespace {
using Microsoft::WRL::ComPtr;
constexpr UINT kSoundFontResource = 1820;
constexpr int kSampleRate = 44100;
constexpr int kChannels = 2;
constexpr int kFramesPerBlock = 4096;
constexpr int kMp3Bitrate = 192000;

struct MidiEvent {
    std::uint64_t tick = 0;
    std::uint64_t order = 0;
    std::uint8_t status = 0, first = 0, second = 0;
    bool tempo = false;
    std::uint32_t microsecondsPerQuarter = 500000;
};
struct MidiTrack {
    std::vector<MidiEvent> events;
    std::uint64_t lastTick = 0;
};

std::uint16_t Read16(const std::vector<std::uint8_t>& data, std::size_t offset) {
    if (offset + 2 > data.size()) throw std::runtime_error("Truncated MIDI header.");
    return static_cast<std::uint16_t>((data[offset] << 8) | data[offset + 1]);
}
std::uint32_t Read32(const std::vector<std::uint8_t>& data, std::size_t offset) {
    if (offset + 4 > data.size()) throw std::runtime_error("Truncated MIDI chunk.");
    return (static_cast<std::uint32_t>(data[offset]) << 24) |
           (static_cast<std::uint32_t>(data[offset + 1]) << 16) |
           (static_cast<std::uint32_t>(data[offset + 2]) << 8) |
            static_cast<std::uint32_t>(data[offset + 3]);
}
std::uint32_t ReadVariable(const std::vector<std::uint8_t>& data, std::size_t& offset, std::size_t end) {
    std::uint32_t value = 0;
    for (unsigned count = 0; count < 4; ++count) {
        if (offset >= end) throw std::runtime_error("Truncated MIDI variable-length value.");
        const auto byte = data[offset++];
        value = (value << 7) | (byte & 0x7fu);
        if (!(byte & 0x80u)) return value;
    }
    throw std::runtime_error("Invalid MIDI variable-length value.");
}
std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) throw std::runtime_error("Cannot open " + path.filename().string() + ".");
    const auto length = input.tellg();
    if (length < 14 || static_cast<std::uint64_t>(length) > 128u * 1024u * 1024u)
        throw std::runtime_error("MIDI file size is invalid.");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    input.seekg(0);
    input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!input) throw std::runtime_error("Cannot read the MIDI file.");
    return bytes;
}
std::vector<MidiTrack> ParseMidi(const std::vector<std::uint8_t>& data, std::uint16_t& ppqn) {
    if (data.size() < 14 || std::memcmp(data.data(), "MThd", 4) != 0)
        throw std::runtime_error("The input is not a Standard MIDI file.");
    const auto headerLength = Read32(data, 4);
    if (headerLength < 6 || 8u + headerLength > data.size()) throw std::runtime_error("Invalid MIDI header.");
    const auto format = Read16(data, 8);
    const auto trackCount = Read16(data, 10);
    const auto division = Read16(data, 12);
    if (format > 1 || trackCount == 0 || (division & 0x8000u) || !(division & 0x7fffu))
        throw std::runtime_error("Only PPQN Standard MIDI formats 0 and 1 are supported.");
    ppqn = static_cast<std::uint16_t>(division & 0x7fffu);
    std::size_t offset = 8u + headerLength;
    std::uint64_t eventOrder = 0;
    std::vector<MidiTrack> tracks;
    tracks.reserve(trackCount);
    for (unsigned trackIndex = 0; trackIndex < trackCount; ++trackIndex) {
        if (offset + 8 > data.size() || std::memcmp(data.data() + offset, "MTrk", 4) != 0)
            throw std::runtime_error("Missing MIDI track chunk.");
        const auto length = Read32(data, offset + 4);
        offset += 8;
        if (length > data.size() - offset) throw std::runtime_error("Truncated MIDI track.");
        const std::size_t end = offset + length;
        MidiTrack track;
        std::uint64_t tick = 0;
        std::uint8_t runningStatus = 0;
        while (offset < end) {
            tick += ReadVariable(data, offset, end);
            if (offset >= end) throw std::runtime_error("Truncated MIDI event.");
            std::uint8_t status = data[offset];
            if (status & 0x80u) {
                ++offset;
                if (status >= 0x80u && status <= 0xefu) runningStatus = status;
                else runningStatus = 0;
            } else {
                if (runningStatus < 0x80u || runningStatus > 0xefu)
                    throw std::runtime_error("Invalid MIDI running status.");
                status = runningStatus;
            }
            if (status == 0xffu) {
                if (offset >= end) throw std::runtime_error("Truncated MIDI meta event.");
                const auto type = data[offset++];
                const auto metaLength = ReadVariable(data, offset, end);
                if (metaLength > end - offset) throw std::runtime_error("Truncated MIDI meta data.");
                if (type == 0x51u && metaLength == 3) {
                    const auto tempo = (static_cast<std::uint32_t>(data[offset]) << 16) |
                                       (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
                                        static_cast<std::uint32_t>(data[offset + 2]);
                    if (!tempo) throw std::runtime_error("MIDI tempo cannot be zero.");
                    track.events.push_back({tick, eventOrder++, 0, 0, 0, true, tempo});
                }
                offset += metaLength;
                if (type == 0x2fu) break;
                continue;
            }
            if (status == 0xf0u || status == 0xf7u) {
                const auto sysexLength = ReadVariable(data, offset, end);
                if (sysexLength > end - offset) throw std::runtime_error("Truncated MIDI system-exclusive event.");
                offset += sysexLength;
                continue;
            }
            if (status < 0x80u || status > 0xefu) throw std::runtime_error("Unsupported MIDI system event.");
            const auto kind = status & 0xf0u;
            const unsigned dataBytes = (kind == 0xc0u || kind == 0xd0u) ? 1u : 2u;
            if (offset + dataBytes > end) throw std::runtime_error("Truncated MIDI channel event.");
            const std::uint8_t first = data[offset++];
            const std::uint8_t second = dataBytes == 2 ? data[offset++] : std::uint8_t{0};
            if ((first & 0x80u) || (dataBytes == 2 && (second & 0x80u)))
                throw std::runtime_error("Invalid MIDI channel data byte.");
            track.events.push_back({tick, eventOrder++, status, first, second, false, 500000});
        }
        track.lastTick = tick;
        tracks.push_back(std::move(track));
        offset = end;
    }
    return tracks;
}

std::vector<MidiEvent> MergeTracks(const std::vector<MidiTrack>& tracks, std::uint64_t& lastTick) {
    std::vector<MidiEvent> events;
    for (const auto& track : tracks) {
        lastTick = (std::max)(lastTick, track.lastTick);
        events.insert(events.end(), track.events.begin(), track.events.end());
    }
    std::stable_sort(events.begin(), events.end(), [](const auto& a, const auto& b) {
        return a.tick == b.tick ? a.order < b.order : a.tick < b.tick;
    });
    return events;
}

void Check(HRESULT result, const char* message) {
    if (FAILED(result)) throw std::runtime_error(message);
}

class Mp3Writer {
public:
    explicit Mp3Writer(const std::filesystem::path& path) {
        Check(MFCreateSinkWriterFromURL(path.c_str(), nullptr, nullptr, &writer_), "Windows MP3 encoder could not open its output file.");
        ComPtr<IMFMediaType> output;
        Check(MFCreateMediaType(&output), "Cannot create the MP3 output format.");
        Check(output->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), "Cannot set the MP3 media type.");
        Check(output->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_MP3), "Windows does not provide an MP3 encoder.");
        Check(output->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, kChannels), "Cannot set the MP3 channel count.");
        Check(output->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, kSampleRate), "Cannot set the MP3 sample rate.");
        Check(output->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, kMp3Bitrate / 8), "Cannot set the MP3 bitrate.");
        Check(writer_->AddStream(output.Get(), &stream_), "Cannot add the MP3 audio stream.");

        ComPtr<IMFMediaType> input;
        Check(MFCreateMediaType(&input), "Cannot create the PCM input format.");
        Check(input->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), "Cannot set the PCM media type.");
        Check(input->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM), "Cannot set the PCM audio subtype.");
        Check(input->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, kChannels), "Cannot set the PCM channel count.");
        Check(input->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, kSampleRate), "Cannot set the PCM sample rate.");
        Check(input->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16), "Cannot set the PCM bit depth.");
        Check(input->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, kChannels * 2), "Cannot set the PCM block alignment.");
        Check(input->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, kSampleRate * kChannels * 2), "Cannot set the PCM byte rate.");
        Check(input->SetUINT32(MF_MT_AUDIO_CHANNEL_MASK, SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT), "Cannot set the PCM channel mask.");
        Check(writer_->SetInputMediaType(stream_, input.Get(), nullptr), "Windows MP3 encoder rejected the PCM format.");
        Check(writer_->BeginWriting(), "Cannot begin MP3 conversion.");
    }
    void Write(const short* pcm, std::uint32_t frames) {
        if (!frames) return;
        const DWORD bytes = frames * kChannels * sizeof(short);
        ComPtr<IMFSample> sample;
        Check(MFCreateSample(&sample), "Cannot allocate an MP3 input sample.");
        ComPtr<IMFMediaBuffer> buffer;
        Check(MFCreateMemoryBuffer(bytes, &buffer), "Cannot allocate a PCM buffer.");
        BYTE* destination = nullptr; DWORD maximum = 0;
        Check(buffer->Lock(&destination, &maximum, nullptr), "Cannot lock a PCM buffer.");
        if (maximum < bytes) {
            buffer->Unlock();
            throw std::runtime_error("The PCM buffer is too small.");
        }
        std::memcpy(destination, pcm, bytes);
        Check(buffer->Unlock(), "Cannot unlock a PCM buffer.");
        Check(buffer->SetCurrentLength(bytes), "Cannot finalize a PCM buffer.");
        Check(sample->AddBuffer(buffer.Get()), "Cannot attach a PCM buffer.");
        Check(sample->SetSampleTime(sampleTime_), "Cannot timestamp an MP3 sample.");
        const LONGLONG duration = static_cast<LONGLONG>(frames) * 10000000ll / kSampleRate;
        Check(sample->SetSampleDuration(duration), "Cannot set an MP3 sample duration.");
        Check(writer_->WriteSample(stream_, sample.Get()), "The MP3 encoder failed while writing audio.");
        sampleTime_ += duration;
    }
    void Finalize() { Check(writer_->Finalize(), "Cannot finish the MP3 file."); }
private:
    ComPtr<IMFSinkWriter> writer_;
    DWORD stream_ = 0;
    LONGLONG sampleTime_ = 0;
};

void RenderAndWrite(tsf* synth, Mp3Writer& writer, std::uint64_t frames) {
    std::vector<short> pcm(static_cast<std::size_t>(kFramesPerBlock) * kChannels);
    while (frames) {
        const auto block = static_cast<std::uint32_t>((std::min<std::uint64_t>)(frames, kFramesPerBlock));
        tsf_render_short(synth, pcm.data(), static_cast<int>(block), 0);
        writer.Write(pcm.data(), block);
        frames -= block;
    }
}

void ApplyEvent(tsf* synth, const MidiEvent& event, std::array<unsigned, 16>& banks) {
    const auto channel = static_cast<int>(event.status & 0x0fu);
    const auto kind = event.status & 0xf0u;
    switch (kind) {
    case 0x80u:
        tsf_channel_note_off(synth, channel, event.first);
        break;
    case 0x90u:
        if (event.second) (void)tsf_channel_note_on(synth, channel, event.first, event.second / 127.0f);
        else tsf_channel_note_off(synth, channel, event.first);
        break;
    case 0xb0u:
        if (event.first == 0) banks[channel] = (event.second << 7) | (banks[channel] & 0x7fu);
        else if (event.first == 32) banks[channel] = (banks[channel] & 0x3f80u) | event.second;
        (void)tsf_channel_midi_control(synth, channel, event.first, event.second);
        if (event.first == 0 || event.first == 32) (void)tsf_channel_set_bank(synth, channel, static_cast<int>(banks[channel]));
        break;
    case 0xc0u:
        (void)tsf_channel_set_bank_preset(synth, channel, static_cast<int>(banks[channel]), event.first);
        break;
    case 0xe0u:
        (void)tsf_channel_set_pitchwheel(synth, channel, event.first | (event.second << 7));
        break;
    default:
        break;
    }
}

void ConvertMidi(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath,
                 tsf* synth) {
    const auto byteCount = std::filesystem::file_size(inputPath);
    if (byteCount != std::numeric_limits<std::uint64_t>::max() && byteCount > 128u * 1024u * 1024u)
        throw std::runtime_error("MIDI file is larger than the supported limit.");
    const auto data = ReadFile(inputPath);
    std::uint16_t ppqn = 0;
    const auto tracks = ParseMidi(data, ppqn);
    std::uint64_t lastTick = 0;
    const auto events = MergeTracks(tracks, lastTick);
    if (events.empty()) throw std::runtime_error("The MIDI file contains no playable events.");

    auto tempWriter = std::make_unique<Mp3Writer>(outputPath);
    std::array<unsigned, 16> banks{};
    tsf_reset(synth);
    for (int channel = 0; channel < 16; ++channel) {
        banks[channel] = channel == 9 ? 128u : 0u;
        (void)tsf_channel_set_bank_preset(synth, channel, static_cast<int>(banks[channel]), 0);
    }
    std::uint64_t renderedFrames = 0, previousTick = 0;
    long double exactFrames = 0.0L;
    std::uint32_t tempo = 500000;
    for (std::size_t i = 0; i < events.size();) {
        const auto tick = events[i].tick;
        const auto delta = tick - previousTick;
        exactFrames += static_cast<long double>(delta) * tempo * kSampleRate /
                       (static_cast<long double>(ppqn) * 1000000.0L);
        const auto targetFrames = static_cast<std::uint64_t>(exactFrames);
        RenderAndWrite(synth, *tempWriter, targetFrames - renderedFrames);
        renderedFrames = targetFrames;
        while (i < events.size() && events[i].tick == tick) {
            if (events[i].tempo) tempo = events[i].microsecondsPerQuarter;
            else ApplyEvent(synth, events[i], banks);
            ++i;
        }
        previousTick = tick;
    }
    if (lastTick > previousTick) {
        exactFrames += static_cast<long double>(lastTick - previousTick) * tempo * kSampleRate /
                       (static_cast<long double>(ppqn) * 1000000.0L);
        const auto targetFrames = static_cast<std::uint64_t>(exactFrames);
        RenderAndWrite(synth, *tempWriter, targetFrames - renderedFrames);
        renderedFrames = targetFrames;
    }
    tsf_note_off_all(synth);
    RenderAndWrite(synth, *tempWriter, static_cast<std::uint64_t>(kSampleRate) * 2u);
    tempWriter->Finalize();
}

tsf* LoadEmbeddedSoundFont() {
    const auto module = GetModuleHandleW(nullptr);
    const auto resource = FindResourceW(module, MAKEINTRESOURCEW(kSoundFontResource), MAKEINTRESOURCEW(10));
    if (!resource) throw std::runtime_error("The built-in General MIDI sound bank is missing.");
    const auto size = SizeofResource(module, resource);
    if (!size || size > static_cast<DWORD>((std::numeric_limits<int>::max)()))
        throw std::runtime_error("The built-in General MIDI sound bank has an invalid size.");
    const auto loaded = LoadResource(module, resource);
    const auto data = loaded ? LockResource(loaded) : nullptr;
    if (!data) throw std::runtime_error("Cannot read the built-in General MIDI sound bank.");
    auto* synth = tsf_load_memory(data, static_cast<int>(size));
    if (!synth) throw std::runtime_error("TinySoundFont could not load the built-in General MIDI sound bank.");
    tsf_set_output(synth, TSF_STEREO_INTERLEAVED, kSampleRate, -3.0f);
    if (!tsf_set_max_voices(synth, 128)) {
        tsf_close(synth);
        throw std::runtime_error("Cannot allocate the MIDI synthesizer voices.");
    }
    return synth;
}

std::filesystem::path FindMidi(const std::filesystem::path& folder, unsigned number) {
    wchar_t name[24]{};
    std::swprintf(name, std::size(name), L"Music%02u.mid", number);
    auto path = folder / name;
    if (std::filesystem::exists(path)) return path;
    std::swprintf(name, std::size(name), L"Music%02u.midi", number);
    path = folder / name;
    if (std::filesystem::exists(path)) return path;
    return folder / (L"Music" + std::wstring(number < 10 ? L"0" : L"") + std::to_wstring(number) + L".mid");
}

} // namespace

bool ConvertGameMusic(const std::filesystem::path& assetDirectory, std::string& error) {
    const auto appDirectory = assetDirectory.parent_path();
    const auto outputDirectory = appDirectory / L"Enhanced" / L"music";
    const auto stagingDirectory = appDirectory / L"Enhanced" / L".music-conversion";
    const auto inputDirectory = assetDirectory / L"midi";
    try {
        std::filesystem::create_directories(outputDirectory);
        std::error_code ignored;
        std::filesystem::remove_all(stagingDirectory, ignored);
        std::filesystem::create_directories(stagingDirectory);
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(com)) throw std::runtime_error("Cannot initialize Windows audio services.");
        const bool uninitializeCom = com == S_OK || com == S_FALSE;
        struct ComScope { bool active; ~ComScope() { if (active) CoUninitialize(); } } comScope{uninitializeCom};
        Check(MFStartup(MF_VERSION, MFSTARTUP_FULL), "Cannot start Windows Media Foundation.");
        struct MfScope { ~MfScope() { MFShutdown(); } } mfScope;
        std::unique_ptr<tsf, decltype(&tsf_close)> synth(LoadEmbeddedSoundFont(), &tsf_close);
        for (unsigned number = 1; number <= 6; ++number) {
            const auto source = FindMidi(inputDirectory, number);
            if (!std::filesystem::exists(source))
                throw std::runtime_error("Missing source track " + source.filename().string() + ". Re-import the original game assets.");
            wchar_t outputName[32]{};
            std::swprintf(outputName, std::size(outputName), L"Music%02u.mp3", number);
            ConvertMidi(source, stagingDirectory / outputName, synth.get());
        }
        for (unsigned number = 1; number <= 6; ++number) {
            wchar_t outputName[32]{};
            std::swprintf(outputName, std::size(outputName), L"Music%02u.mp3", number);
            const auto staged = stagingDirectory / outputName;
            const auto output = outputDirectory / outputName;
            if (!MoveFileExW(staged.c_str(), output.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                throw std::runtime_error("Cannot save " + output.filename().string() + ".");
            }
        }
        std::filesystem::remove_all(stagingDirectory, ignored);
        error.clear();
        return true;
    } catch (const std::exception& e) {
        std::error_code ignored;
        std::filesystem::remove_all(stagingDirectory, ignored);
        error = e.what();
        return false;
    }
}

} // namespace magebros::vulkan
