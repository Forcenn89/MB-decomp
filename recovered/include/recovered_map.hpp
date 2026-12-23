#pragma once
#include "recovered_application.hpp"

class JString {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct StringTestAccess;
#endif
public:
    enum StripType { LEADING=0, TRAILING=1, BOTH=2 };
    JString();
    explicit JString(char);
    explicit JString(int);
    explicit JString(const char*);
    JString(const JString&);
    const JString& operator=(const JString&);
    const JString& operator+=(char);
    const JString& operator+=(const JString&);
    virtual ~JString();
    const char* c_str() const;
    unsigned int Length() const;
    int FindChar(char, unsigned int) const;
    int IsEqualTo(const JString&) const;
    JString ExtractString(unsigned int, unsigned int) const;
    void ReplaceChar(char, char);
    void Strip(StripType, char);
    void ToUpper();
    void ToLower();
private:
    char* buffer;
};
JString operator+(const JString&,const JString&);
JString GetJustPath(const JString&);
JString GetCurrentPath();
JString ConvertToFullPath(const JString&,int);
JString ByteToHex(unsigned char);
unsigned char HexToByte(const JString&);
JString EncryptString(const JString&, const JString&);
JString DecryptString(const JString&, const JString&);
void _ByteXOR(const unsigned char* input, unsigned char* output,
              unsigned int bufferSize, const JString& key);

// PDB and JList.asm layout: each node stores a payload pointer and a next link.
struct ListItem {
    void* data;
    ListItem* next;
};
class JBaseList {
public:
    JBaseList();
    virtual ~JBaseList();
    void* GetData(DWORD index) const;
    DWORD Count() const;
    BYTE IsEmpty() const;
    void Append(void* data);
    void InsertBefore(DWORD index, void* data);
    void Remove(DWORD index);
    void Empty();
    ListItem* GetFirstItem() const;
protected:
    ListItem* GetLastItem() const;
    ListItem* GetItemAt(DWORD index) const;
private:
    DWORD count;
    ListItem* firstItem;
    JBaseList(const JBaseList&) = delete;
    JBaseList& operator=(const JBaseList&) = delete;
};
class JStringList {
public:
    JStringList(); virtual ~JStringList();
    DWORD Count() const;
    BYTE IsEmpty() const;
    void Append(const JString&);
    void Remove(DWORD index);
    const JString& GetString(DWORD) const;
    void Empty();
private:
    JBaseList list;
    JStringList(const JStringList&) = delete;
    JStringList& operator=(const JStringList&) = delete;
};
int GetStringListFromResource(JStringList&, int);
int GetStringListFromFile(JStringList&, const JString&);
int PutStringListToFile(const JStringList&, const JString&);
int GetStringListFromBinaryFile(JStringList&, const JString&);
int PutStringListToBinaryFile(const JStringList&, const JString&);
class JObject3D;
class JObject3D_Rect;
class JObject3DList;
class XCollideBox;
class XMap {
#ifdef MAGEBROS_ANALYSIS_TEST
    friend struct MapTestAccess;
#endif
public:
    XMap(XGameObject*, int);
    virtual ~XMap();
    void ProcessFrame();
    void Render();
    int GetMapSizeX() const;
    int GetMapSizeZ() const;
    int ConvertPosXToMapX(float posX, int lower) const;
    int ConvertPosZToMapZ(float posZ, int lower) const;
    int ConvertPosYToMapY(float posY) const;
    int GetFloorLevel(int x, int z) const;
    const D3DVECTOR& GetGoalPos() const;
    int CollisionCheckX(float& desiredX, const XCollideBox& collideBox) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& collideBox) const;
    int CollisionCheckY(float& desiredY, const XCollideBox& collideBox) const;
    int CollisionCheckX_Floor(float& desiredX, const XCollideBox& collideBox,
                              int floorLevel) const;
    int CollisionCheckZ_Floor(float& desiredZ, const XCollideBox& collideBox,
                              int floorLevel) const;
    int CollisionCheckY(float& desiredY, const float& posX,
                        const float& posZ) const;
    int IsBlocked(int mapX, int mapZ, int mapY) const;
    int IsBlockedFloat(float posX, float posZ, float posY) const;
    int IsFloorLevelDifferent(int mapX, int mapZ, int floorHeight) const;
    int IsInvisibleBlock(int mapX, int mapZ) const;
    int UseWater() const;
    int ReadyForWarp() const;
    void CloseWarpZone();
protected:
    int _IsOutsideMap(int mapX, int mapZ) const;
    void _LoadMapArray(int);
    void _ConstructFloorAndWall();
    void _ConstructWallObjects();
    void _ConstructObjects();
    void _CreateFloor(JObject3DList& mapChipList, int heightLevel,
                      float posX, float posZ);
    void _CreateBridge(JObject3DList& mapChipList, int heightLevel,
                       float posX, float posZ);
    void _CreateWalls(JObject3DList& mapChipList, int wallHeightLevel,
                      int x, int z, float posX, float posZ);
    void _CreateBackWalls(JObject3DList& mapChipList, unsigned char type,
                          float posZ);
    void _CreateSideWalls(JObject3DList& mapChipList,
                          JObject3DList& undergroundList);
    void _CreateUnderground(JObject3DList& undergroundList, int x, int z,
                            float posX, float posZ);
    void _CreateGoal(int heightLevel, float posX, float posZ);
private:
    XGameObject* game;
    unsigned int localCounter;
    int useWater;
    BYTE *wallArray, *floorArray, *objectArray;
    JObject3D *mapChipObj, *undergroundObj;
    JObject3D_Rect* goalObj;
    int mapSizeX, mapSizeZ;
    WORD mapTextureId;
    D3DVECTOR goalPos;
    int readyForWarp;
};
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(JString)==8, "PDB JString");
static_assert(sizeof(JBaseList)==12, "PDB JBaseList");
static_assert(sizeof(JStringList)==16, "PDB JStringList");
static_assert(sizeof(XMap)==68, "PDB XMap");
#endif
