#pragma once
#include "../menu/startup_launcher.hpp"
#include <fstream>
#include <filesystem>
#include <system_error>
#include <limits>
#include <stdexcept>
namespace magebros::vulkan {
inline StartupSettings LoadLinuxSettings(const std::filesystem::path& path) {
    StartupSettings s;
    std::ifstream in(path);std::string key;long long a,b,c,d,e;
    while(in>>key){
        if(key=="resolution"){if(!(in>>a>>b))break;if(a>=640&&a<=7680&&b>=480&&b<=4320)s.resolution={static_cast<unsigned>(a),static_cast<unsigned>(b)};}
        else if(key=="binding"){
            if(!(in>>a>>b>>c>>d>>e))break;
            if(a>=0&&a<2&&b>=0&&b<8&&c>=0&&c<=255&&d>=0&&d<=6&&e>=0&&e<=31)
                s.keyMapping.players[a].actions[b]={static_cast<std::uint8_t>(c),static_cast<GamepadBindingType>(d),static_cast<std::uint8_t>(e)};
        }else if(key=="controller"){
            if(!(in>>a>>b))break;
            if(a>=0&&a<2&&b>=0&&b<8)s.keyMapping.players[a].controllerSlot=static_cast<std::uint8_t>(b);
        }else{
            if(!(in>>a))break;
            if(key=="disableIntro")s.disableIntro=a!=0;
            else if(key=="displayFps")s.displayFps=a!=0;
            else if(key=="fullscreen")s.fullscreen=a!=0;
            else if(key=="vsync")s.vsync=a!=0;
            else if(key=="aa"){s.fxaa=a==1;s.smaa=a==2;}
            else if(key=="ao")s.ambientOcclusion=a!=0;
            else if(key=="lights")s.dynamicLights=a!=0;
            else if(key=="shadows")s.dynamicShadows=a!=0;
            else if(key=="hd")s.hdTextures=a!=0;
        }
        in.ignore(std::numeric_limits<std::streamsize>::max(),'\n');
    }
    s.keyMapping=NormalizeKeyMapping(s.keyMapping);return s;
}
inline bool WriteLinuxSettings(const std::filesystem::path& path,const StartupSettings& s){
    auto temp=path;temp+=".tmp";
    try{
        std::ofstream out(temp,std::ios::trunc);
        out<<"resolution "<<s.resolution.width<<' '<<s.resolution.height<<'\n'
           <<"disableIntro "<<s.disableIntro<<'\n'<<"displayFps "<<s.displayFps<<'\n'
           <<"fullscreen "<<s.fullscreen<<'\n'<<"vsync "<<s.vsync<<'\n'
           <<"aa "<<(s.fxaa?1:s.smaa?2:0)<<'\n'<<"ao "<<s.ambientOcclusion<<'\n'
           <<"lights "<<s.dynamicLights<<'\n'<<"shadows "<<s.dynamicShadows<<'\n'<<"hd "<<s.hdTextures<<'\n';
        const auto mapping=NormalizeKeyMapping(s.keyMapping);
        for(unsigned p=0;p<2;++p){
            out<<"controller "<<p<<' '<<unsigned(mapping.players[p].controllerSlot)<<'\n';
            for(unsigned a=0;a<8;++a){const auto& b=mapping.players[p].actions[a];
                out<<"binding "<<p<<' '<<a<<' '<<unsigned(b.keyboardScan)<<' '<<unsigned(b.gamepadType)<<' '<<unsigned(b.gamepadCode)<<'\n';}
        }
        out.close();if(!out)throw std::runtime_error("Cannot write settings");
        std::filesystem::rename(temp,path);return true;
    }catch(...){std::error_code ec;std::filesystem::remove(temp,ec);return false;}
}
}
