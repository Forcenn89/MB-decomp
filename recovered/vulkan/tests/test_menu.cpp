#include "menu_compat.hpp"
#include "../bitmap_filter.hpp"
#include "../screen_layout.hpp"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

extern "C" unsigned long mciSendStringA(const char*,char*,unsigned int,HWND){return 0;}
extern "C" UINT mciGetDeviceIDA(const char*) {return 1;}

MenuBitmap LoadBitmap(WORD id) {
    const auto path=std::string("baseline_stage1/assets/bitmap_bmp/RT_BITMAP_")+std::to_string(id)+"_0409.bmp";
    std::ifstream f(path,std::ios::binary);
    const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(f),{}};
    if(bytes.size()<54)throw std::runtime_error("missing or invalid bitmap "+path);
    const auto u16=[&](std::size_t pos) -> std::uint16_t {
        if(pos+2>bytes.size())throw std::runtime_error("short bitmap");
        return static_cast<std::uint16_t>(bytes[pos]|(bytes[pos+1]<<8));
    };
    const auto u32=[&](std::size_t pos) -> std::uint32_t {
        if(pos+4>bytes.size())throw std::runtime_error("short bitmap");
        return static_cast<std::uint32_t>(bytes[pos])|(static_cast<std::uint32_t>(bytes[pos+1])<<8)|
               (static_cast<std::uint32_t>(bytes[pos+2])<<16)|(static_cast<std::uint32_t>(bytes[pos+3])<<24);
    };
    const auto offset=u32(10),header=u32(14),width=u32(18),rawHeight=u32(22);
    const auto bpp=u16(28);
    const auto signedHeight=static_cast<std::int32_t>(rawHeight);
    if(u16(0)!=0x4d42 || header!=40 || !width || width>4096 || signedHeight==0 ||
       signedHeight < -4096 || signedHeight>4096 || u32(30)!=0 ||
       (bpp!=4 && bpp!=8 && bpp!=24))throw std::runtime_error("unsupported bitmap "+path);
    const auto height=static_cast<std::uint32_t>(signedHeight<0 ? -signedHeight : signedHeight);
    const std::uint64_t stride=((static_cast<std::uint64_t>(width)*bpp+31)/32)*4;
    if(offset+stride*height>bytes.size())throw std::runtime_error("truncated bitmap "+path);
    MenuBitmap bitmap{static_cast<int>(width),static_cast<int>(height),std::vector<std::uint32_t>(static_cast<std::size_t>(width)*height)};
    for(std::uint32_t y=0;y<height;++y)for(std::uint32_t x=0;x<width;++x){
        const auto row=offset+stride*(signedHeight>0 ? height-y-1 : y);
        std::size_t color;
        if(bpp==24)color=static_cast<std::size_t>(row+x*3);
        else {
            const auto packed=bytes[static_cast<std::size_t>(row+(bpp==8?x:x/2))];
            const auto index=bpp==8?packed:((x%2==0)?(packed>>4):(packed&15));
            color=14+header+static_cast<std::size_t>(index)*4;
            if(color+3>offset)throw std::runtime_error("invalid bitmap palette "+path);
        }
        bitmap.pixels[static_cast<std::size_t>(y)*width+x]=0xff000000u|
            (static_cast<std::uint32_t>(bytes[color+2])<<16)|
            (static_cast<std::uint32_t>(bytes[color+1])<<8)|bytes[color];
    }
    bitmap.opaque=true;
    return bitmap;
}
void Key(XApplication& app,int scan) {
    app.GetDInput()->SetKey(scan,true);app.FrameMove(1);app.GetDInput()->SetKey(scan,false);
}
void Advance(XApplication& app,int n=30) { for(int i=0;i<n;++i)app.FrameMove(10); }
void SaveImage(XApplication& app,const char* path) {
    app.Render();const auto& b=app.GetBackBuffer()->bitmap;std::ofstream f(path,std::ios::binary);
    f<<"P6\n"<<b.width<<" "<<b.height<<"\n255\n";
    for(auto p:b.pixels){const char rgb[]={static_cast<char>(p>>16),static_cast<char>(p>>8),static_cast<char>(p)};f.write(rgb,3);}
}
std::vector<std::uint32_t> OpaqueSpritePixels(MenuBitmap image,int scale,int frames=1,int frame=0) {
    const int width=image.width,height=image.height/frames;
    IDirectDrawSurface7 source(std::move(image));
    const RECT from{0,frame*height,width,(frame+1)*height};
    const RECT to{0,0,width,height};
    const auto render=[&](std::uint32_t background){
        IDirectDrawSurface7 result(MenuBitmap{width*scale,height*scale,
            std::vector<std::uint32_t>(static_cast<std::size_t>(width)*height*scale*scale,background),scale});
        result.Blt(&to,&source,&from,0x01008000u,nullptr);
        return std::move(result.bitmap.pixels);
    };
    auto pixels=render(0xff000000u);
    const auto onWhite=render(0xffffffffu);
    for(std::size_t i=0;i<pixels.size();++i)
        if(pixels[i]!=onWhite[i])pixels[i]=0;
    return pixels;
}

void CheckLevelCursors() {
    MenuSaveStore saves;XApplication app(LoadBitmap,nullptr,nullptr,saves);
    auto& level=app.GetLevelStatus();level.maxSelWorld=3;
    for(auto& unlocked:level.maxSelLevel)unlocked=9;
    app.SetState(XApplication::START_SELLEVEL);app.FrameMove(1);Advance(app);
    level.currentLevel=2;
    app.Render();
    const auto& map=app.GetBackBuffer()->bitmap;
    const auto mageIcon=LoadBitmap(0x1fd),dash=LoadBitmap(0x223),label=LoadBitmap(0x226);
    const int dotWidth=LoadBitmap(0x224).width;
    const int dotX=130+2*(dotWidth/2+dash.width/2);
    const int dotY=126+LoadBitmap(0x222).height-label.height/2+label.height+4;
    const int mageLeft=dotX-9,mageTop=dotY-12;
    const int dashLeft=dotX+dotWidth/2;
    const int scale=map.pixelScale;
    const auto magePixels=OpaqueSpritePixels(mageIcon,scale);
    const auto dashPixels=OpaqueSpritePixels(dash,scale);
    bool checkedOverlap=false;
    for(int y=0;y<dash.height*scale;++y)for(int x=0;x<dash.width*scale;++x){
        const int sx=(dashLeft-mageLeft)*scale+x,sy=(dotY-mageTop)*scale+y;
        if(sx<0||sx>=mageIcon.width*scale||sy<0||sy>=mageIcon.height*scale)continue;
        const auto dashPixel=dashPixels[static_cast<std::size_t>(y)*dash.width*scale+x];
        const auto magePixel=magePixels[static_cast<std::size_t>(sy)*mageIcon.width*scale+sx];
        if(!dashPixel||!magePixel||dashPixel==magePixel)continue;
        assert(map.pixels[static_cast<std::size_t>(dotY*scale+y)*map.width+dashLeft*scale+x]==magePixel);
        checkedOverlap=true;
    }
    assert(checkedOverlap);

    Key(app,0xcd);Key(app,0x1c); // Enter SELECT LEVEL.
    for(const auto selection:{std::pair<int,int>{0,0},{0,1},{0,9},{3,9}}){
        level.currentWorld=selection.first;level.currentLevel=selection.second;app.Render();
        const auto& frame=app.GetBackBuffer()->bitmap;
        // Exact original mage location and padding: XTitle 0x004647c5.
        const int dotWidth=LoadBitmap(0x224).width,dashWidth=LoadBitmap(0x223).width;
        const int dotX=130+selection.second*(dotWidth/2+dashWidth/2);
        const auto worldLabel=LoadBitmap(static_cast<WORD>(0x226+selection.first));
        int worldY=126+LoadBitmap(0x222).height;
        for(int world=0;world<selection.first;++world)worldY+=LoadBitmap(static_cast<WORD>(0x226+world)).height+34;
        const int dotY=worldY-worldLabel.height/2+worldLabel.height+4;
        const auto mage=LoadBitmap(0x1fd);
        const int x=dotX-9+mage.width/2,y=dotY-12+mage.height/2+2;
        const auto check=[&](WORD id,int cx,int cy){
            const auto sprite=LoadBitmap(id);const int height=sprite.height/2;
            const int left=(cx-sprite.width/2)*scale,top=(cy-height/2)*scale;
            bool matched=false;
            for(int animation=0;animation<2;++animation){
                const auto pixels=OpaqueSpritePixels(sprite,scale,2,animation);
                bool matches=true,hasOpaquePixel=false;
                for(int sy=0;sy<height*scale;++sy)for(int sx=0;sx<sprite.width*scale;++sx){
                    const auto pixel=pixels[static_cast<std::size_t>(sy)*sprite.width*scale+sx];
                    if(!pixel)continue;
                    hasOpaquePixel=true;
                    assert(left+sx>=0&&left+sx<frame.width&&top+sy>=0&&top+sy<frame.height);
                    if(frame.pixels[static_cast<std::size_t>(top+sy)*frame.width+left+sx]!=pixel)matches=false;
                }
                matched=matched||(matches&&hasOpaquePixel);
            }
            assert(matched);
        };
        const int hpad=LoadBitmap(0xd0).width/4,vpad=LoadBitmap(0x236).width/4;
        check(0xd0,x+hpad-20,y);check(0xd1,x+hpad+20,y);
        check(0x236,x+vpad,y-20);check(0x235,x+vpad,y+20);
        if(selection.first==0&&selection.second==1)SaveImage(app,"verify23/screens/level_cursor.ppm");
    }
}
void CheckStartupIntroAndFps() {
    MenuSaveStore saves;
    XApplication app(LoadBitmap,nullptr,nullptr,saves,false);
    app.FrameMove(1);
    assert(app.CurrentScreen()==XApplication::START_LOGO);
    app.Render();
    IDirectDrawSurface7 logo(LoadBitmap(0x2d1));
    const auto& screen=app.GetBackBuffer()->bitmap;
    const int scale=screen.pixelScale;
    assert(screen.pixels.front()==0xffffffffu);
    IDirectDrawSurface7 expected(MenuBitmap{screen.width,screen.height,
        std::vector<std::uint32_t>(screen.pixels.size(),0xffffffffu),scale});
    const int width=logo.bitmap.width,height=logo.bitmap.height;
    const int left=screen.width/scale/2-width/2,top=screen.height/scale/2-height/2;
    const RECT source{0,0,width,height},target{left,top,left+width,top+height};
    expected.Blt(&target,&logo,&source,0x01000000u,nullptr);
    assert(screen.pixels==expected.bitmap.pixels);
    app.Render(123);
    const auto fps=magebros::vulkan::PlaceFps(38,22,14);
    for(int digit=0;digit<3;++digit){
        bool visible=false;
        const int start=(fps.numberX+digit*14)*scale;
        for(int y=fps.y*scale;y<(fps.y+22)*scale;++y)
            for(int x=start;x<start+14*scale;++x){
                const auto pixel=static_cast<std::size_t>(y)*screen.width+x;
                visible|=screen.pixels[pixel]!=expected.bitmap.pixels[pixel];
            }
        assert(visible);
    }
    Advance(app,94);app.FrameMove(9);
    assert(app.CurrentScreen()==XApplication::START_LOGO);
    app.FrameMove(1);
    assert(app.CurrentScreen()==XApplication::START_TITLE);
}

int main() {
    using magebros::vulkan::BilinearBitmapSample;
    using magebros::vulkan::MixBitmapRgb;
    const auto start=BilinearBitmapSample(0,2,3),middle=BilinearBitmapSample(1,2,3),end=BilinearBitmapSample(2,2,3);
    assert(start.first==0&&start.fraction==0&&end.first==1&&end.second==1&&end.fraction==0);
    assert(middle.first==0&&middle.second==1&&middle.fraction==128);
    assert(MixBitmapRgb(0xfffe0040u,0xff00fe80u,middle.fraction)==0xff7f7f60u);
    const auto exact=BilinearBitmapSample(4,8,8);
    assert(exact.first==4&&exact.fraction==0);
    CheckStartupIntroAndFps();
    std::filesystem::create_directories("verify23/screens");
    {
        JDInput input;
        input.SetKey(0xc8,true);input.UpdateInputState();assert(input.GetKeyboardPressed(0xc8));
        input.UpdateInputState();assert(!input.GetKeyboardPressed(0xc8));
        input.SetKey(0xc8,false);input.SetKey(0xc8,true);input.UpdateInputState();assert(input.GetKeyboardPressed(0xc8));
        input.Clear();input.UpdateInputState();assert(!input.GetKeyboardPressed(0xc8));
        IDirectDrawSurface7 src(MenuBitmap{2,2,{0xff000000u,0xffff0000u,0xff00ff00u,0xff0000ffu}});
        IDirectDrawSurface7 dst(MenuBitmap{4,4,std::vector<std::uint32_t>(16,0xff999999u)});
        RECT from{0,0,2,2},to{-2,-2,2,2};
        dst.Blt(&to,&src,&from,0x01008000u,nullptr);
        assert(dst.bitmap.pixels[0]!=0xff0000ffu && dst.bitmap.pixels[0]!=0xff999999u);
        assert(dst.bitmap.pixels[5]==0xff0000ffu && dst.bitmap.pixels[15]==0xff999999u);
        std::fill(dst.bitmap.pixels.begin(),dst.bitmap.pixels.end(),0xff999999u);
        to={0,0,4,4};dst.Blt(&to,&src,&from,0x01008000u,nullptr);
        assert(dst.bitmap.pixels[0]==0xff999999u && dst.bitmap.pixels[3]==0xffff0000u);
        assert(dst.bitmap.pixels[1]==0xffb27373u);
    }
    {
        // A cached sprite is still blended against the current backdrop.
        // The second frame and clipped draws must match the generic scaler.
        const MenuBitmap sheet{2,4,{0xffff00ffu,0xffff0000u,0xff00ff00u,0xff0000ffu,
                                   0xff123456u,0xfffedcbau,0x80804020u,0xffff00ffu}};
        IDirectDrawSurface7 original(sheet),cached(sheet,true);
        for(const auto background:{0xffabcdefu,0xff012345u}){
            for(const RECT from:{RECT{0,0,2,2},RECT{0,2,2,4}}){
                const RECT to{-1,1,1,3};
                IDirectDrawSurface7 expected(MenuBitmap{6,6,std::vector<std::uint32_t>(36,background),2});
                IDirectDrawSurface7 actual(expected.bitmap);
                expected.Blt(&to,&original,&from,0x01008000u,nullptr);
                actual.Blt(&to,&cached,&from,0x01008000u,nullptr);
                assert(actual.bitmap.pixels==expected.bitmap.pixels);
            }
        }
    }
    {
    MenuSaveStore session;
    XSaveData original{};original.Reset();original.levelStatus.currentWorld=0;original.levelStatus.currentLevel=1;original.levelStatus.maxSelLevel[0]=1;original.heroStatusA.gold=123;
    session.Set("1P_SLOT0",&original,sizeof(original));
    XApplication app(LoadBitmap,nullptr,nullptr,session);
    app.FrameMove(1);assert(app.CurrentScreen()==XApplication::START_TITLE);
    SaveImage(app,"verify23/screens/title.ppm");
    Key(app,0xd0);SaveImage(app,"verify23/screens/title_down.ppm");
    Key(app,0xc8);Key(app,0x1c);Key(app,0x1c);Advance(app);
    assert(app.CurrentScreen()==XApplication::START_SELSLOT);Advance(app);
    SaveImage(app,"verify23/screens/slots.ppm");
    const auto& slotBitmap=app.GetBackBuffer()->bitmap;
    const int stride=slotBitmap.width,scale=slotBitmap.pixelScale;
    const auto slotFrame=slotBitmap.pixels;
    Key(app,0xd3);SaveImage(app,"verify23/screens/delete.ppm");
    const auto& deleteFrame=app.GetBackBuffer()->bitmap.pixels;
    // Confirmation no longer replaces the contents of the selected slot.
    for(int y=68*scale;y<105*scale;++y)for(int x=0;x<stride;++x) {
        const auto pixel=static_cast<std::size_t>(y)*stride+x;
        assert(slotFrame[pixel]==deleteFrame[pixel]);
    }
    // The original 600x70 world-space quad projects across the screen at
    // y=405..480; clear margins must be dark, not additive or transparent.
    for(int y:{410,440,470})for(int x:{30,40,600,610}){
        const auto p=deleteFrame[static_cast<std::size_t>(y*scale)*stride+x*scale];
        assert(((p>>16)&255)<=26&&((p>>8)&255)<=26&&(p&255)<=26);
    }
    Key(app,0x01);app.Render();
    assert(session.Get("1P_SLOT0",&original,sizeof(original)));
    Key(app,0xd3);
    Key(app,0xcb);Key(app,0x1c);
    XSaveData check{};assert(!session.Get("1P_SLOT0",&check,sizeof(check)));
    Key(app,0x1c);Advance(app);
    assert(app.CurrentScreen()==XApplication::START_SELLEVEL);Advance(app);
    SaveImage(app,"verify23/screens/level.ppm");
    Key(app,0xcd);Key(app,0x1c);Key(app,0xd0);
    assert(app.GetLevelStatus().currentWorld==1);
    Key(app,0x1c);Key(app,0xcb);Key(app,0x1c);Advance(app);
    assert(app.ConsumeStartGameRequest());assert(!app.ConsumeStartGameRequest());
    assert(session.Get("1P_SLOT0",&check,sizeof(check)) && check.levelStatus.currentWorld==1);
    assert(original.levelStatus.currentWorld==0 && original.heroStatusA.gold==123);
    app.FrameMove(1);assert(app.CurrentScreen()==XApplication::START_SELLEVEL);
    }
    {
        MenuSaveStore session;
        XApplication app(LoadBitmap,nullptr,nullptr,session);
        app.FrameMove(1);Key(app,0x1c);Key(app,0xd0);Key(app,0x1c);Advance(app);
        assert(!app.singlePlayer && app.CurrentScreen()==XApplication::START_SELSLOT);
        Advance(app);Key(app,0x01);Advance(app);
        assert(app.CurrentScreen()==XApplication::START_TITLE);
        Advance(app);Key(app,0x01);Advance(app);assert(app.IsExitRequested());
    }
    {
        MenuSaveStore session;XApplication app(LoadBitmap,nullptr,nullptr,session);
        app.FrameMove(1);Key(app,0xd0);Key(app,0x1c);
        assert(app.ConsumeCustomMapsRequest()&&!app.ConsumeCustomMapsRequest()&&!app.ConsumeMapEditorRequest());
    }
    {
        MenuSaveStore session;XApplication app(LoadBitmap,nullptr,nullptr,session);
        app.FrameMove(1);Key(app,0xd0);Key(app,0xd0);Key(app,0x1c);
        assert(app.ConsumeMapEditorRequest()&&!app.ConsumeMapEditorRequest()&&!app.ConsumeCustomMapsRequest());
    }
    CheckLevelCursors();
    std::cout<<"PASS: optional original logo, FPS display, recovered title, delete panel, map cursor and start request\n";
}
