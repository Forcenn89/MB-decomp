#include "platform.hpp"
#include "../menu/asset_paths.hpp"
#include "settings.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <stdexcept>
#include <vector>
#include <unordered_map>
#include <sys/wait.h>
#include <cstdlib>
#include <fstream>
#include <string>
#include <unistd.h>

namespace magebros::vulkan {
namespace {
struct Launcher {
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window{nullptr,SDL_DestroyWindow};
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer{nullptr,SDL_DestroyRenderer};
    std::unique_ptr<TTF_Font,decltype(&TTF_CloseFont)> font{nullptr,TTF_CloseFont},small{nullptr,TTF_CloseFont},large{nullptr,TTF_CloseFont};
    struct CachedText {
        std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture{nullptr,SDL_DestroyTexture};
        int width=0,height=0;
    };
    std::unordered_map<std::string,CachedText> textCache;
    struct Hit{SDL_Rect rect;std::function<void()> action;};
    std::vector<Hit> hits;
    Launcher(){
        window.reset(SDL_CreateWindow("Mage Bros. - Linux launcher",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,580,528,SDL_WINDOW_ALLOW_HIGHDPI));
        if(!window)throw std::runtime_error(SDL_GetError());
        renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC));
        if(!renderer)renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE));
        if(!renderer)throw std::runtime_error(SDL_GetError());
        SDL_RenderSetLogicalSize(renderer.get(),580,528);
        font.reset(OpenLinuxFont(16));small.reset(OpenLinuxFont(12));large.reset(OpenLinuxFont(23));
    }
    void Rect(SDL_Rect r,SDL_Color c){SDL_SetRenderDrawColor(renderer.get(),c.r,c.g,c.b,c.a);SDL_RenderFillRect(renderer.get(),&r);}
    void Label(const std::string& value,int x,int y,SDL_Color color={20,20,20,255},TTF_Font* f=nullptr,int maxWidth=0){
        if(value.empty())return;
        if(!f)f=font.get();
        const std::string key=std::to_string(reinterpret_cast<std::uintptr_t>(f))+":"+
            std::to_string(color.r)+":"+std::to_string(color.g)+":"+std::to_string(color.b)+":"+std::to_string(color.a)+":"+value;
        auto it=textCache.find(key);
        if(it==textCache.end()){
            std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(TTF_RenderUTF8_Blended(f,value.c_str(),color),SDL_FreeSurface);
            if(!surface)return;
            CachedText entry;
            entry.texture.reset(SDL_CreateTextureFromSurface(renderer.get(),surface.get()));
            if(!entry.texture)return;
            entry.width=surface->w;entry.height=surface->h;
            it=textCache.emplace(key,std::move(entry)).first;
        }
        const auto& text=it->second;
        SDL_Rect dest{x,y,maxWidth>0?std::min(text.width,maxWidth):text.width,text.height};
        SDL_Rect src{0,0,dest.w,text.height};
        SDL_RenderCopy(renderer.get(),text.texture.get(),&src,&dest);
    }
    void Button(SDL_Rect r,const std::string& value,std::function<void()> action,bool active=false){
        Rect(r,active?SDL_Color{190,215,240,255}:SDL_Color{224,224,224,255});
        Label(value,r.x+10,r.y+8,{20,20,20,255},font.get(),r.w-20);
        hits.push_back({r,std::move(action)});
    }
    void Check(int x,int y,const char* title,bool& value){
        Rect({x,y+5,16,16},{255,255,255,255});
        if(value)Label("x",x+3,y+1,{20,20,20,255},font.get());
        Label(title,x+24,y+1);
        hits.push_back({{x,y,250,27},[&value](){value=!value;}});
    }
    void Click(int x,int y){
        SDL_Point pt{x,y};
        for(auto it=hits.rbegin();it!=hits.rend();++it)if(SDL_PointInRect(&pt,&it->rect)){auto call=it->action;call();break;}
    }
};
bool AssetsReady(const std::filesystem::path& root){
    return std::filesystem::is_regular_file(AssetBitmapPath(root,0x1f7))&&std::filesystem::is_directory(root/"resources/rcdata")&&std::filesystem::is_directory(root/"midi");
}
bool ToolAvailable(const char* tool){
    const char* env=std::getenv("PATH");
    if(!env)return false;
    std::string paths(env);
    std::size_t start=0;
    while(start<=paths.size()){
        auto end=paths.find(':',start);
        auto dir=paths.substr(start,end==std::string::npos?end:end-start);
        auto file=std::filesystem::path(dir.empty()?".":dir)/tool;
        if(access(file.c_str(),X_OK)==0)return true;
        if(end==std::string::npos)break;
        start=end+1;
    }
    return false;
}
std::filesystem::path SelectGameFolder(std::string& status){
    const bool kde=ToolAvailable("kdialog"),zen=ToolAvailable("zenity");
    if(!kde&&!zen){status="Install kdialog or zenity to select a folder.";return {};}
    int fds[2];
    if(pipe(fds)!=0){status="Cannot open folder selector.";return {};}
    const pid_t pid=fork();
    if(pid==0){
        close(fds[0]);dup2(fds[1],STDOUT_FILENO);close(fds[1]);
        if(kde)execlp("kdialog","kdialog","--getexistingdirectory",".","--title","Select original Mage Bros. folder",static_cast<char*>(nullptr));
        else execlp("zenity","zenity","--file-selection","--directory","--title=Select original Mage Bros. folder",static_cast<char*>(nullptr));
        _exit(127);
    }
    close(fds[1]);
    if(pid<0){close(fds[0]);status="Cannot open folder selector.";return {};}
    std::string result;char buf[4096];ssize_t n;
    while((n=read(fds[0],buf,sizeof(buf)))>0)result.append(buf,n);
    close(fds[0]);int code=0;waitpid(pid,&code,0);
    if(!WIFEXITED(code)||WEXITSTATUS(code)!=0)return {};
    if(!result.empty()&&result.back()=='\n')result.pop_back();
    return result;
}
pid_t StartImport(const std::filesystem::path& source){
    const auto exe=ExecutableDirectory()/"MageBros_Launcher";
    const auto path=source.string();
    const auto binary=exe.string();
    const pid_t pid=fork();
    if(pid==0){
        execl(binary.c_str(),binary.c_str(),"--import-original",path.c_str(),static_cast<char*>(nullptr));
        _exit(127);
    }
    return pid;
}
pid_t Spawn(const std::filesystem::path& exe,const char* argument=nullptr){
    const auto path=exe.string();
    pid_t pid=fork();
    if(pid==0){
        if(argument)execlp(path.c_str(),path.c_str(),argument,static_cast<char*>(nullptr));
        else execlp(path.c_str(),path.c_str(),static_cast<char*>(nullptr));
        _exit(127);
    }
    return pid;
}
}
bool SaveRuntimeSettings(const StartupSettings& settings){return WriteLinuxSettings(ExecutableDirectory()/"linux-settings.cfg",settings);}
bool ShowStartupLauncher(StartupSettings& settings,const std::filesystem::path& assetDirectory){
    settings=LoadLinuxSettings(ExecutableDirectory()/"linux-settings.cfg");
    Launcher ui;
    bool ready=AssetsReady(assetDirectory);
    bool running=true,start=false,mapping=false;
    int capturePlayer=-1,captureAction=-1;
    KeyMapping draft=settings.keyMapping;
    std::array<GamepadState,8> previous=ReadLinuxControllers();
    std::vector<PixelSize> resolutions{{640,480},{800,600},{1024,768},{1280,720},{1280,800},{1280,960},{1280,1024},
        {1366,768},{1600,900},{1600,1200},{1920,1080},{1920,1200},{2560,1440},{2560,1600},{3440,1440},{3840,2160}};
    int resolution=0;
    for(unsigned i=0;i<resolutions.size();++i)if(resolutions[i].width==settings.resolution.width&&resolutions[i].height==settings.resolution.height)resolution=static_cast<int>(i);
    if(resolutions[resolution].width!=settings.resolution.width||resolutions[resolution].height!=settings.resolution.height){
        resolutions.push_back(settings.resolution);resolution=static_cast<int>(resolutions.size())-1;
    }
    bool aaList=false,resolutionList=false;
    std::string status=ready?"Imported data ready.":"Select the original Mage Bros. folder to import game data.";
    pid_t conversion=-1,importing=-1,linkPid=-1;
    auto stopCapture=[&](){capturePlayer=captureAction=-1;};
    while(running){
        // Rebuild hit targets from the same state as the visible frame.
        ui.hits.clear();ui.Rect({0,0,580,528},{240,240,240,255});
        ui.Label(mapping?"Key mapping":"Mage Bros.",20,18,{20,20,20,255},ui.large.get());
        ui.Label("VULKAN / LINUX / PATCH 154",318,26,{40,40,40,255},ui.small.get());
        if(mapping){
            static constexpr const char* names[]={"Up","Down","Left","Right","Back","Fire","Start","Jump"};
            static constexpr int order[]={0,1,2,3,6,4,5,7};
            ui.Label("PLAYER 1",24,65);ui.Label("PLAYER 2",301,65);
            for(int p=0;p<2;++p)for(int row=0;row<8;++row){
                const int a=order[row];const int x=p?301:24,y=93+row*40;
                ui.Label(names[a],x,y+8);const bool capturing=capturePlayer==p&&captureAction==a;
                ui.Button({x+75,y,175,35},capturing?"Press key / pad":LinuxBindingName(draft.players[p].actions[a]),
                    [&,p,a](){capturePlayer=p;captureAction=a;previous=ReadLinuxControllers();},capturing);
            }
            ui.Label("Each action: one physical key OR one controller input.",24,422,{50,50,50,255},ui.small.get());
            ui.Button({24,465,170,39},"Defaults",[&](){draft=DefaultKeyMapping();stopCapture();});
            ui.Button({300,465,120,39},"Save",[&](){
                auto next=settings;next.keyMapping=NormalizeKeyMapping(draft);
                if(!SaveRuntimeSettings(next)){
                    MessageBoxA(ui.window.get(),"Cannot write linux-settings.cfg.","Key mapping",MB_ICONERROR);
                    return;
                }
                settings=next;mapping=false;stopCapture();
            });
            ui.Button({436,465,120,39},"Abort",[&](){mapping=false;stopCapture();});
        }else{
            ui.Label("Game Setting",24,57);
            ui.Label("Change resolution:",24,88);
            const auto value=std::to_string(settings.resolution.width)+" x "+std::to_string(settings.resolution.height);
            ui.Button({239,80,317,32},value+"  v",[&](){resolutionList=!resolutionList;aaList=false;});
            ui.Check(24,127,"Disable intro",settings.disableIntro);ui.Check(306,127,"Fullscreen",settings.fullscreen);
            ui.Check(24,164,"Display FPS",settings.displayFps);ui.Check(306,164,"VSync",settings.vsync);
            ui.Check(306,201,"Ambient occlusion",settings.ambientOcclusion);ui.Check(24,238,"Dynamic lights",settings.dynamicLights);
            ui.Check(306,238,"Dynamic shadows",settings.dynamicShadows);ui.Check(24,275,"HD textures",settings.hdTextures);
            ui.Button({24,198,250,32},std::string("AA: ")+(settings.fxaa?"FXAA":settings.smaa?"SMAA":"Off")+"  v",[&](){aaList=!aaList;resolutionList=false;});
            ui.Button({24,312,250,35},"Key mapping",[&](){draft=settings.keyMapping;mapping=true;stopCapture();});
            ui.Button({306,312,250,35},conversion>0?"Converting...":"Convert music",[&](){
                if(conversion>0||importing>0)return;
                if(!ready){status="Missing imported MIDI data.";return;}
                conversion=Spawn(ExecutableDirectory()/"convert_music.sh");
                status=conversion>0?"Converting MIDI with GeneralUser GS...":"Cannot start converter.";
            });
            ui.Button({146,414,264,38},importing>0?"Importing...":"Select original game folder",[&](){
                if(importing>0||conversion>0)return;
                auto source=SelectGameFolder(status);
                if(source.empty())return;
                importing=StartImport(source);
                status=importing>0?"Importing original game resources...":"Cannot start import.";
            });
            ui.Label(status,24,370,{40,40,40,255},ui.small.get(),532);
            ui.Button({24,414,106,38},"Start",[&](){
                if(conversion>0||importing>0)return;
                if(!ready){status="Select the original game folder first.";return;}
                if(!SaveRuntimeSettings(settings)){status="Cannot write linux-settings.cfg.";return;}
                start=true;running=false;
            },ready);
            ui.Button({426,414,130,38},"Exit",[&](){if(conversion<=0&&importing<=0)running=false;});
            ui.Button({24,465,250,34},"GeneralUser GS License",[&](){
                if(linkPid<=0)linkPid=Spawn("xdg-open","https://github.com/planet-s/generaluser-gs/blob/master/LICENSE.txt");});
            ui.Button({306,465,250,34},"Download full game (free)",[&](){
                if(linkPid<=0)linkPid=Spawn("xdg-open","http://www.saitogames.com/magebros/");});
            if(aaList){
                // Overlay buttons take precedence over the underlying controls.
                ui.Rect({24,230,250,114},{210,210,210,255});
                ui.hits.push_back({{24,230,250,114},[](){}});
                for(int i=0;i<3;++i)ui.Button({24,230+i*38,250,36},i==0?"Off":i==1?"FXAA":"SMAA",[&,i](){settings.fxaa=i==1;settings.smaa=i==2;aaList=false;});
            }
            if(resolutionList){
                ui.Rect({24,97,532,328},{210,210,210,255});
                ui.hits.push_back({{24,97,532,328},[](){}});
                for(unsigned i=0;i<resolutions.size();++i){
                    const auto size=resolutions[i];
                    ui.Button({24+static_cast<int>(i%2)*267,99+static_cast<int>(i/2)*35,263,33},
                        std::to_string(size.width)+" x "+std::to_string(size.height),
                        [&,i](){resolution=static_cast<int>(i);settings.resolution=resolutions[i];resolutionList=false;},
                        static_cast<int>(i)==resolution);
                }
            }
        }
        SDL_RenderPresent(ui.renderer.get());
        SDL_Event event{};
        // Mouse movement is not used. Drop motion events so they cannot delay clicks.
        SDL_FlushEvent(SDL_MOUSEMOTION);
        if(SDL_WaitEventTimeout(&event,20)){
            if(event.type==SDL_QUIT){if(conversion<=0&&importing<=0)running=false;}
            else if(event.type==SDL_MOUSEBUTTONDOWN&&event.button.button==SDL_BUTTON_LEFT){
                ui.Click(event.button.x,event.button.y);
            }else if(event.type==SDL_KEYDOWN&&!event.key.repeat){
                if(mapping&&capturePlayer>=0){
                    const int code=LinuxScan(event.key.keysym.scancode);
                    if(code>=0){draft.players[capturePlayer].actions[captureAction]={static_cast<std::uint8_t>(code),GamepadBindingType::None,0};stopCapture();}
                }else if(event.key.keysym.scancode==SDL_SCANCODE_ESCAPE){
                    if(mapping){mapping=false;stopCapture();}
                    else if(resolutionList||aaList){resolutionList=aaList=false;}
                    else if(conversion<=0&&importing<=0)running=false;
                }
            }
        }
        if(mapping&&capturePlayer>=0){
            auto& p=draft.players[capturePlayer];
            if(LinuxCapturePad(p.actions[captureAction],p.controllerSlot,previous))stopCapture();
        }
        previous=ReadLinuxControllers();
        if(importing>0){
            int result=0;
            if(waitpid(importing,&result,WNOHANG)==importing){
                ready=AssetsReady(assetDirectory);
                if(WIFEXITED(result)&&WEXITSTATUS(result)==0&&ready)status="Import complete. Click Start.";
                else{
                    std::ifstream input(ExecutableDirectory()/"linux-import-error.txt");
                    std::string detail;std::getline(input,detail);
                    status=detail.empty()?"Import failed. See terminal output.":"Import failed: "+detail;
                }
                importing=-1;
            }
        }
        if(conversion>0){
            int result=0;
            if(waitpid(conversion,&result,WNOHANG)==conversion){
                status=WIFEXITED(result)&&WEXITSTATUS(result)==0?"Music converted into Enhanced/music.":"Conversion failed; see terminal output.";
                conversion=-1;
            }
        }
        if(linkPid>0&&waitpid(linkPid,nullptr,WNOHANG)==linkPid)linkPid=-1;
    }
    return start;
}
}
