#include "import_assets.hpp"
#include "../menu/required_assets.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>
#include <unistd.h>

namespace magebros::vulkan {
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<std::uint8_t>;
void require(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
std::uint16_t u16(const Bytes& b,std::size_t p){
    require(p<=b.size()&&b.size()-p>=2,"Invalid PE data.");
    return b[p]|(std::uint16_t(b[p+1])<<8);
}
std::uint32_t u32(const Bytes& b,std::size_t p){
    return u16(b,p)|(std::uint32_t(u16(b,p+2))<<16);
}
Bytes read(const fs::path& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    require(bool(in),"Cannot open input file.");
    auto n=in.tellg();require(n>0&&n<=256*1024*1024,"Invalid input size.");
    Bytes b(static_cast<std::size_t>(n));in.seekg(0);
    require(bool(in.read(reinterpret_cast<char*>(b.data()),n)),"Cannot read input file.");
    return b;
}
void write(const fs::path& path,const Bytes& b){
    fs::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(b.data()),b.size());out.close();
    require(bool(out),"Cannot write extracted resource.");
}
void put16(Bytes& b,std::size_t p,std::uint16_t v){b.at(p)=v;b.at(p+1)=v>>8;}
void put32(Bytes& b,std::size_t p,std::uint32_t v){put16(b,p,v);put16(b,p+2,v>>16);}
Bytes bitmap(const Bytes& dib){
    auto h=u32(dib,0);std::uint64_t off=h;
    if(h==12){auto bits=u16(dib,10);if(bits<=8)off+=(1ull<<bits)*3;}
    else {
        require(h>=40&&h<=dib.size(),"Invalid bitmap header.");
        auto bits=u16(dib,14);auto compression=u32(dib,16);auto colors=u32(dib,32);
        if(!colors&&bits<=8)colors=1u<<bits;
        off+=std::uint64_t(colors)*4;
        if(h==40&&(compression==3||compression==6))off+=compression==6?16:12;
    }
    require(off<=dib.size()&&dib.size()<=std::numeric_limits<std::uint32_t>::max()-14,"Invalid bitmap.");
    Bytes b(14+dib.size());put16(b,0,0x4d42);put32(b,2,b.size());put32(b,10,14+off);
    std::copy(dib.begin(),dib.end(),b.begin()+14);return b;
}
struct PE {
    Bytes b;
    struct Section{std::uint32_t va,raw,size;};
    std::vector<Section> sections;
    std::size_t base=0,limit=0;
    std::size_t offset(std::uint32_t rva,std::uint32_t size=1)const{
        for(auto s:sections)if(rva>=s.va&&std::uint64_t(rva)-s.va+size<=s.size){
            auto p=std::uint64_t(s.raw)+rva-s.va;
            require(p+size<=b.size(),"Invalid PE section.");return p;
        }
        throw std::runtime_error("Invalid resource address.");
    }
    explicit PE(const fs::path& path):b(read(path)){
        require(u16(b,0)==0x5a4d,"Not a Windows executable.");
        auto nt=u32(b,0x3c);require(u32(b,nt)==0x4550,"Invalid PE signature.");
        auto count=u16(b,nt+6), optSize=u16(b,nt+20);
        std::size_t opt=std::size_t(nt)+24;auto magic=u16(b,opt);
        require(magic==0x10b||magic==0x20b,"Unsupported PE format.");
        auto dirs=opt+(magic==0x10b?96:112);
        require(dirs+24<=opt+optSize,"Missing PE resource directory.");
        auto rva=u32(b,dirs+16),size=u32(b,dirs+20);
        require(rva&&size,"No PE resources.");
        auto sec=opt+optSize;
        for(unsigned i=0;i<count;++i,sec+=40)
            sections.push_back({u32(b,sec+12),u32(b,sec+20),u32(b,sec+16)});
        base=offset(rva,size);limit=size;
    }
    std::size_t rel(std::uint32_t p,std::size_t n)const{
        require(p<=limit&&n<=limit-p,"Invalid resource directory.");return base+p;
    }
    struct Entry{std::uint32_t name,child;};
    std::vector<Entry> entries(std::uint32_t p)const{
        auto q=rel(p,16);unsigned n=u16(b,q+12)+u16(b,q+14);
        rel(p,16+std::size_t(n)*8);std::vector<Entry> out;
        for(unsigned i=0;i<n;++i)out.push_back({u32(b,q+16+i*8),u32(b,q+20+i*8)});
        return out;
    }
    bool named(std::uint32_t name,const std::string& value)const{
        if(!(name&0x80000000u))return false;
        auto p=name&0x7fffffffu;auto q=rel(p,2);auto n=u16(b,q);
        rel(p,2+std::size_t(n)*2);if(n!=value.size())return false;
        for(unsigned i=0;i<n;++i)if(std::toupper(static_cast<unsigned char>(u16(b,q+2+i*2)&255))!=value[i])return false;
        return true;
    }
    std::map<unsigned,Bytes> resources(unsigned type,const std::string& label={})const{
        std::map<unsigned,Bytes> out;
        for(auto t:entries(0)){
            if(label.empty()?t.name!=type:!named(t.name,label))continue;
            require(t.child&0x80000000u,"Invalid resource type.");
            for(auto id:entries(t.child&0x7fffffffu)){
                if(id.name&0x80000000u||id.name>65535||!(id.child&0x80000000u))continue;
                auto langs=entries(id.child&0x7fffffffu);if(langs.empty())continue;
                auto lang=std::find_if(langs.begin(),langs.end(),[](auto e){return e.name==0x409;});
                if(lang==langs.end())lang=langs.begin();
                require(!(lang->child&0x80000000u),"Invalid resource leaf.");
                auto leaf=rel(lang->child,16);auto rva=u32(b,leaf),size=u32(b,leaf+4);
                require(size>0,"Empty resource.");auto p=offset(rva,size);
                out.emplace(id.name,Bytes(b.begin()+p,b.begin()+p+size));
            }
        }
        return out;
    }
};
std::string lower(std::string s){
    for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}
bool ImportLinuxAssets(const fs::path& source,const fs::path& destination,std::string& error){
    fs::path staging;
    try{
        require(fs::is_directory(source),"Select the original game folder.");
        std::vector<fs::path> exes;
        std::map<std::string,fs::path> files;
        for(const auto& e:fs::directory_iterator(source))if(e.is_regular_file()){
            files[lower(e.path().filename().string())]=e.path();
            if(lower(e.path().extension().string())==".exe")exes.push_back(e.path());
        }
        std::sort(exes.begin(),exes.end());
        fs::path exe;
        for(const auto& p:exes)try{
            PE pe(p);
            auto raw=pe.resources(10),bmp=pe.resources(2);
            if(raw.count(0x11c)&&bmp.count(246)){exe=p;break;}
        }catch(const std::exception&){}
        require(!exe.empty(),"No supported Mage Bros. executable found.");
        std::array<fs::path,6> midi;
        for(unsigned i=0;i<6;++i){
            char name[32];std::snprintf(name,sizeof(name),"music%02u.mid",i+1);
            auto it=files.find(name);if(it==files.end())it=files.find(std::string(name)+"i");
            require(it!=files.end(),"Missing Music01.mid - Music06.mid (or .midi).");
            auto data=read(it->second);
            require(data.size()>=14&&std::equal(data.begin(),data.begin()+4,"MThd")&&
                    data[4]==0&&data[5]==0&&data[6]==0&&data[7]==6,"Invalid MIDI file.");
            midi[i]=it->second;
        }
        auto unique=destination.parent_path()/(".MageBros-import-"+std::to_string(getpid()));
        require(fs::create_directory(unique),"Cannot create temporary import directory.");
        staging=unique;
        PE pe(exe);
        auto bmp=pe.resources(2),raw=pe.resources(10),wave=pe.resources(0,"WAVE");
        auto check=[](const auto& map,const auto& ids){
            for(auto id:ids)require(map.count(id)!=0,"Original game resources are incomplete.");
        };
        check(bmp,kRequiredBitmaps);check(raw,kRequiredRaw);check(wave,kRequiredWaves);
        auto resources=staging/"resources";
        for(auto& [id,data]:bmp)write(resources/"bitmap"/(std::to_string(id)+".bmp"),bitmap(data));
        for(auto& [id,data]:raw){
            write(resources/"rcdata"/(std::to_string(id)+".bin"),data);
            if(data.size()>=4&&std::equal(data.begin(),data.begin()+4,"xof "))
                write(staging/"models"/(std::to_string(id)+".x"),data);
        }
        for(auto& [id,data]:wave)write(resources/"wave"/(std::to_string(id)+".wav"),data);
        for(unsigned i=0;i<6;++i){
            char name[32];std::snprintf(name,sizeof(name),"Music%02u.mid",i+1);
            write(staging/"midi"/name,read(midi[i]));
        }
        // Preserve any previous import, including files added by the user.
        if(fs::exists(destination)){
            auto backup=destination.parent_path()/(".Extracted-backup-"+std::to_string(getpid()));
            require(!fs::exists(backup),"Import backup already exists.");
            fs::rename(destination,backup);
            try{fs::rename(staging,destination);}catch(...){fs::rename(backup,destination);throw;}
        }else fs::rename(staging,destination);
        staging.clear();error.clear();return true;
    }catch(const std::exception& e){
        error=e.what();
        if(!staging.empty()){std::error_code ec;fs::remove_all(staging,ec);}
        return false;
    }
}
}
