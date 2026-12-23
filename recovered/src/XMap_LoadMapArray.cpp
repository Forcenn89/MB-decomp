#include "recovered_map.hpp"
// Original 0x0044c7a0, 765 bytes. Character semantics remain byte-for-byte;
// no invented mapping of symbols to enemy types or meshes is introduced.
void XMap::_LoadMapArray(int resId) {
    JStringList mapLines;
    {
        JStringList resourceLines;
        int loaded=GetStringListFromResource(resourceLines,resId);
        (void)loaded; // return value was stored but not acted upon in original
        for(DWORD i=0;i<resourceLines.Count();++i) {
            JString line(resourceLines.GetString(i));
            if(line.Length()>0 && line.c_str()[0]!='_') mapLines.Append(line);
            else break;
        }
    }
    mapSizeX=5;
    mapSizeZ=static_cast<int>(mapLines.Count());
    wallArray=new BYTE[mapSizeZ]();
    floorArray=new BYTE[mapSizeZ*mapSizeX]();
    objectArray=new BYTE[mapSizeZ*mapSizeX]();
    for(int z=0;z<mapSizeZ;++z) {
        JString line(mapLines.GetString(mapSizeZ-z-1));
        for(int col=0;col<13;++col) {
            if(col==0) wallArray[z]=static_cast<BYTE>(line.c_str()[0]);
            else if(col==1) continue;
            else if(col>=2 && col<=6)
                floorArray[z*mapSizeX+col-2]=static_cast<BYTE>(line.c_str()[col]);
            else if(col==7) continue;
            else if(col>=8 && col<=12)
                objectArray[z*mapSizeX+col-8]=static_cast<BYTE>(line.c_str()[col]);
        }
    }
}
