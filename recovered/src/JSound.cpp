#include "recovered_services.hpp"

#ifdef MAGEBROS_ANALYSIS_TEST
extern "C" HRESULT DirectSoundCreate(const GUID*, IDirectSound**, void*);
#endif

namespace {

constexpr DWORD kDsErrBufferLost = 0x88780096u;
constexpr DWORD kDsBufferCtrlVolume = 0x00000080u;
constexpr DWORD kDsBufferCtrlPan = 0x00000040u;
constexpr DWORD kDsCooperativePriority = 1u;
constexpr DWORD kDsPlayLooping = 1u;

enum : unsigned {
    kDirectSoundRelease = 2,
    kDirectSoundCreateBuffer = 3,
    kDirectSoundSetCooperativeLevel = 6,
    kBufferLock = 11,
    kBufferPlay = 12,
    kBufferSetCurrentPosition = 13,
    kBufferSetVolume = 15,
    kBufferSetPan = 16,
    kBufferStop = 18,
    kBufferUnlock = 19,
    kBufferRestore = 20
};

template<class Result, class... Args>
Result CallCom(void* object, unsigned slot, Args... args) {
    void** vtable = *reinterpret_cast<void***>(object);
    using Method = Result (WINAPI *)(void*, Args...);
    return reinterpret_cast<Method>(vtable[slot])(object, args...);
}

struct PcmWaveFormat {
    WORD formatTag;
    WORD channels;
    DWORD samplesPerSec;
    DWORD averageBytesPerSec;
    WORD blockAlign;
    WORD bitsPerSample;
};

struct DirectSoundBufferDescription {
    DWORD size;
    DWORD flags;
    DWORD bufferBytes;
    DWORD reserved;
    void* waveFormat;
    GUID algorithm;
};

static_assert(sizeof(PcmWaveFormat) == 16, "original PCMWAVEFORMAT size");
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(DirectSoundBufferDescription) == 36, "PDB DirectSound buffer descriptor");
#endif

constexpr DWORD FourCC(char a, char b, char c, char d) {
    return static_cast<DWORD>(static_cast<unsigned char>(a)) |
           (static_cast<DWORD>(static_cast<unsigned char>(b)) << 8) |
           (static_cast<DWORD>(static_cast<unsigned char>(c)) << 16) |
           (static_cast<DWORD>(static_cast<unsigned char>(d)) << 24);
}

void CopyBytes(void* destination, const void* source, DWORD length) {
    BYTE* out = static_cast<BYTE*>(destination);
    const BYTE* in = static_cast<const BYTE*>(source);
    for (DWORD i = 0; i < length; ++i) out[i] = in[i];
}

DWORD ReadU32(const BYTE* bytes) {
    DWORD value;
    CopyBytes(&value, bytes, sizeof(value));
    return value;
}

} // namespace

JSound::JSound(IDirectSound* _lpDSound, char* fileName, WORD id, DWORD _count)
    : lpDSound(_lpDSound), resId(id), count(_count), waveLength(0),
      waveData(nullptr), playIndex(0), volume(1.0f), panFactor(0.0f), bufferList() {
    CreateWaveData(fileName);
}

JSound::JSound(IDirectSound* _lpDSound, WORD _resId, DWORD _count)
    : lpDSound(_lpDSound), resId(_resId), count(_count), waveLength(0),
      waveData(nullptr), playIndex(0), bufferList() {
    // The original resource constructor does not initialize volume or panFactor.
    CreateWaveData(_resId);
}

JSound::~JSound() {
    if (waveData != nullptr) {
        delete[] waveData;
        waveData = nullptr;
    }

    for (DWORD i = 0; i < bufferList.Count(); ++i) {
        void* buffer = bufferList.GetData(i);
        if (buffer != nullptr) {
            CallCom<DWORD>(buffer, kDirectSoundRelease);
        }
    }
    bufferList.Empty();
}

void JSound::SetVolume(float _volume) {
    volume = _volume;
    if (volume > 1.0f) volume = 1.0f;
    if (volume < 0.0f) volume = 0.0f;
}

void JSound::SetPanFactor(float _panFactor) {
    panFactor = _panFactor;
    if (panFactor > 3.0f) panFactor = 3.0f;
    if (panFactor < -3.0f) panFactor = -3.0f;
}

WORD JSound::GetResId() const {
    return resId;
}

void JSound::PlayMono(int looping) {
    if (!(volume <= 0.0f)) {
        void* buffer = bufferList.GetData(playIndex);
        if (buffer != nullptr) {
            CallCom<HRESULT>(buffer, kBufferStop);
            CallCom<HRESULT>(buffer, kBufferSetCurrentPosition, DWORD{0});
            const LONG attenuation = static_cast<LONG>(volume * 10000.0f) - 10000;
            CallCom<HRESULT>(buffer, kBufferSetVolume, attenuation);
            CallCom<HRESULT>(buffer, kBufferSetPan, LONG{0});
            const DWORD flags = looping != 0 ? kDsPlayLooping : 0;
            const HRESULT result = CallCom<HRESULT>(buffer, kBufferPlay, DWORD{0}, DWORD{0}, flags);
            if (result == static_cast<HRESULT>(kDsErrBufferLost)) {
                CallCom<HRESULT>(buffer, kBufferRestore);
                FillDSBuffer();
            }
        }
    }

    playIndex = (playIndex + 1) % count;
}

void JSound::PlayStereo(int looping) {
    if (!(volume <= 0.0f) && !(panFactor <= -3.0f || panFactor >= 3.0f)) {
        void* buffer = bufferList.GetData(playIndex);
        if (buffer != nullptr) {
            CallCom<HRESULT>(buffer, kBufferStop);
            CallCom<HRESULT>(buffer, kBufferSetCurrentPosition, DWORD{0});

            float volumeFactor = 1.0f;
            if (panFactor < -1.0f) {
                volumeFactor = (panFactor + 3.0f) * 0.5f;
            } else if (panFactor > 1.0f) {
                volumeFactor = (3.0f - panFactor) * 0.5f;
            }
            const LONG attenuation = static_cast<LONG>(volume * volumeFactor * 10000.0f) - 10000;
            CallCom<HRESULT>(buffer, kBufferSetVolume, attenuation);

            float panAmount = 0.0f;
            if (panFactor > 0.0f) {
                panAmount = panFactor * 0.5f;
                if (panAmount > 2.0f) panAmount = 2.0f;
                panAmount *= 10000.0f;
            } else if (panFactor < 0.0f) {
                panAmount = -panFactor * 0.5f;
                if (panAmount > 2.0f) panAmount = 2.0f;
                panAmount *= -10000.0f;
            }
            CallCom<HRESULT>(buffer, kBufferSetPan, static_cast<LONG>(panAmount));

            const DWORD flags = looping != 0 ? kDsPlayLooping : 0;
            const HRESULT result = CallCom<HRESULT>(buffer, kBufferPlay, DWORD{0}, DWORD{0}, flags);
            if (result == static_cast<HRESULT>(kDsErrBufferLost)) {
                CallCom<HRESULT>(buffer, kBufferRestore);
                FillDSBuffer();
            }
        }
    }

    playIndex = (playIndex + 1) % count;
}

void JSound::Stop() {
    for (DWORD i = 0; i < bufferList.Count(); ++i) {
        void* buffer = bufferList.GetData(i);
        if (buffer != nullptr) {
            CallCom<HRESULT>(buffer, kBufferStop);
            CallCom<HRESULT>(buffer, kBufferSetCurrentPosition, DWORD{0});
        }
    }
}

void JSound::CreateWaveData(char* fileName) {
    HMMIO file = mmioOpenA(fileName, nullptr, MMIO_ALLOCBUF);

    MMCKINFO riff{};
    riff.fccType = FourCC('W', 'A', 'V', 'E');
    mmioDescend(file, &riff, nullptr, MMIO_FINDRIFF);

    MMCKINFO formatChunk{};
    formatChunk.ckid = FourCC('f', 'm', 't', ' ');
    mmioDescend(file, &formatChunk, &riff, 0);
    BYTE formatBytes[18];
    mmioRead(file, reinterpret_cast<char*>(formatBytes), 0x12);
    mmioAscend(file, &formatChunk, 0);

    MMCKINFO dataChunk{};
    dataChunk.ckid = FourCC('d', 'a', 't', 'a');
    mmioDescend(file, &dataChunk, &riff, MMIO_FINDCHUNK);

    waveLength = dataChunk.cksize;
    waveData = new BYTE[waveLength];
    mmioRead(file, reinterpret_cast<char*>(waveData), static_cast<LONG>(waveLength));

    CreateDSBuffer();
    FillDSBuffer();
}

void JSound::CreateWaveData(WORD _resId) {
    HRSRC resourceInfo = FindResourceA(nullptr, MAKEINTRESOURCEA(_resId), "WAVE");
    HGLOBAL resource = LoadResource(nullptr, resourceInfo);
    const BYTE* riff = static_cast<const BYTE*>(LockResource(resource));

    const DWORD riffLength = ReadU32(riff + 4);
    const BYTE* cursor = riff + 12;
    const BYTE* riffEnd = riff + riffLength + 8;
    const BYTE* formatData = nullptr;
    const BYTE* data = nullptr;
    DWORD dataLength = 0;

    while (cursor < riffEnd) {
        const DWORD chunkId = ReadU32(cursor);
        const DWORD chunkLength = ReadU32(cursor + 4);
        const BYTE* payload = cursor + 8;
        if (chunkId == FourCC('f', 'm', 't', ' ') && formatData == nullptr) {
            formatData = payload;
        }
        if (chunkId == FourCC('d', 'a', 't', 'a') && data == nullptr) {
            data = payload;
            dataLength = chunkLength;
        }
        cursor = payload + ((chunkLength + 1u) & ~1u);
        if (formatData != nullptr && data != nullptr) break;
    }

    waveLength = dataLength;
    waveData = new BYTE[waveLength];
    CopyBytes(waveData, data, waveLength);
    CreateDSBuffer();
    FillDSBuffer();
}

void JSound::CreateDSBuffer() {
    PcmWaveFormat format{};
    format.formatTag = 1;
    format.channels = 1;
    format.samplesPerSec = 0x5622;
    format.averageBytesPerSec = 0x5622;
    format.blockAlign = 1;
    format.bitsPerSample = 8;

    DirectSoundBufferDescription description{};
    description.size = sizeof(description);
    description.flags = kDsBufferCtrlVolume | kDsBufferCtrlPan;
    description.bufferBytes = waveLength;
    description.waveFormat = &format;

    for (DWORD i = 0; i < count; ++i) {
        void* buffer = nullptr;
        CallCom<HRESULT>(lpDSound, kDirectSoundCreateBuffer, &description, &buffer, static_cast<void*>(nullptr));
        bufferList.Append(buffer);
    }
}

void JSound::FillDSBuffer() {
    for (DWORD i = 0; i < bufferList.Count(); ++i) {
        void* buffer = bufferList.GetData(i);
        if (buffer == nullptr) continue;

        void* firstRegion = nullptr;
        DWORD firstLength = 0;
        void* secondRegion = nullptr;
        DWORD secondLength = 0;
        HRESULT result = CallCom<HRESULT>(buffer, kBufferLock, DWORD{0}, waveLength,
                                          &firstRegion, &firstLength,
                                          &secondRegion, &secondLength, DWORD{0});
        if (result == static_cast<HRESULT>(kDsErrBufferLost)) {
            CallCom<HRESULT>(buffer, kBufferRestore);
            result = CallCom<HRESULT>(buffer, kBufferLock, DWORD{0}, waveLength,
                                      &firstRegion, &firstLength,
                                      &secondRegion, &secondLength, DWORD{0});
        }

        CopyBytes(firstRegion, waveData, firstLength);
        if (secondRegion != nullptr) {
            CopyBytes(secondRegion, waveData + firstLength, secondLength);
        }
        CallCom<HRESULT>(buffer, kBufferUnlock, firstRegion, firstLength,
                         secondRegion, secondLength);
    }
}

JSoundList::JSoundList(HWND _hWind)
    : hWind(_hWind), lpDSound(nullptr), soundArray{} {}

JSoundList::~JSoundList() {
    StopAll();
    for (unsigned i = 0; i < 50; ++i) {
        delete soundArray[i];
        soundArray[i] = nullptr;
    }
    if (lpDSound != nullptr) {
        CallCom<DWORD>(lpDSound, kDirectSoundRelease);
        lpDSound = nullptr;
    }
}

int JSoundList::Create() {
    HRESULT result = DirectSoundCreate(nullptr, &lpDSound, nullptr);
    if (result < 0) {
        lpDSound = nullptr;
        return 0;
    }

    result = CallCom<HRESULT>(lpDSound, kDirectSoundSetCooperativeLevel,
                              hWind, kDsCooperativePriority);
    if (result < 0) {
        CallCom<DWORD>(lpDSound, kDirectSoundRelease);
        lpDSound = nullptr;
        return 0;
    }
    return 1;
}

void JSoundList::CreateSound(char* fileName, WORD id, DWORD soundCount) {
    if (lpDSound == nullptr) return;
    const int index = GetNullIndex();
    if (index < 0) return;
    soundArray[index] = new JSound(lpDSound, fileName, id, soundCount);
}

void JSoundList::CreateSound(WORD soundId, DWORD soundCount) {
    if (lpDSound == nullptr) return;
    const int index = GetNullIndex();
    if (index < 0) return;
    soundArray[index] = new JSound(lpDSound, soundId, soundCount);
}

void JSoundList::PlayMono(WORD soundId, float soundVolume, int looping) {
    if (lpDSound == nullptr) return;
    const int index = FindIndexOfResId(soundId);
    if (index < 0) return;
    soundArray[index]->SetVolume(soundVolume);
    soundArray[index]->PlayMono(looping);
}

void JSoundList::PlayStereo(WORD soundId, float soundPan, float soundVolume, int looping) {
    if (lpDSound == nullptr) return;
    const int index = FindIndexOfResId(soundId);
    if (index < 0) return;
    soundArray[index]->SetVolume(soundVolume);
    soundArray[index]->SetPanFactor(soundPan);
    soundArray[index]->PlayStereo(looping);
}

void JSoundList::Stop(WORD soundId) {
    if (lpDSound == nullptr) return;
    const int index = FindIndexOfResId(soundId);
    if (index >= 0) soundArray[index]->Stop();
}

void JSoundList::StopAll() {
    for (unsigned i = 0; i < 50; ++i) {
        if (soundArray[i] != nullptr) soundArray[i]->Stop();
    }
}

int JSoundList::GetNullIndex() const {
    for (int i = 0; i < 50; ++i) {
        if (soundArray[i] == nullptr) return i;
    }
    return -1;
}

int JSoundList::FindIndexOfResId(WORD soundId) const {
    for (int i = 0; i < 50; ++i) {
        if (soundArray[i] != nullptr && soundArray[i]->GetResId() == soundId) return i;
    }
    return -1;
}
