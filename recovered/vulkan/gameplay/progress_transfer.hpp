#pragma once

namespace magebros::vulkan {

// The menu reads the original save structure while gameplay uses an isolated
// compatibility structure. Keep every character field at this boundary.
template<class Destination,class Source>
void CopyHeroProgress(Destination& destination,const Source& source) {
    destination.gold=source.gold;
    destination.life=source.life;
    destination.magicPoint=source.magicPoint;
    destination.magicLevel=source.magicLevel;
    destination.wandType=source.wandType;
}

template<class Application,class Gameplay>
void CommitGameplayProgress(Application& app,const Gameplay& gameplay) {
    for(int i=0;i<2;++i)CopyHeroProgress(app.GetHeroStatus(i==0),gameplay.Status(i));
    app.DoSaveData();
}

} // namespace magebros::vulkan
