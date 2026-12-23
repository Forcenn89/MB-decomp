#include "isolated_music.hpp"
#ifdef _WIN32
#include "midi_file.hpp"
#include "midi_channel_volume.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <algorithm>
#include <memory>
#include <vector>
#include <cstring>

namespace magebros::vulkan {
// MIDI uses channel controllers. MP3 gain is applied to decoded PCM samples.
// Neither path writes the Windows audio session or the shared output volume.
class IsolatedMusicEngine {
    struct Chunk {std::vector<DWORD> data;MIDIHDR header{};bool prepared=false;};
    struct AudioChunk {std::vector<BYTE> data;WAVEHDR header{};bool prepared=false;};
    HMIDISTRM midi_=nullptr;
    MidiChannelVolume midiGain_;
    std::vector<std::unique_ptr<Chunk>> chunks_;
    IMFSourceReader* reader_=nullptr;
    HWAVEOUT wave_=nullptr;
    std::vector<std::unique_ptr<AudioChunk>> audioChunks_;
    bool mfStarted_=false;
    int volume_=100;bool paused_=false;
    std::wstring midiPath_;
    unsigned emptyAudioPolls_=0;
    static constexpr DWORD kChunkEvents=1024;
    void UpdateMidiChannels(bool force){
        if(!midi_)return;
        MMTIME time{};time.wType=TIME_TICKS;
        const bool advanced=midiStreamPosition(midi_,&time,sizeof(time))==MMSYSERR_NOERROR&&
                            time.wType==TIME_TICKS&&midiGain_.Advance(time.u.ticks);
        if(!force&&!advanced)return;
        for(unsigned channel=0;channel<16;++channel){
            const DWORD message=0xb0u|channel|(7u<<8)|(midiGain_.Scaled(channel)<<16);
            midiOutShortMsg(reinterpret_cast<HMIDIOUT>(midi_),message);
        }
    }
    bool FillAudio(){
        if(!reader_||!wave_||paused_)return true;
        for(auto& chunk:audioChunks_){
            if(chunk->prepared){
                if(!(chunk->header.dwFlags&WHDR_DONE))continue;
                if(waveOutUnprepareHeader(wave_,&chunk->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR)continue;
                chunk->prepared=false;
            }
            // Decode one MP3 sample at a time. The WinMM buffers are short, so
            // a changed gain applies to music without changing the sound session.
            IMFSample* sample=nullptr;DWORD flags=0;
            HRESULT hr=reader_->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM,0,nullptr,&flags,nullptr,&sample);
            if(SUCCEEDED(hr)&&(flags&MF_SOURCE_READERF_ENDOFSTREAM)&&!sample){
                PROPVARIANT start{};start.vt=VT_I8;start.hVal.QuadPart=0;
                hr=reader_->SetCurrentPosition(GUID_NULL,start);
                if(SUCCEEDED(hr))hr=reader_->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM,0,nullptr,&flags,nullptr,&sample);
            }
            if(FAILED(hr)||(flags&MF_SOURCE_READERF_ERROR)){if(sample)sample->Release();return false;}
            if(!sample)break;
            IMFMediaBuffer* buffer=nullptr;
            hr=sample->ConvertToContiguousBuffer(&buffer);
            if(SUCCEEDED(hr)){
                BYTE* bytes=nullptr;DWORD length=0;
                hr=buffer->Lock(&bytes,nullptr,&length);
                if(SUCCEEDED(hr)){
                    chunk->data.resize(length);
                    std::memcpy(chunk->data.data(),bytes,length);
                    buffer->Unlock();
                }
                buffer->Release();
            }
            sample->Release();
            if(FAILED(hr)||chunk->data.empty()||chunk->data.size()%4)return false;
            auto* samples=reinterpret_cast<std::int16_t*>(chunk->data.data());
            for(std::size_t i=0;i<chunk->data.size()/2;++i){
                const int scaled=(static_cast<int>(samples[i])*volume_)/100;
                samples[i]=static_cast<std::int16_t>(scaled);
            }
            chunk->header={};
            chunk->header.lpData=reinterpret_cast<LPSTR>(chunk->data.data());
            chunk->header.dwBufferLength=static_cast<DWORD>(chunk->data.size());
            if(waveOutPrepareHeader(wave_,&chunk->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR)return false;
            chunk->prepared=true;
            if(waveOutWrite(wave_,&chunk->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){
                waveOutUnprepareHeader(wave_,&chunk->header,sizeof(WAVEHDR));chunk->prepared=false;return false;
            }
        }
        return true;
    }
    bool QueueMidi(){
        for(auto& chunk:chunks_){
            // WinMM reads only dwBytesRecorded bytes of a stream buffer. Restore
            // it for every submission, including when a completed song loops.
            chunk->header.dwBytesRecorded=chunk->header.dwBufferLength;
            if(midiStreamOut(midi_,&chunk->header,sizeof(MIDIHDR))!=MMSYSERR_NOERROR)return false;
        }
        return paused_||midiStreamRestart(midi_)==MMSYSERR_NOERROR;
    }
public:
    ~IsolatedMusicEngine(){Close();}
    void Close(){
        if(wave_){
            waveOutReset(wave_);
            for(auto& c:audioChunks_)if(c->prepared)waveOutUnprepareHeader(wave_,&c->header,sizeof(WAVEHDR));
            waveOutClose(wave_);wave_=nullptr;
        }
        audioChunks_.clear();
        emptyAudioPolls_=0;
        if(reader_){reader_->Release();reader_=nullptr;}
        if(mfStarted_){MFShutdown();mfStarted_=false;}
        if(midi_){
            midiStreamStop(midi_);midiOutReset(reinterpret_cast<HMIDIOUT>(midi_));
            for(auto& c:chunks_)if(c->prepared)midiOutUnprepareHeader(reinterpret_cast<HMIDIOUT>(midi_),&c->header,sizeof(MIDIHDR));
            midiStreamClose(midi_);midi_=nullptr;
        }
        chunks_.clear();
        midiPath_.clear();
        midiGain_.Clear();
    }
    void SetVolume(int value){
        volume_=(std::clamp)(value,0,100);
        midiGain_.SetPercent(volume_);
        UpdateMidiChannels(true);
    }
    void Pause(){paused_=true;if(wave_)waveOutPause(wave_);if(midi_)midiStreamPause(midi_);}
    void Resume(){paused_=false;if(wave_){waveOutRestart(wave_);}if(midi_)midiStreamRestart(midi_);}
    bool OpenMp3(const std::wstring& path){
        Close();
        if(path.empty()||FAILED(MFStartup(MF_VERSION,MFSTARTUP_LITE)))return false;
        mfStarted_=true;
        IMFMediaType* type=nullptr;
        HRESULT hr=MFCreateSourceReaderFromURL(path.c_str(),nullptr,&reader_);
        if(SUCCEEDED(hr))hr=MFCreateMediaType(&type);
        if(SUCCEEDED(hr))hr=type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);
        if(SUCCEEDED(hr))hr=type->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM);
        if(SUCCEEDED(hr))hr=type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2);
        if(SUCCEEDED(hr))hr=type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,44100);
        if(SUCCEEDED(hr))hr=type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16);
        if(SUCCEEDED(hr))hr=type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4);
        if(SUCCEEDED(hr))hr=type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,176400);
        if(SUCCEEDED(hr))hr=reader_->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,nullptr,type);
        if(type)type->Release();
        if(FAILED(hr)){Close();return false;}
        WAVEFORMATEX format{};format.wFormatTag=WAVE_FORMAT_PCM;format.nChannels=2;
        format.nSamplesPerSec=44100;format.wBitsPerSample=16;format.nBlockAlign=4;
        format.nAvgBytesPerSec=176400;
        if(waveOutOpen(&wave_,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){Close();return false;}
        for(int i=0;i<3;++i)audioChunks_.push_back(std::make_unique<AudioChunk>());
        if(!paused_&&!FillAudio()){Close();return false;}
        return true;
    }
    bool OpenMidi(const std::wstring& path){
        Close();
        try{
            std::uint16_t ppqn=0;auto tracks=midi_file::ParseMidi(midi_file::ReadFile(std::filesystem::path(path)),ppqn);
            std::uint64_t last=0;auto events=midi_file::MergeTracks(tracks,last);if(events.empty())return false;
            std::vector<std::vector<DWORD>> encoded(1);
            auto add=[&](std::uint64_t delta,DWORD event,const std::vector<std::uint8_t>& sysex){
                if(delta>0xffffffffu)throw std::runtime_error("MIDI event time too long");
                const std::size_t words=3+(sysex.size()+3)/4;
                if(encoded.back().size()+words>kChunkEvents*3&&!encoded.back().empty())encoded.emplace_back();
                auto& buffer=encoded.back();buffer.push_back(static_cast<DWORD>(delta));buffer.push_back(0);buffer.push_back(event);
                for(std::size_t i=0;i<sysex.size();i+=4){
                    DWORD data=0;for(std::size_t j=0;j<4&&i+j<sysex.size();++j)data|=DWORD(sysex[i+j])<<(j*8);
                    buffer.push_back(data);
                }
            };
            std::uint64_t previous=0;
            midiGain_.SetPercent(volume_);
            for(const auto& e:events){
                const bool channelVolume=(e.status&0xf0u)==0xb0u&&e.first==7;
                if(channelVolume)midiGain_.Add(e.tick,e.status&15u,e.second);
                const DWORD msg=!e.sysex.empty() ? ((DWORD(MEVT_LONGMSG)<<24)|DWORD(e.sysex.size())) :
                    e.tempo ? ((DWORD(MEVT_TEMPO)<<24)|(e.microsecondsPerQuarter&0xffffffu)) :
                    (DWORD(e.status)|(DWORD(e.first)<<8)|
                     (DWORD(channelVolume?midiGain_.ScaleEvent(e.second):e.second)<<16));
                add(e.tick-previous,msg,e.sysex);previous=e.tick;
            }
            if(last>previous)add(last-previous,DWORD(MEVT_NOP)<<24,{});
            UINT device=MIDI_MAPPER;
            if(midiStreamOpen(&midi_,&device,1,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){midi_=nullptr;return false;}
            MIDIPROPTIMEDIV division{sizeof(MIDIPROPTIMEDIV),ppqn};
            if(midiStreamProperty(midi_,reinterpret_cast<LPBYTE>(&division),MIDIPROP_SET|MIDIPROP_TIMEDIV)!=MMSYSERR_NOERROR){Close();return false;}
            for(auto& data:encoded){
                auto c=std::make_unique<Chunk>();c->data=std::move(data);
                c->header.lpData=reinterpret_cast<LPSTR>(c->data.data());c->header.dwBufferLength=static_cast<DWORD>(c->data.size()*sizeof(DWORD));
                c->header.dwBytesRecorded=c->header.dwBufferLength;
                if(midiOutPrepareHeader(reinterpret_cast<HMIDIOUT>(midi_),&c->header,sizeof(MIDIHDR))!=MMSYSERR_NOERROR){Close();return false;}
                c->prepared=true;chunks_.push_back(std::move(c));
            }
            SetVolume(volume_);if(!QueueMidi()){Close();return false;}
            midiPath_=path;
            return true;
        }catch(...){Close();return false;}
    }
    bool Poll(){
        if(paused_)return true;
        if(wave_){
            if(!FillAudio()){Close();return false;}
            const bool queued=std::any_of(audioChunks_.begin(),audioChunks_.end(),[](const auto& chunk){
                return chunk->prepared && !(chunk->header.dwFlags&WHDR_DONE);
            });
            // A reader that stops producing data without an error must not
            // leave the worker believing that this track is still playing.
            emptyAudioPolls_=queued?0:emptyAudioPolls_+1;
            if(emptyAudioPolls_>=80){Close();return false;}
        }
        if(midi_&&!chunks_.empty()&&(chunks_.back()->header.dwFlags&MHDR_DONE)){
            // A reopened stream starts its position, tempo and controllers at
            // zero. Requeueing on the old stream retains its elapsed position.
            const std::wstring path=midiPath_;
            if(path.empty()||!OpenMidi(path)){Close();return false;}
        }
        UpdateMidiChannels(false);
        return midi_||wave_;
    }
};
IsolatedMusic::IsolatedMusic():impl_(std::make_unique<IsolatedMusicEngine>()){}
IsolatedMusic::~IsolatedMusic()=default;
void IsolatedMusic::Close(){impl_->Close();}
void IsolatedMusic::SetVolume(int v){impl_->SetVolume(v);}
void IsolatedMusic::Pause(){impl_->Pause();}
void IsolatedMusic::Resume(){impl_->Resume();}
bool IsolatedMusic::OpenMp3(const std::wstring& p){return impl_->OpenMp3(p);}
bool IsolatedMusic::OpenMidi(const std::wstring& p){return impl_->OpenMidi(p);}
bool IsolatedMusic::Poll(){return impl_->Poll();}
} // namespace magebros::vulkan
#endif
