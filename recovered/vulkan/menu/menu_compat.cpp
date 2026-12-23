#include "compat/menu_compat.hpp"
#include "../bitmap_filter.hpp"
#include "../screen_layout.hpp"
#include "asset_paths.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>
#include <ctime>
#ifdef MAGEBROS_LINUX
#include "../linux/platform.hpp"
#endif

#ifdef _WIN32
#include <condition_variable>
#include <deque>
#include <mutex>
#include <new>
#include <thread>
#endif

namespace {
MenuSaveStore* activeSaves = nullptr;

std::string SaveSlotKey(bool singlePlayer,int slot) {
    return std::string(singlePlayer?"1P_SLOT":"2P_SLOT")+std::to_string(slot);
}

void DrawSprite(JSprite* sprite, IDirectDrawSurface7* target, int x, int y) {
    sprite->SetPosition(x,y); sprite->Draw(target);
}
void AddPixel(std::uint32_t& destination, std::uint32_t source, unsigned a) {
    constexpr std::uint32_t redBlue=0x00ff00ffu,green=0x0000ff00u;
    const auto addedRedBlue=(((source&redBlue)*a)>>8)&redBlue;
    const auto sumRedBlue=(destination&redBlue)+addedRedBlue;
    // R and B have a free byte above each channel to detect saturation.
    const auto overflow=sumRedBlue&0x01000100u;
    const auto saturatedRedBlue=(sumRedBlue|(overflow-(overflow>>8)))&redBlue;
    const auto addedGreen=(((source&green)*a)>>8)&green;
    const auto saturatedGreen=(std::min)(green,(destination&green)+addedGreen);
    destination=0xff000000u|saturatedRedBlue|saturatedGreen;
}

void BlitPixel(std::uint32_t& destination,std::uint32_t source,bool keyed,
               std::uint32_t key) {
    if(keyed&&(source&0x00ffffffu)==key)return;
    const unsigned alpha=(source>>24)&255u;
    if(alpha==0)return;
    if(alpha==255){destination=source|0xff000000u;return;}
    const unsigned inverse=255u-alpha;
    const auto blend=[&](unsigned shift){
        const unsigned src=(source>>shift)&255u,dst=(destination>>shift)&255u;
        return (src*alpha+dst*inverse+127u)/255u;
    };
    destination=0xff000000u|(blend(16)<<16)|(blend(8)<<8)|blend(0);
}

using magebros::vulkan::BilinearBitmapSample;
using magebros::vulkan::BitmapSample;
using magebros::vulkan::MixBitmapRgb;

std::uint32_t SampleOpaque(const std::uint32_t* top,const std::uint32_t* bottom,
                           BitmapSample column,unsigned fy) {
    const auto a=MixBitmapRgb(top[column.first],top[column.second],column.fraction);
    const auto b=MixBitmapRgb(bottom[column.first],bottom[column.second],column.fraction);
    return MixBitmapRgb(a,b,fy);
}

std::uint32_t BilinearMenuSample(const std::uint32_t* top,const std::uint32_t* bottom,
                                 BitmapSample column,unsigned fy,bool keyed,std::uint32_t key) {
    const auto alphaFor=[&](std::uint32_t value) {
        return keyed&&(value&0x00ffffffu)==key?0u:value>>24;
    };
    const auto tl=top[column.first],tr=top[column.second];
    const auto bl=bottom[column.first],br=bottom[column.second];
    const auto atl=alphaFor(tl),atr=alphaFor(tr),abl=alphaFor(bl),abr=alphaFor(br);
    if((atl&atr&abl&abr)==255u)return SampleOpaque(top,bottom,column,fy);
    if(!(atl|atr|abl|abr))return 0;
    const auto premultiply=[](std::uint32_t value,unsigned alpha) {
        return std::array<unsigned,4>{alpha,((value>>16)&255u)*alpha,
                                      ((value>>8)&255u)*alpha,(value&255u)*alpha};
    };
    const auto a=premultiply(tl,atl),b=premultiply(tr,atr);
    const auto c=premultiply(bl,abl),d=premultiply(br,abr);
    const unsigned fx=column.fraction;
    const auto lerp=[](unsigned first,unsigned second,unsigned fraction) {
        return (first*(256u-fraction)+second*fraction+128u)/256u;
    };
    std::array<unsigned,4> mixed{};
    for(std::size_t channel=0;channel<mixed.size();++channel)
        mixed[channel]=lerp(lerp(a[channel],b[channel],fx),
                            lerp(c[channel],d[channel],fx),fy);
    if(!mixed[0])return 0;
    const auto unpremultiply=[&](unsigned channel) {
        return (std::min)(255u,(mixed[channel]+mixed[0]/2u)/mixed[0]);
    };
    return (mixed[0]<<24)|(unpremultiply(1)<<16)|(unpremultiply(2)<<8)|unpremultiply(3);
}

MenuBitmap FilterBitmap(const MenuBitmap& source,int sourceTop,int sourceHeight,
                        int width,int height,int pixelScale,bool keyed) {
    const bool opaque=source.opaque&&!keyed;
    const auto key=source.pixels.front()&0x00ffffffu;
    MenuBitmap filtered{width,height,{},pixelScale,opaque};
    filtered.pixels.resize(static_cast<std::size_t>(filtered.width)*filtered.height);
    std::vector<BitmapSample> columns(filtered.width);
    for(int x=0;x<filtered.width;++x)
        columns[x]=BilinearBitmapSample(x,source.width,filtered.width);
    for(int y=0;y<filtered.height;++y){
        const auto row=BilinearBitmapSample(y,sourceHeight,filtered.height);
        const auto* top=source.pixels.data()+static_cast<std::size_t>(sourceTop+row.first)*source.width;
        const auto* bottom=source.pixels.data()+static_cast<std::size_t>(sourceTop+row.second)*source.width;
        auto* out=filtered.pixels.data()+static_cast<std::size_t>(y)*filtered.width;
        if(opaque)for(const auto column:columns)*out++=SampleOpaque(top,bottom,column,row.fraction);
        else for(const auto column:columns)*out++=BilinearMenuSample(top,bottom,column,row.fraction,keyed,key);
    }
    return filtered;
}

#ifdef _WIN32
constexpr DWORD WaveFourCC(char a,char b,char c,char d) {
    return static_cast<DWORD>(static_cast<unsigned char>(a)) |
           (static_cast<DWORD>(static_cast<unsigned char>(b))<<8) |
           (static_cast<DWORD>(static_cast<unsigned char>(c))<<16) |
           (static_cast<DWORD>(static_cast<unsigned char>(d))<<24);
}

DWORD ReadWaveU32(const BYTE* p) {
    return static_cast<DWORD>(p[0]) |
           (static_cast<DWORD>(p[1])<<8) |
           (static_cast<DWORD>(p[2])<<16) |
           (static_cast<DWORD>(p[3])<<24);
}

bool LoadWaveResource(HINSTANCE instance,const std::filesystem::path& assetDirectory,WORD id,
                      std::vector<BYTE>& formatBytes,std::vector<BYTE>& sampleBytes) {
    std::vector<BYTE> extracted;
    const BYTE* bytes=nullptr;
    DWORD resourceSize=0;
    if(!assetDirectory.empty()){
        std::ifstream input(magebros::vulkan::AssetWavePath(assetDirectory,id),std::ios::binary|std::ios::ate);
        if(!input)return false;
        const auto end=input.tellg();
        const auto byteCount=static_cast<std::streamoff>(end);
        if(byteCount<0||static_cast<std::uint64_t>(byteCount)>std::numeric_limits<DWORD>::max())return false;
        resourceSize=static_cast<DWORD>(byteCount);
        extracted.resize(resourceSize);
        input.seekg(0);
        if(resourceSize&&!input.read(reinterpret_cast<char*>(extracted.data()),resourceSize))return false;
        bytes=extracted.data();
    }else{
        const HRSRC resourceInfo=FindResourceA(instance,MAKEINTRESOURCEA(id),"WAVE");
        if(!resourceInfo)return false;
        resourceSize=SizeofResource(instance,resourceInfo);
        const HGLOBAL resource=LoadResource(instance,resourceInfo);
        bytes=static_cast<const BYTE*>(LockResource(resource));
    }
    if(!bytes||resourceSize<12||std::memcmp(bytes,"RIFF",4)!=0||
       std::memcmp(bytes+8,"WAVE",4)!=0)return false;

    const DWORD riffSize=ReadWaveU32(bytes+4);
    if(riffSize<4||riffSize>resourceSize-8)return false;
    const std::size_t riffEnd=static_cast<std::size_t>(riffSize)+8;
    const BYTE* format=nullptr;
    DWORD formatSize=0;
    const BYTE* samples=nullptr;
    DWORD samplesSize=0;
    std::size_t cursor=12;
    while(cursor+8<=riffEnd) {
        const DWORD chunkId=ReadWaveU32(bytes+cursor);
        const DWORD chunkSize=ReadWaveU32(bytes+cursor+4);
        const std::size_t payload=cursor+8;
        if(chunkSize>riffEnd-payload)return false;
        if(chunkId==WaveFourCC('f','m','t',' ')&&!format) {
            format=bytes+payload;formatSize=chunkSize;
        } else if(chunkId==WaveFourCC('d','a','t','a')&&!samples) {
            samples=bytes+payload;samplesSize=chunkSize;
        }
        const std::size_t next=payload+chunkSize+(chunkSize&1u);
        if(next>riffEnd)return false;
        cursor=next;
    }
    if(!format||formatSize<16||formatSize==17||!samples||!samplesSize)return false;

    formatBytes.assign(format,format+formatSize);
    if(formatSize==16)formatBytes.resize(18,0);
    auto* waveFormat=reinterpret_cast<WAVEFORMATEX*>(formatBytes.data());
    if(formatSize>=18&&waveFormat->cbSize>formatSize-18)return false;
    if(waveFormat->nChannels==0||waveFormat->nSamplesPerSec==0||
       waveFormat->nBlockAlign==0||waveFormat->nAvgBytesPerSec==0)return false;
    sampleBytes.assign(samples,samples+samplesSize);
    // The recovered DirectSound path spatially pans mono WAV resources. WinMM
    // needs a stereo stream to apply independent left/right channel gains.
    if(waveFormat->wFormatTag==WAVE_FORMAT_PCM&&waveFormat->nChannels==1&&
       waveFormat->wBitsPerSample!=0&&waveFormat->wBitsPerSample%8==0){
        const std::size_t sampleWidth=waveFormat->wBitsPerSample/8;
        if(sampleWidth==waveFormat->nBlockAlign&&sampleBytes.size()%sampleWidth==0&&
           waveFormat->nBlockAlign<=std::numeric_limits<WORD>::max()/2&&
           waveFormat->nAvgBytesPerSec<=std::numeric_limits<DWORD>::max()/2){
            std::vector<BYTE> stereo;stereo.reserve(sampleBytes.size()*2);
            for(std::size_t offset=0;offset<sampleBytes.size();offset+=sampleWidth){
                stereo.insert(stereo.end(),sampleBytes.begin()+static_cast<std::ptrdiff_t>(offset),
                              sampleBytes.begin()+static_cast<std::ptrdiff_t>(offset+sampleWidth));
                stereo.insert(stereo.end(),sampleBytes.begin()+static_cast<std::ptrdiff_t>(offset),
                              sampleBytes.begin()+static_cast<std::ptrdiff_t>(offset+sampleWidth));
            }
            sampleBytes=std::move(stereo);
            waveFormat->nChannels=2;
            waveFormat->nBlockAlign=static_cast<WORD>(waveFormat->nBlockAlign*2);
            waveFormat->nAvgBytesPerSec*=2;
        }
    }
    return true;
}
#endif
}

struct JSoundList::Playback {
#ifdef _WIN32
    struct Clip {
        std::vector<BYTE> format;
        std::vector<BYTE> samples;
    };
    struct Voice {
        HWAVEOUT device = nullptr;
        WAVEHDR header{};
        std::vector<BYTE> format;
        std::vector<BYTE> samples;
        bool prepared = false;

        bool ReleaseBuffer() {
            if (prepared && waveOutUnprepareHeader(device, &header, sizeof(header)) != MMSYSERR_NOERROR)
                return false;
            prepared = false;
            header = {};
            return true;
        }
        bool Ready() {
            return !prepared || ((header.dwFlags & WHDR_DONE) != 0 && ReleaseBuffer());
        }
        ~Voice() {
            if (!device) return;
            (void)waveOutReset(device);
            ReleaseBuffer();
            (void)waveOutClose(device);
        }
    };
    struct Request { WORD id; float volume; bool looping; float pan; };

    Playback(HINSTANCE instance,std::filesystem::path assetDirectory)
        : instance_(instance),assetDirectory_(std::move(assetDirectory)),worker_(&Playback::Run, this) {}
    ~Playback() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }
        ready_.notify_one();
        worker_.join();
    }

    void Enqueue(WORD id, float volume, bool looping,float pan) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pending_.size() >= kMaxVoices) return;
            pending_.push_back({id, volume, looping,pan});
        }
        ready_.notify_one();
    }

private:
    static constexpr std::size_t kMaxVoices = 64;
    HINSTANCE instance_;
    std::filesystem::path assetDirectory_;
    std::unordered_map<WORD, Clip> clips_;
    std::vector<std::unique_ptr<Voice>> voices_;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<Request> pending_;
    bool stopping_ = false;
    std::thread worker_;

    void Run() {
        for (;;) {
            Request request{};
            {
                std::unique_lock<std::mutex> lock(mutex_);
                ready_.wait(lock, [this] { return stopping_ || !pending_.empty(); });
                if (stopping_) break;
                request = pending_.front();
                pending_.pop_front();
            }
            try {
                Play(request);
            } catch (const std::bad_alloc&) {
                // A sound can be skipped if the device buffer cannot be allocated.
            }
        }
        // Release prepared WinMM buffers on the same thread that queued them.
        voices_.clear();
    }

    void Play(const Request& request) {
        auto [clipIt, inserted] = clips_.try_emplace(request.id);
        Clip& clip = clipIt->second;
        if (inserted) LoadWaveResource(instance_,assetDirectory_,request.id,clip.format,clip.samples);
        if (clip.samples.empty()) return;

        Voice* voice = nullptr;
        for (const auto& candidate : voices_) {
            if (candidate->format == clip.format && candidate->Ready()) {
                voice = candidate.get();
                break;
            }
        }
        if (!voice) {
            if (voices_.size() >= kMaxVoices) return;
            auto next = std::make_unique<Voice>();
            next->format = clip.format;
            auto* format = reinterpret_cast<WAVEFORMATEX*>(next->format.data());
            if (waveOutOpen(&next->device, WAVE_MAPPER, format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
                return;
            voice = next.get();
            voices_.push_back(std::move(next));
        }

        float volumeFactor=1.0f;
        if(request.pan< -1.0f)volumeFactor=(request.pan+3.0f)*0.5f;
        else if(request.pan>1.0f)volumeFactor=(3.0f-request.pan)*0.5f;
        const float baseVolume=std::clamp(request.volume,0.0f,1.0f)*
                               std::clamp(volumeFactor,0.0f,1.0f);
        const float normalizedPan=std::clamp(request.pan*0.5f,-1.0f,1.0f);
        const float leftGain=baseVolume*(normalizedPan>0.0f?1.0f-normalizedPan:1.0f);
        const float rightGain=baseVolume*(normalizedPan<0.0f?1.0f+normalizedPan:1.0f);
        voice->samples=clip.samples;
        const auto* pcm=reinterpret_cast<const WAVEFORMATEX*>(clip.format.data());
        if(pcm->wFormatTag==WAVE_FORMAT_PCM&&pcm->nChannels==2&&
           pcm->wBitsPerSample==8&&pcm->nBlockAlign==2){
            for(std::size_t frame=0;frame+1<voice->samples.size();frame+=2){
                const int leftSample=static_cast<int>(voice->samples[frame])-128;
                const int rightSample=static_cast<int>(voice->samples[frame+1])-128;
                voice->samples[frame]=static_cast<BYTE>((std::clamp)(
                    128+static_cast<int>(std::lround(leftSample*leftGain)),0,255));
                voice->samples[frame+1]=static_cast<BYTE>((std::clamp)(
                    128+static_cast<int>(std::lround(rightSample*rightGain)),0,255));
            }
        }
        auto& header = voice->header;
        header.lpData = reinterpret_cast<LPSTR>(voice->samples.data());
        header.dwBufferLength = static_cast<DWORD>(voice->samples.size());
        header.dwFlags = request.looping ? WHDR_BEGINLOOP | WHDR_ENDLOOP : 0;
        header.dwLoops = request.looping ? (std::numeric_limits<DWORD>::max)() : 0;
        if (waveOutPrepareHeader(voice->device, &header, sizeof(header)) != MMSYSERR_NOERROR) return;
        voice->prepared = true;
        if (waveOutWrite(voice->device, &header, sizeof(header)) != MMSYSERR_NOERROR)
            voice->ReleaseBuffer();
    }
#elif defined(MAGEBROS_LINUX)
    explicit Playback(HINSTANCE,std::filesystem::path assetDirectory):root(std::move(assetDirectory)){}
    ~Playback(){if(magebros::vulkan::LinuxAudioReady())Mix_HaltChannel(-1);for(auto& entry:chunks)if(entry.second)Mix_FreeChunk(entry.second);}
    void Enqueue(WORD id,float volume,bool looping,float pan){
        if(!magebros::vulkan::LinuxAudioReady())return;
        auto [it,inserted]=chunks.emplace(id,nullptr);
        if(inserted)it->second=Mix_LoadWAV(magebros::vulkan::AssetWavePath(root,id).c_str());
        if(!it->second)return;
        // Set gain and panning before starting playback; do not touch the music bus.
        const int channel=Mix_GroupAvailable(-1);
        if(channel<0)return;
        float volumeFactor=1.f;
        if(pan < -1.f)volumeFactor=(pan+3.f)*.5f;
        else if(pan > 1.f)volumeFactor=(3.f-pan)*.5f;
        Mix_Volume(channel,static_cast<int>(std::clamp(volume,0.f,1.f)*std::clamp(volumeFactor,0.f,1.f)*MIX_MAX_VOLUME));
        pan=std::clamp(pan*.5f,-1.f,1.f);
        Mix_SetPanning(channel,static_cast<Uint8>(255*(1-std::max(0.f,pan))),
                              static_cast<Uint8>(255*(1+std::min(0.f,pan))));
        Mix_PlayChannel(channel,it->second,looping?-1:0);
    }
    std::filesystem::path root;
    std::unordered_map<WORD,Mix_Chunk*> chunks;
#endif
};

#ifndef _WIN32
int wsprintfA(char* out,const char* fmt,int v) { return std::snprintf(out,32,fmt,v); }
#endif

IDirectDrawSurface7::IDirectDrawSurface7(MenuBitmap value,bool immutableSprite)
    : bitmap(std::move(value)),immutableSprite_(immutableSprite) {
    if(!immutableSprite_||bitmap.pixels.empty())return;
    const auto color=bitmap.pixels.front();
    solidOpaque_=color>>24==255u&&std::all_of(bitmap.pixels.begin(),bitmap.pixels.end(),
        [color](std::uint32_t pixel){return pixel==color;});
}

const MenuBitmap* IDirectDrawSurface7::GetDoubledFrame(int top,int height,bool keyed) {
    if(!immutableSprite_)return nullptr;
    for(const auto& frame:filteredFrames_)
        if(frame.top==top&&frame.height==height&&frame.keyed==keyed)return &frame.image;

    // Fixed-size sprite frames are reused across draws. Clamp samples within
    // each frame so adjacent images in the bitmap strip cannot bleed through.
    constexpr std::size_t maxPixels=2u*1024u*1024u;
    const auto pixels=static_cast<std::uint64_t>(bitmap.width)*height*4;
    if(pixels>maxPixels-filteredPixelCount_)return nullptr;
    auto image=FilterBitmap(bitmap,top,height,bitmap.width*2,height*2,2,keyed);
    filteredFrames_.push_back({top,height,keyed,std::move(image)});
    filteredPixelCount_+=static_cast<std::size_t>(pixels);
    return &filteredFrames_.back().image;
}

int IDirectDrawSurface7::Blt(const RECT* destination, IDirectDrawSurface7* source,
                             const RECT* sourceRect, DWORD flags, void*) {
    if (!destination || !source || !sourceRect) return 0;
    const auto& src=source->bitmap;
    const int destinationScale=(std::max)(1,bitmap.pixelScale);
    const int sourceScale=(std::max)(1,src.pixelScale);
    const std::int64_t dw=static_cast<std::int64_t>(destination->right)-destination->left;
    const std::int64_t dh=static_cast<std::int64_t>(destination->bottom)-destination->top;
    const std::int64_t sw=static_cast<std::int64_t>(sourceRect->right)-sourceRect->left;
    const std::int64_t sh=static_cast<std::int64_t>(sourceRect->bottom)-sourceRect->top;
    if(dw<=0 || dh<=0 || sw<=0 || sh<=0 || src.pixels.empty()) return 0;
    const std::int64_t left=static_cast<std::int64_t>(destination->left)*destinationScale;
    const std::int64_t top=static_cast<std::int64_t>(destination->top)*destinationScale;
    const std::int64_t right=static_cast<std::int64_t>(destination->right)*destinationScale;
    const std::int64_t bottom=static_cast<std::int64_t>(destination->bottom)*destinationScale;
    const int x0=(std::max)(0,static_cast<int>(left));
    const int y0=(std::max)(0,static_cast<int>(top));
    const int x1=(std::min)(bitmap.width,static_cast<int>(right));
    const int y1=(std::min)(bitmap.height,static_cast<int>(bottom));
    const std::uint32_t key=src.pixels.front()&0x00ffffffu;
    const bool keyed = (flags & 0x8000u) != 0;
    if (x1 <= x0 || y1 <= y0) return 0;
    const bool fullSource=sourceRect->left>=0&&sourceRect->top>=0&&
        static_cast<std::int64_t>(sourceRect->right)*sourceScale<=src.width&&
        static_cast<std::int64_t>(sourceRect->bottom)*sourceScale<=src.height;
    if(fullSource&&source->solidOpaque_){
        // Wipe strips use a solid black tile. Resizing a solid color is a fill.
        if(!keyed)for(int y=y0;y<y1;++y){
            auto* out=bitmap.pixels.data()+static_cast<std::size_t>(y)*bitmap.width+x0;
            std::fill_n(out,x1-x0,src.pixels.front());
        }
        return 0;
    }
    if(source!=this&&fullSource&&dw==sw&&dh==sh){
        const MenuBitmap* ready=sourceScale==destinationScale?&src:nullptr;
        std::int64_t sourceTop=static_cast<std::int64_t>(sourceRect->top)*sourceScale;
        bool applyKey=keyed;
        if(!ready&&sourceScale==1&&destinationScale==2&&sourceRect->left==0&&sourceRect->right==src.width){
            ready=source->GetDoubledFrame(sourceRect->top,static_cast<int>(sh),keyed);
            if(ready){sourceTop=0;applyKey=false;}
        }
        if(ready){
            const auto startX=static_cast<std::int64_t>(sourceRect->left)*sourceScale+(x0-left);
            const auto startY=sourceTop+(y0-top);
            for(int y=y0;y<y1;++y){
                const auto* in=ready->pixels.data()+static_cast<std::size_t>(startY+y-y0)*ready->width+startX;
                auto* out=bitmap.pixels.data()+static_cast<std::size_t>(y)*bitmap.width+x0;
                if(!applyKey&&ready->opaque)std::copy_n(in,x1-x0,out);
                else for(int x=0;x<x1-x0;++x)BlitPixel(out[x],in[x],applyKey,key);
            }
            return 0;
        }
    }
    const int srcLeft=static_cast<int>((std::max)(0LL,static_cast<long long>(sourceRect->left)*sourceScale));
    const int srcTop=static_cast<int>((std::max)(0LL,static_cast<long long>(sourceRect->top)*sourceScale));
    const int srcRight=static_cast<int>((std::min)(static_cast<long long>(src.width),
        static_cast<long long>(sourceRect->right)*sourceScale))-1;
    const int srcBottom=static_cast<int>((std::min)(static_cast<long long>(src.height),
        static_cast<long long>(sourceRect->bottom)*sourceScale))-1;
    if(srcLeft>srcRight||srcTop>srcBottom)return 0;
    const auto sample=[](std::int64_t pos,std::int64_t start,std::int64_t length,
                         std::int64_t target,int minimum,int maximum) {
        auto point=BilinearBitmapSample(static_cast<std::uint32_t>(pos),
            static_cast<std::uint32_t>(length),static_cast<std::uint32_t>(target));
        const auto bound=[&](std::uint32_t index) {
            return static_cast<std::uint32_t>(std::clamp(start+index,
                static_cast<std::int64_t>(minimum),static_cast<std::int64_t>(maximum)));
        };
        return BitmapSample{bound(point.first),bound(point.second),point.fraction};
    };
    std::vector<BitmapSample> columns;
    columns.reserve(x1-x0);
    for(int x=x0;x<x1;++x)
        columns.push_back(sample(x-left,static_cast<std::int64_t>(sourceRect->left)*sourceScale,
            sw*sourceScale,dw*destinationScale,srcLeft,srcRight));
    const bool opaque=!keyed&&src.opaque;
    for(int y=y0;y<y1;++y) {
        const auto row=sample(y-top,static_cast<std::int64_t>(sourceRect->top)*sourceScale,
            sh*sourceScale,dh*destinationScale,srcTop,srcBottom);
        const auto* a=src.pixels.data()+static_cast<std::size_t>(row.first)*src.width;
        const auto* b=src.pixels.data()+static_cast<std::size_t>(row.second)*src.width;
        auto* out=bitmap.pixels.data()+static_cast<std::size_t>(y)*bitmap.width+x0;
        if(opaque)for(const auto column:columns)*out++=SampleOpaque(a,b,column,row.fraction);
        else for(const auto column:columns)
            BlitPixel(*out++,BilinearMenuSample(a,b,column,row.fraction,keyed,key),false,key);
    }
    return 0;
}

JSurface::JSurface(MenuBitmap bitmap,int colorKey) : surface_(std::move(bitmap),true),colorKey_(colorKey) {}
IDirectDrawSurface7* JSurface::GetDDSurface() const { return &surface_; }
int JSurface::GetWidth() const { return surface_.bitmap.width/(std::max)(1,surface_.bitmap.pixelScale); }
int JSurface::GetHeight() const { return surface_.bitmap.height/(std::max)(1,surface_.bitmap.pixelScale); }
int JSurface::UseColorKey() const { return colorKey_; }
void JSurface::ReplaceBitmap(MenuBitmap bitmap) {
    IDirectDrawSurface7 next(std::move(bitmap),true);
    next.revision=surface_.revision+1;
    surface_=std::move(next);
}
JSurfaceList::JSurfaceList(MenuBitmapLoader loader) : loader_(std::move(loader)) {
    if(!loader_)throw std::runtime_error("Missing game bitmap loader.");
}
int JSurfaceList::CreateSurface(WORD id,int colorKey) {
    auto it=entries_.find(id);
    if(it!=entries_.end()) { ++it->second.references; return 1; }
    MenuBitmap bitmap=loader_(id);
    if(bitmap.width<=0 || bitmap.height<=0 ||
       static_cast<std::uint64_t>(bitmap.width)*bitmap.height!=bitmap.pixels.size())
        throw std::runtime_error("Invalid game bitmap resource "+std::to_string(id));
    // Filter the scrolling backdrop once so clipped tiles use direct row copies.
    if(id==0x1fc&&!colorKey&&bitmap.pixelScale==1)
        bitmap=FilterBitmap(bitmap,0,bitmap.height,bitmap.width*2,bitmap.height*2,2,false);
    Entry entry;entry.surface=std::make_unique<JSurface>(std::move(bitmap),colorKey);entry.references=1;
    entries_.emplace(id,std::move(entry));return 1;
}
void JSurfaceList::SetCustomBitmap(WORD id,int colorKey,MenuBitmap bitmap) {
    if(bitmap.width<=0||bitmap.height<=0||
       static_cast<std::uint64_t>(bitmap.width)*bitmap.height!=bitmap.pixels.size())
        throw std::runtime_error("Invalid custom menu bitmap "+std::to_string(id));
    auto found=entries_.find(id);
    if(found!=entries_.end()){
        found->second.surface->ReplaceBitmap(std::move(bitmap));
        found->second.customBitmap=true;
        return;
    }
    Entry entry;
    entry.surface=std::make_unique<JSurface>(std::move(bitmap),colorKey);
    entry.references=1;
    entry.customBitmap=true;
    entries_.emplace(id,std::move(entry));
}
void JSurfaceList::DestroySurface(WORD id) {
    auto it=entries_.find(id);if(it==entries_.end())return;
    if(--it->second.references==0)entries_.erase(it);
}
JSurface* JSurfaceList::GetByResId(WORD id) const {
    auto it=entries_.find(id);
    if(it==entries_.end()) {
        const_cast<JSurfaceList*>(this)->CreateSurface(id,1);
        it=entries_.find(id);
    }
    return it->second.surface.get();
}
void JSurfaceList::Reload() {
    // Decode everything first: a bad replacement must not leave half the
    // menu using old images. Keep JSurface addresses and reference counts.
    std::vector<std::pair<JSurface*,MenuBitmap>> loaded;
    loaded.reserve(entries_.size());
    for(const auto& item:entries_){
        if(item.second.customBitmap)continue;
        const auto id=item.first;auto* surface=item.second.surface.get();
        auto bitmap=loader_(id);
        if(bitmap.width<=0||bitmap.height<=0||
           static_cast<std::uint64_t>(bitmap.width)*bitmap.height!=bitmap.pixels.size())
            throw std::runtime_error("Invalid game bitmap resource "+std::to_string(id));
        if(id==0x1fc&&!surface->UseColorKey()&&bitmap.pixelScale==1)
            bitmap=FilterBitmap(bitmap,0,bitmap.height,bitmap.width*2,bitmap.height*2,2,false);
        loaded.emplace_back(surface,std::move(bitmap));
    }
    for(auto& item:loaded)item.first->ReplaceBitmap(std::move(item.second));
}

void JDInput::SetKey(int scanCode,bool down) {
    if(scanCode<0 || scanCode>=static_cast<int>(held_.size()))return;
    const auto key=static_cast<std::size_t>(scanCode);
    const bool rising=down&&!held_[key];
    if(rising)pending_[key]=true;
    held_[key]=down;
    if(rising)for(std::size_t player=0;player<mapping_.players.size();++player)
        for(std::size_t action=0;action<mapping_.players[player].actions.size();++action)
            if(mapping_.players[player].actions[action].keyboardScan==static_cast<std::uint8_t>(scanCode))
                actionPending_[player][action]=true;
    RefreshMappedActions();
}
void JDInput::SetKeyMapping(const ::magebros::vulkan::KeyMapping& mapping) {
    mapping_=::magebros::vulkan::NormalizeKeyMapping(mapping);actionHeld_={};actionPending_={};actionPressed_={};actionInitialized_.fill(false);
    RefreshMappedActions();
}
void JDInput::SetGamepadStates(const std::array<::magebros::vulkan::GamepadState,8>& states) {
    gamepads_=states;
    playerGamepads_={};
    std::array<bool,8> used{};
    for(std::size_t player=0;player<playerGamepads_.size();++player){
        const auto requested=mapping_.players[player].controllerSlot;
        for(std::size_t index=0;index<gamepads_.size();++index)
            if(gamepads_[index].connected&&!used[index]&&gamepads_[index].deviceSlot==requested){
                playerGamepads_[player]=gamepads_[index];used[index]=true;break;
            }
    }
    for(std::size_t player=0;player<playerGamepads_.size();++player){
        if(playerGamepads_[player].connected)continue;
        for(std::size_t index=0;index<gamepads_.size();++index)
            if(gamepads_[index].connected&&!used[index]){
                playerGamepads_[player]=gamepads_[index];used[index]=true;break;
            }
    }
    std::array<bool,256> next{};
    const auto direction=[&](const ::magebros::vulkan::GamepadState& pad,std::uint8_t d,float axis,bool positive) {
        if(!pad.connected)return false;
        if(pad.directions&d)return true;
        return positive?axis>0.55f:axis< -0.55f;
    };
    for(const auto& pad:playerGamepads_)if(pad.connected){
        next[0x01]=next[0x01]||((pad.buttons&::magebros::vulkan::kGamepadCancel)!=0);
        next[0x1c]=next[0x1c]||((pad.buttons&::magebros::vulkan::kGamepadConfirm)!=0);
        next[0xc8]=next[0xc8]||direction(pad,::magebros::vulkan::kGamepadUp,pad.y,true);
        next[0xd0]=next[0xd0]||direction(pad,::magebros::vulkan::kGamepadDown,pad.y,false);
        next[0xcb]=next[0xcb]||direction(pad,::magebros::vulkan::kGamepadLeft,pad.x,false);
        next[0xcd]=next[0xcd]||direction(pad,::magebros::vulkan::kGamepadRight,pad.x,true);
    }
    if(gamepadInitialized_)
        for(std::size_t key=0;key<next.size();++key)
            gamepadPending_[key]=gamepadPending_[key]||(next[key]&&!gamepadHeld_[key]);
    gamepadHeld_=next;
    gamepadInitialized_=true;
    RefreshMappedActions();
}
void JDInput::RefreshMappedActions() {
    for(std::size_t player=0;player<mapping_.players.size();++player){
        for(std::size_t action=0;action<mapping_.players[player].actions.size();++action){
            const auto gameAction=static_cast<::magebros::vulkan::GameAction>(action);
            const auto& binding=mapping_.players[player].actions[action];
            const bool keyboard=binding.keyboardScan<held_.size()&&held_[binding.keyboardScan];
            const bool down=keyboard||::magebros::vulkan::GamepadActionDown(
                playerGamepads_[player],binding,gameAction,true);
            if(actionInitialized_[player]&&down&&!actionHeld_[player][action])
                actionPending_[player][action]=true;
            actionHeld_[player][action]=down;
        }
        actionInitialized_[player]=true;
    }
}
void JDInput::Clear() {
    held_.fill(false);pending_.fill(false);pressed_.fill(false);
    gamepadHeld_.fill(false);gamepadPending_.fill(false);gamepadPressed_.fill(false);
    gamepads_={};playerGamepads_={};actionHeld_={};actionPending_={};actionPressed_={};
    actionInitialized_.fill(false);gamepadInitialized_=false;
}
void JDInput::UpdateInputState() {
    pressed_=pending_;pending_.fill(false);
    gamepadPressed_=gamepadPending_;gamepadPending_.fill(false);
    actionPressed_=actionPending_;actionPending_={};
}
int JDInput::GetKeyboardPressed(int key) const {
    return key>=0 && key<256 && (pressed_[static_cast<std::size_t>(key)]||gamepadPressed_[static_cast<std::size_t>(key)]) ? 1:0;
}
int JDInput::GetActionPressed(int player,::magebros::vulkan::GameAction action) const {
    if(player<0||player>=static_cast<int>(actionPressed_.size())||action==::magebros::vulkan::GameAction::Count)return 0;
    return actionPressed_[static_cast<std::size_t>(player)][static_cast<std::size_t>(action)];
}
int JDInput::GetActionState(int player,::magebros::vulkan::GameAction action,bool includeAnalog) const {
    if(player<0||player>=static_cast<int>(mapping_.players.size())||action==::magebros::vulkan::GameAction::Count)return 0;
    const auto p=static_cast<std::size_t>(player),a=static_cast<std::size_t>(action);
    const auto& binding=mapping_.players[p].actions[a];
    const bool keyboard=binding.keyboardScan<held_.size()&&held_[binding.keyboardScan];
    return keyboard||::magebros::vulkan::GamepadActionDown(playerGamepads_[p],binding,action,includeAnalog);
}
int CheckButtonPressed(JDInput* i) {
    for(int player=0;player<2;++player)
        for(auto action:{::magebros::vulkan::GameAction::Fire,::magebros::vulkan::GameAction::Jump,
                         ::magebros::vulkan::GameAction::Start})
            if(i->GetActionPressed(player,action))return 1;
    return 0;
}
int CheckUpPressed(JDInput* i) {return i->GetActionPressed(0,::magebros::vulkan::GameAction::Up)||i->GetActionPressed(1,::magebros::vulkan::GameAction::Up);}
int CheckDownPressed(JDInput* i) {return i->GetActionPressed(0,::magebros::vulkan::GameAction::Down)||i->GetActionPressed(1,::magebros::vulkan::GameAction::Down);}
int CheckLeftPressed(JDInput* i) {return i->GetActionPressed(0,::magebros::vulkan::GameAction::Left)||i->GetActionPressed(1,::magebros::vulkan::GameAction::Left);}
int CheckRightPressed(JDInput* i) {return i->GetActionPressed(0,::magebros::vulkan::GameAction::Right)||i->GetActionPressed(1,::magebros::vulkan::GameAction::Right);}
long GetMaxI(long a,long b) {return (std::max)(a,b);} long GetMinI(long a,long b) {return (std::min)(a,b);}

JString ConvertToFullPath(const JString& name,int quotes) {
#ifdef _WIN32
    std::vector<char> path(32768,'\0');
    const DWORD n=GetModuleFileNameA(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!n || n>=path.size())return JString(name.c_str());
    std::string full(path.data(),n);
    const auto slash=full.find_last_of("\\/");
    if(slash==std::string::npos)full.clear();else full.resize(slash+1);
    full+=name.c_str();
#else
    const auto full=(std::filesystem::current_path()/name.c_str()).string();
#endif
    const auto result=quotes ? std::string("\"")+full+"\"" : full;
    return JString(result.c_str());
}
JSoundList::JSoundList(HINSTANCE instance,std::filesystem::path assetDirectory) {
#if defined(_WIN32) || defined(MAGEBROS_LINUX)
    playback_ = std::make_unique<Playback>(instance,std::move(assetDirectory));
#else
    (void)instance;(void)assetDirectory;
#endif
}

JSoundList::~JSoundList() = default;

void JSoundList::PlayMono(WORD id,float volume,int looping) {
#ifdef MAGEBROS_ANALYSIS_TEST
    testSounds_.push_back(id);
#endif
#if defined(_WIN32) || defined(MAGEBROS_LINUX)
    playback_->Enqueue(id, volume, looping != 0,0.0f);
#else
    (void)id;(void)volume;(void)looping;
#endif
}

void JSoundList::PlayStereo(WORD id,float pan,float volume,int looping) {
#ifdef MAGEBROS_ANALYSIS_TEST
    testSounds_.push_back(id);
#endif
#if defined(_WIN32) || defined(MAGEBROS_LINUX)
    playback_->Enqueue(id,volume,looping!=0,pan);
#else
    (void)id;(void)pan;(void)volume;(void)looping;
#endif
}

int XLevelStatus::Valid() const {
    if(currentWorld<0||currentWorld>=4||currentLevel<0||currentLevel>=10||maxSelWorld<0||maxSelWorld>=4)return 0;
    for(int i=0;i<4;++i)if(maxSelLevel[i]<0||maxSelLevel[i]>=10||bossDefeated[i]<0||bossDefeated[i]>1)return 0;
    return 1;
}
void XLevelStatus::IncreaseLevel() {
    ++currentLevel;if(currentLevel>=10)currentLevel=0;
    if(currentLevel>maxSelLevel[currentWorld])maxSelLevel[currentWorld]=currentLevel;
}
void XLevelStatus::IncreaseWorld() {
    currentLevel=0;bossDefeated[currentWorld]=1;
    if(++currentWorld>=4)currentWorld=0;
    if(bossDefeated[0]&&bossDefeated[1]&&bossDefeated[2])maxSelWorld=3;
    else if(currentWorld==3)currentWorld=0;
    if(currentWorld>maxSelWorld)maxSelWorld=currentWorld;
}
int XHeroStatus::Valid() const {return gold>=0&&gold<=9999&&life>=0&&life<=5&&magicPoint>=0&&magicPoint<=10&&magicLevel>=0&&magicLevel<=7&&wandType>=0&&wandType<6;}
int XSaveData::Valid() const {return month>=1&&month<=12&&day>=1&&day<=31&&levelStatus.Valid()&&heroStatusA.Valid()&&heroStatusB.Valid();}
MenuSaveStore::MenuSaveStore(Backend backend):backend_(std::move(backend)) {}
bool MenuSaveStore::Get(const std::string& key,void* data,std::size_t size) const {
    try {
        if(backend_.read)return backend_.read(key,data,size);
        const auto it=values_.find(key);if(it==values_.end()||it->second.size()!=size)return false;
        std::memcpy(data,it->second.data(),size);return true;
    } catch(const std::exception& e){error_="Cannot read save "+key+": "+e.what();return false;}
}
bool MenuSaveStore::Set(const std::string& key,const void* data,std::size_t size) {
    try {
        const auto* first=static_cast<const std::uint8_t*>(data);
        std::vector<std::uint8_t> value(first,first+size);
        if(backend_.write)backend_.write(key,data,size);
        values_[key]=std::move(value);return true;
    } catch(const std::exception& e){error_="Cannot write save "+key+": "+e.what();return false;}
}
bool MenuSaveStore::Remove(const std::string& key) {
    try {
        if(backend_.erase){if(!backend_.erase(key))return false;}
        else if(values_.erase(key)==0)return false;
        if(backend_.eraseModelChoices&&!backend_.eraseModelChoices(key))return false;
        if(backend_.eraseMusicVolume&&!backend_.eraseMusicVolume(key))return false;
        values_.erase(key);modelChoices_.erase(key);musicVolumes_.erase(key);return true;
    } catch(const std::exception& e){error_="Cannot delete save "+key+": "+e.what();return false;}
}
bool MenuSaveStore::GetModelChoices(const std::string& key,MenuModelChoices& choices) const {
    try {
        choices={};
        if(backend_.readModelChoices)return backend_.readModelChoices(key,choices);
        const auto it=modelChoices_.find(key);
        if(it==modelChoices_.end())return false;
        choices=it->second;return true;
    } catch(const std::exception& e){error_="Cannot read player models for save "+key+": "+e.what();return false;}
}
bool MenuSaveStore::SetModelChoices(const std::string& key,const MenuModelChoices& choices) {
    try {
        const auto valid=[](const std::string& name){return name.size()<=4096&&name.find('\0')==std::string::npos;};
        for(const auto& name:choices.hands)if(!valid(name))throw std::runtime_error("Invalid hand model name.");
        for(const auto& name:choices.bodies)if(!valid(name))throw std::runtime_error("Invalid body model name.");
        if(backend_.writeModelChoices)backend_.writeModelChoices(key,choices);
        modelChoices_[key]=choices;return true;
    } catch(const std::exception& e){error_="Cannot write player models for save "+key+": "+e.what();return false;}
}
bool MenuSaveStore::GetMusicVolume(const std::string& key,int& volume) const {
    volume=100;
    try {
        int loaded=100;
        if(backend_.readMusicVolume){if(!backend_.readMusicVolume(key,loaded))return false;}
        else {const auto it=musicVolumes_.find(key);if(it==musicVolumes_.end())return false;loaded=it->second;}
        if(loaded<0||loaded>100)return false;
        volume=loaded;return true;
    } catch(const std::exception& e){error_="Cannot read music volume for save "+key+": "+e.what();return false;}
}
bool MenuSaveStore::SetMusicVolume(const std::string& key,int volume) {
    try {
        if(volume<0||volume>100)throw std::runtime_error("Invalid music volume.");
        if(backend_.writeMusicVolume)backend_.writeMusicVolume(key,volume);
        musicVolumes_[key]=volume;return true;
    } catch(const std::exception& e){error_="Cannot write music volume for save "+key+": "+e.what();return false;}
}
std::string MenuSaveStore::TakeError(){std::string result;result.swap(error_);return result;}
void JWinReg::Create(HKEY,const JString&) {}
int JWinReg::GetBinary(const JString& name,unsigned char* data,unsigned long size) {return activeSaves&&activeSaves->Get(name.c_str(),data,size);}
int JWinReg::DeleteValue(const JString& name) {return activeSaves&&activeSaves->Remove(name.c_str());}

XStatusDisplay::XStatusDisplay(XApplication* app) : app_(app) {
    auto* s=app_->GetSurfaceList();
    const WORD ids[]={0x0b9,0x1a3,0x1fd,0x1fe,0x19b,0x19c,0x199,0x19a,0x1a0,0x0ba};
    for(auto id:ids)s->CreateSurface(id,1);
    textLevel_=new JSprite(s,0x0b9,1); textDash_=new JSprite(s,0x1a3,1);
    iconA_=new JSprite(s,0x1fd,1);iconB_=new JSprite(s,0x1fe,1);
    lifeA_=new JSprite(s,0x19b,1);lifeB_=new JSprite(s,0x19c,1);
    goldA_=new JSprite(s,0x199,1);goldB_=new JSprite(s,0x19a,1);heart_=new JSprite(s,0x1a0,4);
    numWorld_=new JNumber(s,0x0ba,10);numLevel_=new JNumber(s,0x0ba,10);
    numGoldA_=new JNumber(s,0x0ba,10);numGoldB_=new JNumber(s,0x0ba,10);
    numWorld_->SetNumDigits(1);numLevel_->SetNumDigits(2);numGoldA_->SetNumDigits(4);numGoldB_->SetNumDigits(4);
}
XStatusDisplay::~XStatusDisplay() {
    delete textLevel_;delete textDash_;delete iconA_;delete iconB_;delete lifeA_;delete lifeB_;
    delete goldA_;delete goldB_;delete heart_;delete numWorld_;delete numLevel_;delete numGoldA_;delete numGoldB_;
}
void XStatusDisplay::InitForSelLevel() {localCounter_=0;}
void XStatusDisplay::ProcessFrame() {++localCounter_;}
void XStatusDisplay::Render(IDirectDrawSurface7* surface) {
    constexpr int topY=4;int x=8;
    DrawSprite(textLevel_,surface,x,topY);x+=textLevel_->GetWidth()+4;
    numWorld_->SetNumber(app_->GetLevelStatus().currentWorld+1);numWorld_->SetPosition(x,topY);numWorld_->Draw(surface);x+=numWorld_->GetWidth();
    DrawSprite(textDash_,surface,x,topY);x+=textDash_->GetWidth()/3;
    numLevel_->SetNumber(app_->GetLevelStatus().currentLevel+1);numLevel_->SetPosition(x,topY);numLevel_->Draw(surface);
    const auto hero=[&](bool a,int iconX,int labelX) {
        auto* icon=a?iconA_:iconB_;auto* life=a?lifeA_:lifeB_;auto* gold=a?goldA_:goldB_;auto* number=a?numGoldA_:numGoldB_;
        const auto& status=app_->GetHeroStatus(a?1:0);
        DrawSprite(icon,surface,iconX,topY);DrawSprite(life,surface,labelX,topY);
        int heartX=labelX+life->GetWidth()+4;
        heart_->SetCurrentFrame(static_cast<int>((localCounter_>>4)%4u));
        for(int i=0;i<status.life;++i){DrawSprite(heart_,surface,heartX,topY+1);heartX+=heart_->GetWidth()/2-6;}
        const int goldY=topY+life->GetHeight()+2;DrawSprite(gold,surface,labelX,goldY);
        number->SetPosition(labelX+gold->GetWidth()+4,goldY);number->SetNumber(status.gold);number->Draw(surface);
    };
    hero(true,0x1c2,0x1ec);if(!app_->singlePlayer)hero(false,0x104,0x12e);
}

XApplication::XApplication(MenuBitmapLoader loader,HWND window,HINSTANCE instance,MenuSaveStore& saves,
                           bool disableIntro,std::filesystem::path assetDirectory)
    : midi_(window),sound_(instance,assetDirectory),surfaces_(std::move(loader)),
      backBuffer_(MenuBitmap{1280,960,std::vector<std::uint32_t>(1280u*960u,0xff000000u),2}),saves_(saves),
      state_(disableIntro ? START_TITLE : START_LOGO) {
    if(activeSaves)throw std::runtime_error("Only one Vulkan menu session is supported per process.");
    activeSaves=&saves_;
    try {
        if(!assetDirectory.empty()){
#ifdef MAGEBROS_LINUX
            const auto midiDirectory=magebros::vulkan::Wide((assetDirectory/"midi").u8string());
            const auto enhancedMusicDirectory=magebros::vulkan::Wide((assetDirectory.parent_path()/"Enhanced"/"music").u8string());
#else
            const auto midiDirectory=(assetDirectory/L"midi").wstring();
            const auto enhancedMusicDirectory=(assetDirectory.parent_path()/L"Enhanced"/L"music").wstring();
#endif
            midi_.SetDirectory(midiDirectory.c_str());
            midi_.SetEnhancedMusicDirectory(enhancedMusicDirectory.c_str());
        }
        saveData_.Reset();surfaces_.CreateSurface(0x1f7,0);
        for(const char* file:{"Music01.mid","Music02.mid","Music03.mid","Music04.mid","Music05.mid","Music06.mid"})midi_.Append(file);
        status_=std::make_unique<XStatusDisplay>(this);
    } catch(...) {activeSaves=nullptr;throw;}
}
XApplication::~XApplication() {process_.reset();status_.reset();activeSaves=nullptr;}
void XApplication::SetState(STATE state) {state_=state;}
void XApplication::SetSaveData(const XSaveData& value) {
    saveData_=value;
    auto& l=saveData_.levelStatus;
    if(l.bossDefeated[0]==1&&l.bossDefeated[1]==1&&l.bossDefeated[2]==1)l.maxSelWorld=3;
    modelChoices_={};musicVolume_=100;
    if(saveSlotNo>=0&&saveSlotNo<8){
        const auto key=SaveSlotKey(singlePlayer,saveSlotNo);
        saves_.GetModelChoices(key,modelChoices_);
        saves_.GetMusicVolume(key,musicVolume_);
    }
    menuOptions_.musicVolume=musicVolume_;
    midi_.SetVolume(musicVolume_);
}
void XApplication::DoSaveData() {
    if(saveSlotNo<0||saveSlotNo>=8)return;
#ifdef _WIN32
    SYSTEMTIME t{};GetLocalTime(&t);saveData_.month=static_cast<signed char>(t.wMonth);saveData_.day=static_cast<signed char>(t.wDay);
#else
    std::time_t now=std::time(nullptr);
    if(const auto* local=std::localtime(&now)){saveData_.month=static_cast<signed char>(local->tm_mon+1);saveData_.day=static_cast<signed char>(local->tm_mday);}
#endif
    const auto name=std::string(singlePlayer?"1P_SLOT":"2P_SLOT")+std::to_string(saveSlotNo);
    saves_.Set(name,&saveData_,sizeof(saveData_));
    saves_.SetModelChoices(name,modelChoices_);
    saves_.SetMusicVolume(name,musicVolume_);
}
bool XApplication::SetModelChoices(const MenuModelChoices& choices) {
    modelChoices_=choices;
    if(saveSlotNo<0||saveSlotNo>=8)return true;
    return saves_.SetModelChoices(SaveSlotKey(singlePlayer,saveSlotNo),modelChoices_);
}
bool XApplication::SetMusicVolume(int volume) {
    musicVolume_=std::clamp(volume,0,100);menuOptions_.musicVolume=musicVolume_;midi_.SetVolume(musicVolume_);
    if(saveSlotNo<0||saveSlotNo>=8)return true;
    return saves_.SetMusicVolume(SaveSlotKey(singlePlayer,saveSlotNo),musicVolume_);
}
void XApplication::SetMenuOptions(const MenuOptionsState& value) {
    menuOptions_=value;
    musicVolume_=menuOptions_.musicVolume=std::clamp(value.musicVolume,0,100);
    midi_.SetVolume(musicVolume_);
    menuOptionsChanged_=false;
}
void XApplication::UpdateMenuOptions(const MenuOptionsState& value) {
    SetMenuOptions(value);
    menuOptionsChanged_=true;
}
bool XApplication::ConsumeMenuOptionsChanged() {
    const bool changed=menuOptionsChanged_;
    menuOptionsChanged_=false;
    return changed;
}
void XApplication::FrameMove(DWORD frameCount) {
    frameCount=(std::min)(frameCount,static_cast<DWORD>(10));
    if(state_==IN_PROCESS && process_)process_->ProcessFrame(frameCount);
    if(state_==START_LOGO){
        process_.reset();process_=std::make_unique<XLogoObject>(this);screen_=START_LOGO;state_=IN_PROCESS;
    }else if(state_==START_TITLE){
        if(screen_==START_LOGO)input_.Clear();
        process_.reset();auto title=std::make_unique<XTitleObject>(this);
        if(firstTitle_) {title->SkipInitialFade();firstTitle_=false;}
        process_=std::move(title);screen_=START_TITLE;state_=IN_PROCESS;
    }else if(state_==START_SELSLOT){
        process_.reset();process_=std::make_unique<XSelectSlot>(this);screen_=START_SELSLOT;state_=IN_PROCESS;
    }else if(state_==START_SELLEVEL){
        process_.reset();process_=std::make_unique<XSelectLevelObject>(this);screen_=START_SELLEVEL;state_=IN_PROCESS;
    }else if(state_==START_GAME){
        startGameRequest_=true;state_=START_SELLEVEL;
    }
}
void XApplication::Render(int fps) {
    if (process_) process_->Render();
    if (fps < 0) return;
    if (!fpsNumber_) {
        fpsLabel_ = std::make_unique<JSprite>(&surfaces_, 0x0bf, 1);
        fpsNumber_ = std::make_unique<JNumber>(&surfaces_, 0x0bb, 10);
        fpsNumber_->SetNumDigits(3);
    }
    const auto position=magebros::vulkan::PlaceFps(fpsLabel_->GetWidth(),
        fpsLabel_->GetHeight(),fpsNumber_->GetDigitWidth());
    DrawSprite(fpsLabel_.get(), &backBuffer_, position.labelX, position.y);
    fpsNumber_->SetPosition(position.numberX, position.y);
    fpsNumber_->SetNumber(std::clamp(fps, 0, 999));
    fpsNumber_->Draw(&backBuffer_);
}
bool XApplication::ConsumeStartGameRequest() {const bool requested=startGameRequest_;startGameRequest_=false;return requested;}

JObject3D_Particle::JObject3D_Particle(XApplication* app,float width,float height) : app_(app),width_(width),height_(height) {}
JObject3D_Particle::~JObject3D_Particle() {if(texture_)app_->GetSurfaceList()->DestroySurface(texture_);}
void JObject3D_Particle::SetWorldPos(const D3DVECTOR& pos) {pos_=pos;}
void JObject3D_Particle::SetTexture(WORD id) {
    if(texture_)app_->GetSurfaceList()->DestroySurface(texture_);
    filteredTexture_={};
    texture_=id;if(id)app_->GetSurfaceList()->CreateSurface(id,0);
}
void JObject3D_Particle::SetAlphaFactor(float alpha) {alpha_=alpha;}
void JObject3D_Particle::Render2(const D3DMATRIX&) {
    if(!texture_)return;
    const auto* surface=app_->GetSurfaceList()->GetByResId(texture_)->GetDDSurface();
    const auto& src=surface->bitmap;
    auto& dst=app_->GetBackBuffer()->bitmap;
    // The original bottom confirmation band is projected by the title camera
    // at distance 500, vertical FOV pi/4. Preserve the other additive overlays.
    const bool transparent=alphaState_==ALPHA_TRANSPARENT;
    const float projection=transparent?240.0f/(500.0f*std::tan(3.14159265358979323846f/8.0f)):1.0f;
    const int logicalWidth=static_cast<int>(std::lround(width_*projection));
    const int logicalHeight=static_cast<int>(std::lround(height_*projection));
    const int scale=(std::max)(1,dst.pixelScale);
    const int width=logicalWidth*scale;
    const int height=logicalHeight*scale;
    if(width<=0||height<=0||src.width<=0||src.height<=0)return;
    if(filter_==FILTER_LINEAR&&(filteredTextureRevision_!=surface->revision||filteredTexture_.width!=width||filteredTexture_.height!=height)){
        filteredTexture_=FilterBitmap(src,0,src.height,width,height,1,false);
        filteredTextureRevision_=surface->revision;
    }
    const auto& texture=filter_==FILTER_LINEAR?filteredTexture_:src;
    const int left=(320+static_cast<int>(std::lround(pos_.x*projection))-logicalWidth/2)*scale;
    const int top=(240-static_cast<int>(std::lround(pos_.y*projection))-logicalHeight/2)*scale;
    const unsigned alpha=static_cast<unsigned>(std::clamp(alpha_,0.0f,1.0f)*(transparent?255.0f:256.0f));
    for(int y=(std::max)(0,top);y<(std::min)(dst.height,top+height);++y){
        const int sy=(y-top)*texture.height/height;
        const auto* row=texture.pixels.data()+static_cast<std::size_t>(sy)*texture.width;
        for(int x=(std::max)(0,left);x<(std::min)(dst.width,left+width);++x){
            const int sx=texture.width==width?x-left:(x-left)*texture.width/width;
            auto& destination=dst.pixels[static_cast<std::size_t>(y)*dst.width+x];
            const auto source=row[sx];
            if(transparent){
                const auto mix=[alpha](unsigned d,unsigned s){return (d*(255-alpha)+s*alpha)/255;};
                destination=0xff000000u|(mix((destination>>16)&255,(source>>16)&255)<<16)|
                    (mix((destination>>8)&255,(source>>8)&255)<<8)|mix(destination&255,source&255);
            }else AddPixel(destination,source,alpha);
        }
    }
}
