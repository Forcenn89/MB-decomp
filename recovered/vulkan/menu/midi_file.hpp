#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>
namespace magebros::vulkan::midi_file {
struct MidiEvent {
    std::uint64_t tick = 0;
    std::uint64_t order = 0;
    std::uint8_t status = 0, first = 0, second = 0;
    bool tempo = false;
    std::uint32_t microsecondsPerQuarter = 500000;
    std::vector<std::uint8_t> sysex;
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
                if(sysexLength>60000)throw std::runtime_error("MIDI system-exclusive event too large.");
                MidiEvent event{};event.tick=tick;event.order=eventOrder++;event.status=status;
                if(status==0xf0u)event.sysex.push_back(status);
                event.sysex.insert(event.sysex.end(),data.begin()+offset,data.begin()+offset+sysexLength);
                if(!event.sysex.empty())track.events.push_back(std::move(event));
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

} // namespace magebros::vulkan::midi_file
