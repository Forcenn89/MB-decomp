#pragma once

// Narrow compatibility boundary for the reconstructed hero and collision code.
// It intentionally lives in its own namespace, separate from the Win32 menu.
#include "../level/level_data.hpp"
#include "../gamepad.hpp"
#include "../input_mapping.hpp"
#include "../screen_layout.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace magebros::vulkan::legacy {
using WORD=std::uint16_t;
inline constexpr WORD ParticleDrawResource(WORD texture,WORD frame=0){return static_cast<WORD>(0x8000u|(static_cast<std::uint32_t>(texture)<<4)|(frame&0x0fu));}
inline constexpr WORD HudDrawResource(WORD texture,WORD frame=0){return static_cast<WORD>(0x4000u|(static_cast<std::uint32_t>(texture)<<4)|(frame&0x0fu));}
struct D3DVECTOR { float x=0,y=0,z=0;D3DVECTOR()=default;D3DVECTOR(float x_,float y_,float z_):x(x_),y(y_),z(z_){} };
inline D3DVECTOR MakeD3DVector(float x,float y,float z) { return {x,y,z}; }
inline D3DVECTOR operator+(const D3DVECTOR& a,const D3DVECTOR& b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline D3DVECTOR operator-(const D3DVECTOR& a,const D3DVECTOR& b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline D3DVECTOR operator*(const D3DVECTOR& a,float v){return {a.x*v,a.y*v,a.z*v};}
inline D3DVECTOR operator*(float v,const D3DVECTOR& a){return a*v;}
inline D3DVECTOR operator/(const D3DVECTOR& a,float v){return a*(1.0f/v);}
inline D3DVECTOR& operator*=(D3DVECTOR& a,float v){a=a*v;return a;}
inline D3DVECTOR& operator-=(D3DVECTOR& a,const D3DVECTOR& b){a=a-b;return a;}
inline float Magnitude(const D3DVECTOR& a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
inline D3DVECTOR Normalize(const D3DVECTOR& a){const float m=Magnitude(a);return m>0.0f?a/m:D3DVECTOR{};}
struct D3DMATRIX { float values[16]{}; };
class XApplication; class XGameObject; class XHeroBase; class XCollideBox;class JObject3D_Particle;
class XHeroFire;class XHeroFireList;class XEnemyBase;class XEnemyList;class XTorchList;class XEnemy_FloorFan;class XStaticObj_GenieLamp;
class JSoundList;class JMidiList;
struct JSplineData{D3DVECTOR pos{},velocity{};float distance=0;JSplineData();};
class JSpline{public:JSpline();virtual ~JSpline();void Init(int);void Deinit();int AddNode(const D3DVECTOR&);int MergeEnds();D3DVECTOR GetPosition(const float&) const;float GetTotalDistance() const;const D3DVECTOR& GetNodePos(int) const;
protected:void Reset();
private:int maxNodes,nodeIndex;float maxDistance;JSplineData* list;};
void D3DUtil_SetIdentityMatrix(D3DMATRIX&);void D3DMath_MatrixMultiply(D3DMATRIX&,D3DMATRIX&,D3DMATRIX&);int D3DMath_VectorMatrixMultiply(D3DVECTOR&,D3DVECTOR&,D3DMATRIX&);
D3DVECTOR Spline_GetPosition(const D3DVECTOR&,const D3DVECTOR&,const D3DVECTOR&,const D3DVECTOR&,float);
struct XHeroInput { int keyRight,keyLeft,keyUp,keyDown,keyControlUsed,button1Pressed,button1Down,button2Pressed,button2Down;float valueX,valueY; };
struct XHeroStatus { short gold=0; signed char life=5,magicPoint=10,magicLevel=0,wandType=0; };
struct DrawPart {
 std::uint16_t resource=0;
 D3DVECTOR position{};
 float yaw=0,pitch=0,roll=0,scale=1,alpha=1;
 bool white=false,screenSpace=false;
 float scaleX=1.0f,scaleY=1.0f,scaleZ=1.0f;
 HudAnchor anchor=HudAnchor::Center;
 std::uint32_t drawId=0;
 std::array<float,4> clipXZ{{-.5f,.5f,-.5f,.5f}};bool clipEnabled=false;
};
struct CollisionShape {std::vector<std::array<float,3>> vertices;std::vector<std::uint32_t> indices;};
using CollisionLoader=std::function<CollisionShape(WORD)>;
class JDInput {
public:
 void SetKey(int code,bool down); void BeginFrame(); void Clear();
 void SetKeyMapping(const ::magebros::vulkan::KeyMapping& mapping);
 bool UsesStandardDirectionGamepad(int player) const;
 void SetGamepadState(int player,const ::magebros::vulkan::GamepadState& state);
 int GetActionState(int player,::magebros::vulkan::GameAction action,bool includeAnalog=true) const;
 int GetActionPressed(int player,::magebros::vulkan::GameAction action) const;
 int GetKeyboardState(int k) const; int GetKeyboardPressed(int k) const;
 int GetJoyButtonPressed(int player,int button) const; int GetJoyButtonState(int player,int button) const;
 int GetJoyDirectionPressed(int player,int direction) const;
 float GetJoyDirValueX(int player) const; float GetJoyDirValueY(int player) const;
private:
 std::array<bool,256> held_{},pending_{},pressed_{};
 std::array<::magebros::vulkan::GamepadState,2> gamepads_{};
 std::array<std::array<bool,4>,2> joyHeld_{},joyPending_{},joyPressed_{};
 std::array<std::array<bool,4>,2> joyDirectionHeld_{},joyDirectionPending_{},joyDirectionPressed_{};
 std::array<bool,2> joyInitialized_{};
 ::magebros::vulkan::KeyMapping mapping_=::magebros::vulkan::DefaultKeyMapping();
 std::array<std::array<bool,8>,2> actionHeld_{},actionPending_{},actionPressed_{};
 std::array<bool,2> actionInitialized_{};
 void RefreshMappedActions();
};
struct JModelList {
 std::vector<DrawPart> draws;
 CollisionLoader loader;
 std::unordered_map<WORD,std::shared_ptr<const CollisionShape>> collisions;
 std::uint32_t AllocateDrawId(){return ++lastDrawId_;}
private:
 std::uint32_t lastDrawId_=0;
};
class JObject3DX {
public:
 JObject3DX(JModelList* list,WORD id):list_(list),frames_{id}{if(list_)part_.drawId=list_->AllocateDrawId();}
 void AppendFrame(WORD id){frames_.push_back(id);} void SetCollisionModel(WORD);
 void SetCurrentFrame(int frame){if(frame>=0 && static_cast<std::size_t>(frame)<frames_.size())frame_=frame;}
 void SetPos(D3DVECTOR p){part_.position=p;} void SetYaw(float v){part_.yaw=v;} void SetPitch(float v){part_.pitch=v;}void SetRoll(float v){part_.roll=v;}
 void SetScale(const D3DVECTOR& v){part_.scale=v.x;}void UpdateWorldMatrix(){} void UseWhiteMaterial(int white){part_.white=white!=0;} void Render();
 int CheckCollision(const JObject3DX&) const;int CheckCollision_Sphere(const D3DVECTOR&,const float&) const;
private:JModelList* list_;std::vector<WORD> frames_;int frame_=0;DrawPart part_{};std::shared_ptr<const CollisionShape> collision_;
};
class XShadow {
public:
 XShadow(XGameObject*,float);~XShadow();void SetPos(const D3DVECTOR&);void Render();
private:XGameObject* game_;float size_;D3DVECTOR pos_{};std::vector<std::uint32_t> drawIds_;
};
class XShadowSimple {
public:
 XShadowSimple(XGameObject*,float);~XShadowSimple();void SetPos(const D3DVECTOR&);void SetPosXZ(const D3DVECTOR&);void SetFloorLevel(int);void SetScale(float);void Render();
private:XGameObject* game_;float size_,scale_,actorY_;int floorLevel_;bool hasFloorLevel_;
 D3DVECTOR pos_{};std::uint32_t drawId_=0;
};
class XCollideBox {
public:
 XCollideBox(XApplication*,float,float); XCollideBox(XApplication*,const D3DVECTOR&); virtual ~XCollideBox();
 const float& WidthX() const;const float& WidthZ() const;const float& WidthHalfX() const;const float& WidthHalfZ() const;const float& Height() const;
 const D3DVECTOR& Pos() const;const D3DVECTOR& Node1() const;const D3DVECTOR& Node2() const;
 void SetPos(const D3DVECTOR&);void SetPosX(const float&);void SetPosZ(const float&);void SetPosY(const float&);
 int CollisionCheck(const D3DVECTOR&) const;int CollisionCheck(const XCollideBox&) const;
 int CollisionCheckX(float&,const XCollideBox&,int) const;int CollisionCheckZ(float&,const XCollideBox&,int) const;int CollisionCheckY(float&,const XCollideBox&) const;void Render();
private:XApplication* app;D3DVECTOR pos;JObject3DX* model;float widthX,widthZ,widthHalfX,widthHalfZ,height;D3DVECTOR node1,node2;
};
class XStaticObjBase {
public:
 XStaticObjBase(XApplication* app,const D3DVECTOR& pos,float width,float height)
  :box_(std::make_unique<XCollideBox>(app,width,height)){box_->SetPos(pos);}
 XStaticObjBase(XApplication* app,const D3DVECTOR& pos,const D3DVECTOR& size)
  :box_(std::make_unique<XCollideBox>(app,size)){box_->SetPos(pos);}
 const XCollideBox& GetCollideBox() const{return *box_;}
 int Enabled() const{return enabled_;}int BlockFire() const{return blockFire_;}
 void SetEnabled(int value){enabled_=value!=0;}void SetBlockFire(int value){blockFire_=value!=0;}
private:std::unique_ptr<XCollideBox> box_;int enabled_=1,blockFire_=1;
};
class XCollideSphere {
public:XCollideSphere(XApplication*,float);virtual ~XCollideSphere();void SetPos(const D3DVECTOR&);void Render();
private:XApplication* app;D3DVECTOR pos;float radius;JObject3DX* model;
};
class XMap {
public:
 explicit XMap(LevelData level);
 int ConvertPosXToMapX(float,int) const;int ConvertPosZToMapZ(float,int) const;int ConvertPosYToMapY(float) const;
 int GetFloorLevel(int,int) const;int IsBlocked(int,int,int) const;int IsFloorLevelDifferent(int,int,int) const;int IsInvisibleBlock(int,int) const;
 int CollisionCheckY(float& desiredY,float posX,float posZ) const;
 int IsBlockedFloat(float x,float z,float y) const{return IsBlocked(ConvertPosXToMapX(x,1),ConvertPosZToMapZ(z,1),ConvertPosYToMapY(y));}
 int CollisionCheckX(float&,const XCollideBox&) const;int CollisionCheckZ(float&,const XCollideBox&) const;int CollisionCheckY(float&,const XCollideBox&) const;
 int CollisionCheckX_Floor(float&,const XCollideBox&,int) const;int CollisionCheckZ_Floor(float&,const XCollideBox&,int) const;
 int UseWater() const{return level_.hasWater;} int ReadyForWarp() const{return ready_;}unsigned int GoalTimer() const{return goalTimer_;}void CloseWarpZone(){ready_=false;goalTimer_=0;}
 void TickGoal(int lit,int total,bool bossDefeated);void ResetGoal(){ready_=false;goalTimer_=0;}
 const D3DVECTOR& GetGoalPos() const{return goal_;} const LevelData& Data() const{return level_;}
private:LevelData level_;D3DVECTOR goal_{};bool hasGoal_=false,hasBoss_=false,ready_=false;unsigned int goalTimer_=0;
};
class XStaticObj_GenieLamp {
public:enum MOVESTATE:int{NORMAL=0,SHAKE=1};XStaticObj_GenieLamp(XGameObject*,const D3DVECTOR&);~XStaticObj_GenieLamp();void ProcessFrame();void Render();MOVESTATE GetMoveState() const{return moveState;}const D3DVECTOR& GetHolePos() const{return holePos;}const XCollideBox& GetCollideBox() const{return *collideBox;}void StartShaking();
private:XGameObject* game;unsigned int localCounter;MOVESTATE moveState;D3DVECTOR pos,holePos;JObject3DX* model;XShadowSimple* shadow;XCollideBox* collideBox;
};
class XCollisionList {
public:
 void SetApplication(XApplication* app){app_=app;}void SetGame(XGameObject* game){game_=game;}
 XStaticObjBase* CreateCollideBox(const D3DVECTOR&,float,float);XStaticObjBase* CreateCollideBox(const D3DVECTOR&,const D3DVECTOR&);
 XStaticObj_GenieLamp* CreateGenieLamp(const D3DVECTOR&);void Add(XApplication*,D3DVECTOR,float,float,float);void Clear();void ProcessFrame();void Render();
 int CollisionCheck(const D3DVECTOR&) const;int CollisionCheck_Fire(const D3DVECTOR&) const;
 int CollisionCheckX(float&,const XCollideBox&,int) const;int CollisionCheckZ(float&,const XCollideBox&,int) const;int CollisionCheckY(float&,const XCollideBox&) const;
private:XApplication* app_=nullptr;XGameObject* game_=nullptr;std::vector<std::unique_ptr<XStaticObjBase>> boxes_;std::unique_ptr<XStaticObj_GenieLamp> genieLamp_;
};
class JObject3D_Shadow;
class XShadowOnPlatform {
public:
 explicit XShadowOnPlatform(XGameObject*);virtual ~XShadowOnPlatform();
 void SetPlatformBoxPtr(XCollideBox*);void Render();
private:void RenderShadow(XHeroBase*,std::uint32_t);XGameObject* game;XCollideBox* pPlatformBox;
 std::array<std::uint32_t,2> drawIds_{};
};
class XPlatformBase {
public:
 XPlatformBase(XGameObject*,int,const D3DVECTOR&);virtual ~XPlatformBase();
 const int& GetOID() const;const int& GetFloorLevel() const;const XCollideBox& GetCollideBox() const;
 void SetFloorLevel(int);void SetHeroAAbove(int);void SetHeroBAbove(int);virtual void Render();virtual void ProcessFrame()=0;
protected:
 void _UpdateWorldMatrix();void _UpdatePosX(float&,int&);void _UpdatePosZ(float&,int&);void _SetPosX(const float&);void _SetPosZ(const float&);void _SetPosY(const float&);
 void _CollisionCheckY_Hero();void _PushHeroX(const float&);void _PushHeroZ(const float&);void _PushHeroY(const float&);
 XGameObject* game;int OID;unsigned int localCounter;D3DVECTOR startPos,pos;int floorLevel;float moveSpeed;int heroAAbove,heroBAbove;JObject3DX* model;XCollideBox* collideBox;XShadowOnPlatform* shadowOnPlatform;
};
class XPlatform_Elevator:public XPlatformBase {
public:enum MOVESTATE:int{NON=0,WAIT=1,MOVEUP=2,MOVEDOWN=3};XPlatform_Elevator(XGameObject*,int,const D3DVECTOR&,int);~XPlatform_Elevator() override;void Render() override;void ProcessFrame() override;
protected:void _ProcessFrame_Wait();void _ProcessFrame_MoveUp();void _ProcessFrame_MoveDown();
private:MOVESTATE moveState;JObject3DX* baseModel;int upOnly;float verticalSpeed,minPosY;
};
class XPlatform_AutoX:public XPlatformBase {public:XPlatform_AutoX(XGameObject*,int,const D3DVECTOR&);~XPlatform_AutoX() override;void ProcessFrame() override;private:int increasingPos;};
class XPlatform_AutoZ:public XPlatformBase {public:XPlatform_AutoZ(XGameObject*,int,const D3DVECTOR&);~XPlatform_AutoZ() override;void ProcessFrame() override;private:int increasingPos;};
class XPlatform_RightOnly:public XPlatformBase {
public:enum MOVESTATE:int{NON=0,WAIT=1,MOVE=2,STOP=3};XPlatform_RightOnly(XGameObject*,int,const D3DVECTOR&);~XPlatform_RightOnly() override;void ProcessFrame() override;
private:MOVESTATE moveState;
};
class XPlatform_Drop:public XPlatformBase {
public:enum MOVESTATE:int{NON=0,WAIT=1,DROP=2};XPlatform_Drop(XGameObject*,int,const D3DVECTOR&);~XPlatform_Drop() override;void ProcessFrame() override;
private:MOVESTATE moveState;float verticalSpeed;
};
class XPlatform_Stay:public XPlatformBase {public:XPlatform_Stay(XGameObject*,int,const D3DVECTOR&);~XPlatform_Stay() override;void ProcessFrame() override;};
class XPlatformList {
public:
 explicit XPlatformList(XGameObject* game=nullptr);virtual ~XPlatformList();void SetGame(XGameObject* game){this->game=game;}
 XPlatformBase* CreatePlatform(const D3DVECTOR&,unsigned char);void Empty();int CollisionCheck(const D3DVECTOR&) const;
 int CollisionCheckX(float&,const XCollideBox&,int) const;int CollisionCheckZ(float&,const XCollideBox&,int) const;int CollisionCheckY(float&,const XCollideBox&);
 int CollisionCheckX(float&,const XPlatformBase&) const;int CollisionCheckZ(float&,const XPlatformBase&) const;
 XPlatformBase* GetLastCollidePlatform() const;void ProcessFrame();void Render();
protected:int GetNullIndex() const;
private:XGameObject* game;XPlatformBase* array[35];XPlatformBase* lastCollidePlatform;int lastOID;
};
class XCamera {public:const D3DVECTOR& GetLookAtPos() const{return target_;}void SetZ(float z){target_.z=z;}const D3DMATRIX& GetViewMatrix() const{return view_;}
 void SetViewport(std::uint32_t width,std::uint32_t height){if(width&&height)visibleRange_=(std::max)(400.0f,300.0f*static_cast<float>(width)/height);}
 int IsVisible(const D3DVECTOR& p) const;int IsUpdatable(const D3DVECTOR& p) const;
 void StartShaking(float magnitude){shakeMagnitude_=magnitude;}
 void ProcessShakeFrame(){
  ++localTime_;target_.y=120.0f;
  if(!(shakeMagnitude_>0.0f))return;
  constexpr float fullTurn=6.2831854820251465f;
  const float phase=static_cast<float>(localTime_%8u)*(fullTurn/8.0f);
  target_.y+=std::sin(phase)*shakeMagnitude_;
  shakeMagnitude_-=0.02f;if(shakeMagnitude_<0.0f)shakeMagnitude_=0.0f;
 }
 void ResetShaking(){localTime_=0;shakeMagnitude_=0.0f;target_.y=120.0f;}
private:D3DVECTOR target_{140,120,160};D3DMATRIX view_{};unsigned int localTime_=0;float shakeMagnitude_=0.0f;float visibleRange_=400.0f;};
class XParticleList {
public:
 void SetGame(XGameObject* game){game_=game;}
 void CreateLandEffect(const D3DVECTOR&);void CreateWaterWave(const D3DVECTOR&,int,int);void CreateSmoke(const D3DVECTOR&);void CreateLampSteam(const D3DVECTOR&);void CreateWarpRing(const D3DVECTOR&);void CreateHammerEffect(const D3DVECTOR&);void CreateHeroWarpPhoton(int);void CreateEnemyExplode(const D3DVECTOR&,int);void CreateBulletExplode(const D3DVECTOR&);void CreateWizardFireFlash(const D3DVECTOR&);
 void CreateHeroFireSmoke(const D3DVECTOR&,int,int);void CreateHeroFireFlash(const D3DVECTOR&,int,int);void CreateTorchFire1(const D3DVECTOR&);void CreateTorchFire2(const D3DVECTOR&);void CreateCandleFire1(const D3DVECTOR&);void CreateCandleFire2(const D3DVECTOR&);void CreateGetCoinEffect(const D3DVECTOR&);
 void Tick();void Render(JModelList&) const;void Clear(){items_.clear();}
private:
 struct Item {
  D3DVECTOR pos; WORD texture; float size,alpha; int life,age;
  int photon=0,heroA=0;
  float angle=0,height=0,distFactor=1,speedFactor=1;
  D3DVECTOR velocity{};
  int frameDuration=0,frameCount=1,currentFrame=0;
  float baseSize=0,alphaStep=0,minAlpha=0.05f,riseSpeed=0,shrinkRate=1;
  float growthRate=0,growthDecay=1;
  bool flicker=false,randomFrames=false,expired=false,verticalFlash=false;
  float sizeIncrement=0;
  int fadeAfter=0;
  std::uint32_t drawId=0;
 };
 void Add(Item);
 void CreateFloorImpact(const D3DVECTOR&,float size,float growth,int fadeAfter);
 std::vector<Item> items_;XGameObject* game_=nullptr;
};
class XCoin {
public:
 enum LIVESTATE:int{NON=0,NORMAL=1};enum MOVESTATE:int{STAY=0,BOUNCE=1};enum TYPE:int{SMALL=0,MEDIUM=1,HEART=2};
 XCoin(XGameObject*,const D3DVECTOR&,TYPE);virtual ~XCoin();const LIVESTATE& GetState() const;void SetFloorLevel(int);void SetRotationSpeed(float);void SetMoveState(const MOVESTATE&);
 int CollisionCheck_Hero(XHeroBase&);void Render();void ProcessFrame();
protected:void _ProcessFrame_Bounce();void _UpdateWorldMatrix();
private:XGameObject* game;TYPE type;LIVESTATE liveState;MOVESTATE moveState;unsigned int localCounter;D3DVECTOR pos;float yaw;int floorLevel;float verticalSpeed,radius,rotSpeed;unsigned int goldValue;JObject3DX* model;XShadowSimple* shadow;
};
class XCoinList {
public:explicit XCoinList(XGameObject* game=nullptr);virtual ~XCoinList();void SetGame(XGameObject* game){this->game=game;}
 XCoin* CreateCoin(const D3DVECTOR&);XCoin* CreateHeart(const XEnemyBase&);XCoin* CreateEnemyCoin(const XEnemyBase&);void Empty();void ProcessFrame();void Render();
protected:int GetNullIndex() const;
private:XGameObject* game;XCoin* coinArray[200];
};
#include "legacy_boss_types.hpp"
class JObject3D_Particle {
public:JObject3D_Particle(XApplication* app,float width,float):app_(app),width_(width){}void Scale(const D3DVECTOR& v){scale_*=v.x;}
 void SetTexture(WORD id){texture_=id;}void SetWorldPos(const D3DVECTOR& p){pos_=p;}void SetUV(float u0,float,float v0,float,float){frame_=static_cast<WORD>((u0>=0.0f?static_cast<int>(u0*4.0f):0)+(v0>=0.0f?static_cast<int>(v0*4.0f)*4:0));}
 void SetAlphaFactor(float alpha){alpha_=alpha;}void Render2(const D3DMATRIX&);
private:XApplication* app_;float width_,scale_=1,alpha_=1;WORD texture_=0,frame_=0;D3DVECTOR pos_{};std::uint32_t drawId_=0;
};
class XBulletBase {
public:enum LIVESTATE:int{NON=0,NORMAL=1};XBulletBase(XGameObject*,const D3DVECTOR&);virtual ~XBulletBase();const LIVESTATE& GetState() const;int CollisionCheck_Fire(const XHeroFire&);virtual void Render();virtual void ProcessFrame();
protected:int _CollisionCheck_Hero(XHeroBase&);void _UpdateWorldMatrix();XGameObject* game;LIVESTATE liveState;unsigned int localCounter;D3DVECTOR pos;float yaw,pitch,radius;JObject3DX* model;XShadow* shadow;XCollideSphere* sphere;
};
class XBulletList {
public:explicit XBulletList(XGameObject*);virtual ~XBulletList();void CreateCannonBall(const D3DVECTOR&,int);void CreateCannonRBall(const D3DVECTOR&,float);void CreateNeedleBall(const D3DVECTOR&,float);void CreateRocket(const D3DVECTOR&);void CreateFlame(const D3DVECTOR&,float,float);void CreateWizardFire(const D3DVECTOR&,float);int CollisionCheck_Fire(const XHeroFire&);void Empty();void ProcessFrame();void Render();
protected:int GetNullIndex() const;
private:XGameObject* game;XBulletBase* array[50]{};
};
class XBullet_Cannon:public XBulletBase{public:XBullet_Cannon(XGameObject*,const D3DVECTOR&,int);~XBullet_Cannon() override;void ProcessFrame() override;private:int dir;};
class XBullet_CannonRBall:public XBulletBase{public:XBullet_CannonRBall(XGameObject*,const D3DVECTOR&,float);~XBullet_CannonRBall() override;void ProcessFrame() override;private:float verticalSpeed;};
class XBullet_NeedleBall:public XBulletBase{public:XBullet_NeedleBall(XGameObject*,const D3DVECTOR&,float);~XBullet_NeedleBall() override;void ProcessFrame() override;private:float speedFactor,verticalSpeed;XHeroBase* targetHero;};
class XBullet_Rocket:public XBulletBase{public:enum SUBSTATE:int{MOVEUP=0,LAUNCH=1};XBullet_Rocket(XGameObject*,const D3DVECTOR&);~XBullet_Rocket() override;void ProcessFrame() override;private:void _ProcessFrame_MoveUp();void _ProcessFrame_Launch();SUBSTATE subState;float speed;};
class XBullet_Flame:public XBulletBase{public:enum SUBSTATE:int{MOVE=0,STOP=1};XBullet_Flame(XGameObject*,const D3DVECTOR&,float,float);~XBullet_Flame() override;void Render() override;void ProcessFrame() override;private:SUBSTATE subState;float speed,dirYaw,dirPitch;int frame;JObject3D_Particle* particle;};
class XBullet_WizardFire:public XBulletBase{public:XBullet_WizardFire(XGameObject*,const D3DVECTOR&,float);~XBullet_WizardFire() override;void ProcessFrame() override;private:float speed,scale;};
class XStatusDisplay {
public:
 void ShowLostGoldMessage(int isHeroA,int gold){if(isHeroA){lostGoldA=gold;lostGoldTimerA=500;}else{lostGoldB=gold;lostGoldTimerB=500;}}
 void ProcessFrame(){++localCounter;if(lostGoldTimerA>0)--lostGoldTimerA;if(lostGoldTimerB>0)--lostGoldTimerB;}
 unsigned int localCounter=0;int lostGoldA=0,lostGoldB=0,lostGoldTimerA=0,lostGoldTimerB=0;
};
struct SoundEvent { WORD id=0;float pan=0.0f; };
class JSoundList{
public:
 JSoundList(std::vector<WORD>* sounds,std::vector<float>* pans):sounds_(sounds),pans_(pans){}
 void PlayMono(WORD id,float,int){if(sounds_){sounds_->push_back(id);if(pans_)pans_->push_back(0.0f);}}
 void PlayStereo(WORD id,float pan,float,int){if(sounds_){sounds_->push_back(id);if(pans_)pans_->push_back(pan);}}
private:std::vector<WORD>* sounds_;std::vector<float>* pans_;
};
class JMidiList{
public:
 void Stop(){stopRequested_=true;}
 bool TakeStopRequest(){const bool requested=stopRequested_;stopRequested_=false;return requested;}
private:bool stopRequested_=false;
};
class XApplication {
public:
 bool singlePlayer=true;JDInput* GetDInput(){return &input;}JModelList* GetModelList(){return &models;}
 struct LevelStatus{int currentWorld=0,currentLevel=0;};LevelStatus& GetLevelStatus(){return level;}
 XHeroStatus& GetHeroStatus(int heroA){return status[heroA?0:1];}XStatusDisplay* GetStatusDisplay(){return &display;}
 JSoundList* GetSoundList(){return &soundList;}JMidiList* GetMidiList(){return &midiList;}
 void PlaySoundA(WORD id,float soundPosZ,float cameraPosZ){const float pan=(soundPosZ-cameraPosZ)/240.0f;if(pan>-2.0f&&pan<2.0f){sounds.push_back(id);soundPans.push_back(pan);}}
 JDInput input;JModelList models;std::array<XHeroStatus,2> status{};XStatusDisplay display;std::vector<WORD> sounds;std::vector<float> soundPans;JSoundList soundList{&sounds,&soundPans};JMidiList midiList;LevelStatus level;
};
class XGameObject {
public:XApplication* app=nullptr;XCamera* camera=nullptr;XMap* map=nullptr;XCollisionList* staticObjList=nullptr;XCollisionList* candleList=nullptr;
 XPlatformList* platformList=nullptr;XHeroFireList* heroFireList=nullptr;XParticleList* particleList=nullptr;XBossBase* boss=nullptr;
 XHeroBase *heroA=nullptr,*heroB=nullptr;XEnemyList* enemyList=nullptr;XTorchList* torchList=nullptr;XBulletList* bulletList=nullptr;XCoinList* coinList=nullptr;int barrelCount=0;
 XHeroBase* GetCloserHero(const D3DVECTOR&) const;float FindDistanceToCloserHero(const D3DVECTOR&) const;float FindDistanceToCloserHeroXZ(const D3DVECTOR&) const;float FindDirToCloserHero(const D3DVECTOR&) const;
};
class XHeroBase {
 friend class XEnemy_FloorFan;
public:
 enum LIVESTATE:int{NON=0,NORMAL=1,WARP=2,DYING=3,DEAD=4,COMPLETED=5};enum JUMPSTATE:int{LAND=0,JUMP=1,FALL=2};
 explicit XHeroBase(XGameObject*);virtual ~XHeroBase();virtual int IsHeroA() const=0;virtual void _UpdateInput()=0;
 const JObject3DX& GetModel() const;const D3DVECTOR& GetPos() const;D3DVECTOR GetCenterPos() const;const XCollideBox& GetCollideBox() const;
 float GetYaw() const;LIVESTATE GetLiveState() const;JUMPSTATE GetJumpState() const;void UpdateMagicLevel();int BeingDamage() const;int HeroAbove() const;
 int CollisionCheck(const D3DVECTOR&) const;int CollisionCheckX(float&,const XCollideBox&) const;int CollisionCheckZ(float&,const XCollideBox&) const;int CollisionCheckY(float&,const XCollideBox&) const;
 void SetStartPos(const D3DVECTOR&);void SetPos(const D3DVECTOR&);void SetPosX(const float&);void SetPosZ(const float&);void SetPosY(const float&);void SetHeroAbove(int);
 void IncreaseLife();void IncreaseGold(int);void DecreaseGold(int);void IncreasePushX(const float&);void IncreasePushZ(const float&);void IncreasePushY(const float&);
 void Damage();void StartDying();void KnockBack(const D3DVECTOR&);void Reset();void Render();void ProcessFrame(XHeroBase&);
protected:
 void _UpdateWorldMatrix();int _GetKeyDir() const;
 int beingPushedByFloorFan;XGameObject* game;LIVESTATE liveState;JUMPSTATE jumpState;unsigned int localCounter,walkCounter;
 D3DVECTOR startPos,pos;float yaw,pitch;int wandOut,heroAbove,beingKnockBack;float knockBackDir,knockBackSpeed;D3DVECTOR push;
 float verticalSpeed,warpRotSpeed;int mpRecoveryCounter,mpRecoveryFrames,damageCounter;JObject3DX *bodyModel,*wandModel;XShadow* shadow;XCollideBox* collideBox;XHeroInput input;
};
class XHeroA:public XHeroBase { public:explicit XHeroA(XGameObject*);~XHeroA() override;int IsHeroA() const override;protected:void _UpdateInput() override; };
class XHeroB:public XHeroBase { public:explicit XHeroB(XGameObject*);~XHeroB() override;int IsHeroA() const override;protected:void _UpdateInput() override; };
class XHeroFire {
public:
    enum STATE : int { NON = 0, MOVE = 1 };

    XHeroFire(XGameObject* game, const D3DVECTOR& pos, float angle,
              XHeroBase* ownerHero, int large);
    virtual ~XHeroFire();
    const STATE& GetState() const;
    const float& GetRadius() const;
    const D3DVECTOR& GetPos() const;
    XHeroBase* GetOwnerHero() const;
    void Render(const D3DMATRIX& viewMatrix);
    virtual void ProcessFrame();

protected:
    XGameObject* game;
    XHeroBase* ownerHero;
    unsigned int localTime;
    STATE state;
    D3DVECTOR pos;
    float angle;
    float verticalSpeed;
    float radius;
    int large;
    XCollideSphere* sphere;
    JObject3D_Particle* particle;
};

class XHeroFireList {
public:
    explicit XHeroFireList(XGameObject* game);
    virtual ~XHeroFireList();
    void CreateFire(XHeroBase* hero);
    void Create8Way(XHeroBase* hero);
    void Empty();
    void ProcessFrame();
    void Render(const D3DMATRIX& viewMatrix);
    int GetActiveCount() const {int count=0;for(const auto* fire:fireArray)if(fire)++count;return count;}

protected:
    int GetNullIndex() const;
    void _CreateFire_Normal(XHeroBase* hero, float angle, int large);
    void _CreateFire_Chase(XHeroBase* hero, float angle, int large);
    void _WandNormal(XHeroBase* hero);
    void _WandNormal2(XHeroBase* hero);
    void _WandNormal3(XHeroBase* hero);
    void _WandChase(XHeroBase* hero);
    void _WandChase2(XHeroBase* hero);
    void _WandChase3(XHeroBase* hero);

private:
    XGameObject* game;
    XHeroFire* fireArray[30];
};

class XHeroFire_Chase : public XHeroFire {
public:
    XHeroFire_Chase(XGameObject* game, const D3DVECTOR& pos, float angle,
                    XHeroBase* ownerHero, int large);
    ~XHeroFire_Chase() override;
    void ProcessFrame() override;

private:
    XEnemyBase* targetEnemy;
    XBossBase* targetBoss;
};

class XTorch {
public:
    XTorch(XGameObject* game, const D3DVECTOR& position, int large);
    virtual ~XTorch();

    int CollisionCheck_Fire(const XHeroFire& fire);
    void SetFloorLevel(int floorLevel);
    void Render();
    void ProcessFrame();

protected:
    int _CollisionCheck_Hero(XHeroBase& hero);
    void _TurnOnFire();

private:
    XGameObject* game;
    unsigned int localCounter;
    int large;
    D3DVECTOR pos;
    int floorLevel;
    D3DVECTOR fireSpawnPos;
    D3DVECTOR fireCheckPos;
    float fireCheckRadius;
    float heroCheckRadius;
    int fireOn;
    JObject3DX* model;
    XShadowSimple* shadow;
    XCollideSphere* sphere;
};

class XTorchList {
public:
    explicit XTorchList(XGameObject* game);
    virtual ~XTorchList();

    int GetNumTorch() const;
    int GetLitTorch() const;
    XTorch* CreateTorch(const D3DVECTOR& position, int large);
    void Empty();
    int CollisionCheck_Fire(const XHeroFire& fire);
    void ProcessFrame();
    void Render();

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XTorch* array[30];
    int numTorch;
    int litTorch;
};


class XEnemyBase {
public:
    enum LIVESTATE : int { NON = 0, NORMAL = 1, DEAD = 2 };
    enum SIZETYPE : int { SMALL = 0, KING = 1, QUEEN = 2 };

    XEnemyBase(XGameObject* game, int OID, const D3DVECTOR& pos,
               SIZETYPE sizeType);
    virtual ~XEnemyBase();

    const int& GetOID() const;
    const LIVESTATE& GetLiveState() const;
    const XCollideBox& GetCollideBox() const;
    const D3DVECTOR& GetPos() const;
    int Damagable() const;
    int Chasable() const;
    int Collidable() const;
    SIZETYPE GetSizeType() const;
    int GetFloorLevel() const;
    void SetFloorLevel(int floorLevel);
    int CollisionCheck_Fire(const XHeroFire& fire);
    virtual void Render();
    virtual void ProcessFrame();

protected:
    virtual void _Damage(const D3DVECTOR& damagePos);
    int _CollisionCheck_Hero(XHeroBase& hero);
    void _UpdateWorldMatrix();
    int _UpdatePosX(float& desiredX);
    int _UpdatePosZ(float& desiredZ);
    int _UpdatePosY(float& desiredY);
    void _SetPos(const D3DVECTOR& pos);
    void _SetPosX(const float& x);
    void _SetPosZ(const float& z);
    void _SetPosY(const float& y);
    D3DVECTOR _GenerateRandomPos() const;
    D3DVECTOR _GenerateBehindPos() const;

    XGameObject* game;
    int OID;
    SIZETYPE sizeType;
    LIVESTATE liveState;
    unsigned int localCounter;
    D3DVECTOR startPos;
    D3DVECTOR pos;
    float dir;
    float roll;
    float pitch;
    float yaw;
    int health;
    int floorLevel;
    int frame;
    int damageCounter;
    int damagable;
    int chasable;
    int collidable;
    int noCollisionWhenHeroDamaged;
    float verticalSpeed;
    JObject3DX* model;
    XShadowSimple* shadow;
    XCollideBox* collideBox;
};

class XEnemyList {
public:
    explicit XEnemyList(XGameObject* game);
    virtual ~XEnemyList();

    XEnemyBase* CreateEnemy(const D3DVECTOR& pos, unsigned char type);
    XEnemyBase* GetClosestEnemy(const D3DVECTOR& pos,
                                float visibleRange) const;
    void Empty();
    int CollisionCheckX(float& desiredX, const XCollideBox& otherBox,
                       int ignoreY) const;
    int CollisionCheckZ(float& desiredZ, const XCollideBox& otherBox,
                       int ignoreY) const;
    int CollisionCheckX(float& desiredX, const XEnemyBase& enemy) const;
    int CollisionCheckZ(float& desiredZ, const XEnemyBase& enemy) const;
    int CollisionCheck_Fire(const XHeroFire& fire);
    void ProcessFrame();
    void Render();
    int GetNormalCount() const {int count=0;for(const auto* enemy:enemyArray)if(enemy&&enemy->GetLiveState()==XEnemyBase::NORMAL)++count;return count;}

protected:
    int GetNullIndex() const;

private:
    XGameObject* game;
    XEnemyBase* enemyArray[110];
    int lastOID;
};

class XEnemy_Slime : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, WAIT = 2, JUMP = 3,
                           LONGWAIT = 4 };

    XEnemy_Slime(XGameObject* game, int OID, const D3DVECTOR& pos,
                 SIZETYPE sizeType);
    ~XEnemy_Slime() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Walk();
    void _ProcessFrame_Wait();
    void _ProcessFrame_Jump();
    void _ProcessFrame_LongWait();

private:
    MOVESTATE moveState;
    int countdown_LongWait;
    int countdown_Jump;
    D3DVECTOR prevPosForWalk;
};

class XEnemy_Bee : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1 };

    XEnemy_Bee(XGameObject* game, int OID, const D3DVECTOR& pos,
               SIZETYPE sizeType);
    ~XEnemy_Bee() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Walk();

private:
    MOVESTATE moveState;
    float startPosY;
    unsigned int beeCounter;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForWalk;
};

class XEnemy_Squid : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, JUMP = 2, WAIT = 3 };

    XEnemy_Squid(XGameObject* game, int OID, const D3DVECTOR& pos,
                 SIZETYPE sizeType);
    ~XEnemy_Squid() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Walk();
    void _ProcessFrame_Jump();
    void _ProcessFrame_Wait();

private:
    MOVESTATE moveState;
    D3DVECTOR prevPosForWalk;
    int turnAround;
    unsigned int waitFrames;
};

class XEnemy_Wallaby : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, HOP = 1, WAIT = 2 };

    XEnemy_Wallaby(XGameObject* game, int OID, const D3DVECTOR& pos,
                   SIZETYPE sizeType);
    ~XEnemy_Wallaby() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Hop();
    void _ProcessFrame_Wait();

private:
    MOVESTATE moveState;
    unsigned int waitFrames;
    int countdownHop;
    int chaseHero;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForHop;
};

class XEnemy_Mushroom : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, HOP = 1, WAIT = 2 };

    XEnemy_Mushroom(XGameObject* game, int OID, const D3DVECTOR& pos,
                    SIZETYPE sizeType);
    ~XEnemy_Mushroom() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Hop();
    void _ProcessFrame_Wait();

private:
    MOVESTATE moveState;
    unsigned int waitFrames;
    int countdownHop;
    int chaseHero;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForHop;
};

class XEnemy_Turtle : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, WAIT = 2, SHIELD = 3 };
    XEnemy_Turtle(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Turtle() override;
    void ProcessFrame() override;
protected:
    void _Damage(const D3DVECTOR& damagePos) override;
    void _ProcessFrame_Walk();
    void _ProcessFrame_Wait();
    void _ProcessFrame_Shield();
private:
    MOVESTATE moveState;
    unsigned int walkCounter;
    int turnAround;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForWalk;
};

class XEnemy_Kiwi : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, WALK = 2, RUN = 3 };
    XEnemy_Kiwi(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Kiwi() override;
    void ProcessFrame() override;
protected:
    void _Damage(const D3DVECTOR& damagePos) override;
    void _ProcessFrame_Wait();
    void _ProcessFrame_Walk();
    void _ProcessFrame_Run();
    int _IsHeroClose();
private:
    MOVESTATE moveState;
    unsigned int waitFrames;
    int turnAround;
    unsigned int chaseHeroCount;
    D3DVECTOR targetPos;
    D3DVECTOR prevPos;
};

class XEnemy_Ghost : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WALK = 1, WARNING = 2, ATTACK = 3, FLINCH = 4 };
    XEnemy_Ghost(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Ghost() override;
    void Render() override;
    void ProcessFrame() override;
protected:
    void _Damage(const D3DVECTOR& damagePos) override;
    void _UpdatePosX_Ghost(float& desiredX);
    void _UpdatePosZ_Ghost(float& desiredZ);
    void _ProcessFrame_Walk();
    void _ProcessFrame_Warning();
    void _ProcessFrame_Attack();
    void _ProcessFrame_Flinch();
private:
    XShadow* ghostShadow;
    MOVESTATE moveState;
    D3DVECTOR ghostPos;
    D3DVECTOR damagePos;
    unsigned int offsetCounter;
    unsigned int startAttackTimer;
    int turnAround;
    float offsetY;
    D3DVECTOR targetPos;
    D3DVECTOR prevPosForWalk;
    float flinchSpeed;
};

class XEnemy_Fish : public XEnemyBase {
    friend struct FishReferenceAccess;
public:
    enum MOVESTATE : int { NON = 0, SWIM1 = 1, SWIM2 = 2, JUMP1 = 3, JUMP2 = 4 };
    XEnemy_Fish(XGameObject* game, int OID, const D3DVECTOR& pos, int typeA);
    ~XEnemy_Fish() override;
    void ProcessFrame() override;
protected:
    D3DVECTOR GetPosAtAngle(float angle) const;
    void _ProcessFrame_Swim1();
    void _ProcessFrame_Swim2();
    void _ProcessFrame_Jump();
private:
    MOVESTATE moveState;
    int typeA;
    float posAngle;
    float jumpTravel;
    unsigned int walkCounter;
    int jumpReadyTimer;
    D3DVECTOR jumpStart;
    D3DVECTOR jumpEnd;
    int clockwise;
};

class XEnemy_Hammer : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, MOVEUP = 2, MOVEDOWN = 3, ALERT = 4,
                           ATTACK_START = 5, ATTACK_WAIT = 6, ATTACK_END = 7,
                           BEHIND_START = 8, BEHIND_WAIT = 9, BEHIND_END = 10 };
    XEnemy_Hammer(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_Hammer() override;
    void Render() override;
    void ProcessFrame() override;
protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();
    void _ProcessFrame_Alert();
    void _ProcessFrame_AttackStart();
    void _ProcessFrame_AttackWait();
    void _ProcessFrame_AttackEnd();
    void _ProcessFrame_BehindStart();
    void _ProcessFrame_BehindWait();
    void _ProcessFrame_BehindEnd();
private:
    MOVESTATE moveState;
    JObject3DX* hammerBase;
};

class XEnemy_NeedleFan : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, ROTATE = 1 };
    XEnemy_NeedleFan(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_NeedleFan() override;
    void Render() override;
    void ProcessFrame() override;
protected:
    void _ProcessFrame_Rotate();
private:
    MOVESTATE moveState;
    JObject3DX* fanBase;
};


class XEnemy_Needle : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, WAIT2 = 2,
                           MOVEUP = 3, MOVEDOWN = 4 };

    XEnemy_Needle(XGameObject* game, int OID, const D3DVECTOR& pos,
                  int movable);
    ~XEnemy_Needle() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_Wait2();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();

private:
    MOVESTATE moveState;
    int movable;
};

class XEnemy_JumpNeedle : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, WAIT = 1, WAIT2 = 2,
                           MOVEUP = 3, MOVEDOWN = 4 };

    XEnemy_JumpNeedle(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_JumpNeedle() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Wait();
    void _ProcessFrame_Wait2();
    void _ProcessFrame_MoveUp();
    void _ProcessFrame_MoveDown();

private:
    MOVESTATE moveState;
    int movable;
    D3DVECTOR checkPos;
};

class XEnemy_Fan : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, ROTATE = 1 };

    XEnemy_Fan(XGameObject* game, int OID, const D3DVECTOR& pos, int dir);
    ~XEnemy_Fan() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Rotate();
    void _PushHero(XHeroBase* hero);

private:
    MOVESTATE moveState;
    JObject3DX* fanBase;
    int dir;
};

class XEnemy_FloorFan : public XEnemyBase {
public:
    enum MOVESTATE : int { NON = 0, ROTATE = 1 };

    XEnemy_FloorFan(XGameObject* game, int OID, const D3DVECTOR& pos);
    ~XEnemy_FloorFan() override;
    void Render() override;
    void ProcessFrame() override;

protected:
    void _ProcessFrame_Rotate();
    void _PushHero(XHeroBase* hero);

private:
    MOVESTATE moveState;
    JObject3DX* fanBase;
};

class XEnemy_Stalactite : public XEnemyBase {
public:
 enum MOVESTATE : int { NON = 0, WAIT = 1, DROP = 2, STAY = 3 };
 XEnemy_Stalactite(XGameObject*,int,const D3DVECTOR&);~XEnemy_Stalactite() override;void ProcessFrame() override;
protected:void _ProcessFrame_Wait();void _ProcessFrame_Drop();void _ProcessFrame_Stay();
private:MOVESTATE moveState;float verticalSpeed;
};
class XEnemy_FenceDoor : public XEnemyBase {
public:
 enum TYPE : int { X_AXIS = 0, Z_AXIS = 1 };
 XEnemy_FenceDoor(XGameObject*,int,const D3DVECTOR&,TYPE);~XEnemy_FenceDoor() override;void ProcessFrame() override;
private:TYPE type;XStaticObjBase* collideBoxForHero;
};
class XEnemy_Barrel : public XEnemyBase {
public:XEnemy_Barrel(XGameObject*,int,const D3DVECTOR&);~XEnemy_Barrel() override;void ProcessFrame() override;
private:XStaticObjBase* collideBoxForHero;
};
class XEnemy_NeedleBall : public XEnemyBase {
public:
 enum TYPE : int { X_AXIS = 0, Z_AXIS = 1 };
 XEnemy_NeedleBall(XGameObject*,int,const D3DVECTOR&,TYPE);~XEnemy_NeedleBall() override;void ProcessFrame() override;
private:TYPE type;float moveSpeed,rotSpeed;
};


int RegInfo_GetDisableJoystick();float NormaliseAngle(float);float FindYaw(float,float);float FindDirectionXZ(const D3DVECTOR&,const D3DVECTOR&);
float MakeValueCloseTo(float,float,float,float,float);float MakeValueCloseTo_Constant(float,float,float);float MakeAngleCloseTo(float,float,float,float,float);float MakeAngleCloseTo_Constant(float,float,float);
float AngleDifference(float,float);D3DVECTOR D3DVectorInterpolate(const D3DVECTOR&,const D3DVECTOR&,const float&);float FindPitch(const D3DVECTOR&,const D3DVECTOR&);
float ApproxDistance(const D3DVECTOR&,const D3DVECTOR&);float ApproxDistanceXZ(const D3DVECTOR&,const D3DVECTOR&);float ExactDistanceXZ(const D3DVECTOR&,const D3DVECTOR&);float ExactDistanceXY(const D3DVECTOR&,const D3DVECTOR&);float ExactDistanceZY(const D3DVECTOR&,const D3DVECTOR&);float GetMinF(float,float);
long Random(long);long RandomI(long,long,int);float UnitRand();float RandomF(float,float);D3DVECTOR RandomPosXZ(const D3DVECTOR&,float);

// Owns the isolated compatibility objects and exposes the real recovered hero.
class Runtime {
 enum class ShopPhase : unsigned char { CLOSED, FADE_IN, ACTIVE, FADE_OUT };
 struct ShopItem {int type=0,price=0;WORD texture=0;bool enabled=false;};
 struct ShopStand {D3DVECTOR checkPos{};std::array<bool,2> heroTriggered{};};
public:
 using BitmapSizes=std::unordered_map<WORD,std::array<std::uint32_t,2>>;
 Runtime(LevelData level,bool singlePlayer,const std::array<XHeroStatus,2>& status,CollisionLoader loader={},BitmapSizes bitmapSizes={});
 void SetKey(int code,bool down){app_.input.SetKey(code,down);}void SetGamepadState(int player,const ::magebros::vulkan::GamepadState& state){app_.input.SetGamepadState(player,state);}void SetKeyMapping(const ::magebros::vulkan::KeyMapping& mapping){app_.input.SetKeyMapping(mapping);}int GetActionState(int player,::magebros::vulkan::GameAction action,bool includeAnalog=true) const{return app_.input.GetActionState(player,action,includeAnalog);}int GetActionPressed(int player,::magebros::vulkan::GameAction action) const{return app_.input.GetActionPressed(player,action);}bool UsesStandardDirectionGamepad(int player) const{return app_.input.UsesStandardDirectionGamepad(player);}void ClearInput(){app_.input.Clear();shopInputHandled_=false;}void BeginFrame(){app_.input.BeginFrame();shopInputHandled_=false;}
 ~Runtime();void Tick();const std::vector<DrawPart>& Draws();
 void SetViewport(std::uint32_t width,std::uint32_t height){camera_.SetViewport(width,height);}
 void SetEditorCameraZ(float z){cameraZ_=z;camera_.SetZ(z);}
 void SetBitmapSizes(BitmapSizes sizes){bitmapSizes_=std::move(sizes);}
 void BuildHudDraws(std::vector<DrawPart>&,int fps=-1) const;
 std::vector<DrawPart> HudDraws(int fps=-1) const {
  std::vector<DrawPart> draws;BuildHudDraws(draws,fps);return draws;
 }
 std::vector<WORD> TakeSounds();std::vector<SoundEvent> TakeSoundEvents();
 bool TakeMusicStopRequest(){return app_.midiList.TakeStopRequest();}
 float CameraZ() const{return cameraZ_;}float CameraY() const{return camera_.GetLookAtPos().y;}std::uint64_t WaterTicks() const{return waterTicks_;}
 const XHeroBase& HeroA() const{return *heroA_;}const XHeroBase& HeroB() const{return *heroB_;}
 int ActiveFires() const{return projectiles_.GetActiveCount();}int LitTorches() const{return torches_.GetLitTorch();}int NumTorches() const{return torches_.GetNumTorch();}int AliveEnemies() const{return enemies_.GetNormalCount();}
 bool GoalOpen() const{return map_.ReadyForWarp()!=0;}bool Completed() const;const XHeroStatus& Status(int player) const{return app_.status.at(static_cast<std::size_t>(player));}
 bool Failed() const;void TriggerEscapeDeath();void Restart();bool ShopActive() const{return shopPhase_!=ShopPhase::CLOSED;}
private:
#ifdef MAGEBROS_ANALYSIS_TEST
 friend struct ObjectProbe;
#endif
 XApplication app_;XMap map_;XCollisionList solids_,candles_;XPlatformList platforms_;XCamera camera_;XParticleList particles_;XBulletList bullets_;XCoinList coins_;
 XGameObject game_;XHeroFireList projectiles_;XTorchList torches_;XEnemyList enemies_;
 std::unique_ptr<XHeroA> heroA_;std::unique_ptr<XHeroB> heroB_;float cameraZ_=160;std::uint64_t waterTicks_=0;BitmapSizes bitmapSizes_;std::vector<D3DVECTOR> candleFirePositions_;unsigned int candleFireTimer_=0;
 std::vector<std::unique_ptr<XShadowSimple>> sceneryShadows_;
 ShopPhase shopPhase_=ShopPhase::CLOSED;unsigned shopTicks_=0;int shopSelection_=0;bool shopInputHandled_=false;XHeroBase* shopHero_=nullptr;
 std::array<ShopItem,4> shopItems_{};std::vector<ShopStand> shopStands_;
 struct StaticHazard{char type=0;D3DVECTOR pos{};unsigned counter=0;int direction=0,phase=0;float yaw=0,pitch=0;std::uint32_t drawId=0;};std::vector<StaticHazard> hazards_;
 void CreateSolids();void CreateActors();void ProcessHazards();void DrawHazards();void CheckShopTriggers();void StartShop(XHeroBase*);void TickShop();void RefreshShopItems();void DrawShop(std::vector<DrawPart>&) const;
};
} // namespace magebros::vulkan::legacy
