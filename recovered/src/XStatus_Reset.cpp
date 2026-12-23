#include "recovered_application.hpp"
// Original 0x00426120, 0x004261f0, 0x00426600. Preserve structure padding.
void XHeroStatus::Reset() {
    gold=0; life=5; magicPoint=10; magicLevel=0; wandType=0;
}
void XLevelStatus::Reset() {
    currentWorld=0; currentLevel=0;
    for(int i=0;i<4;++i) bossDefeated[i]=0;
    maxSelWorld=2;
    for(int i=0;i<4;++i) maxSelLevel[i]=0;
}
void XSaveData::Reset() {
    month=1; day=1;
    levelStatus.Reset(); heroStatusA.Reset(); heroStatusB.Reset();
}
