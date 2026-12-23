#include "legacy_compat.hpp"
#include "../player_wand_resources.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace magebros::vulkan::legacy {
namespace {
constexpr float pi=3.14159265358979323846f,twoPi=6.28318530717958647692f;
int Cell(float v,float size,bool lower){if(v<0)return -1;return lower?static_cast<int>(v/size):static_cast<int>(std::ceil(v/size))-1;}
LevelData PrepareLevel(LevelData level){LevelGeometry discard;std::string error;if(!BuildLevelGeometry(level,discard,error))throw std::runtime_error(error);return level;}
bool IsFence(char c){return c=='/'||c=='v'||c=='w';}
int FenceType(const LevelData& map,int x,int z){
 const auto cell=[&](int a,int b){return a<0||a>=5||b<0||b>=map.Rows()?'\0':map.cells[static_cast<std::size_t>(b)*5+a].object;};
 const bool l=IsFence(cell(x-1,z)),r=IsFence(cell(x+1,z)),b=IsFence(cell(x,z+1)),f=IsFence(cell(x,z-1));
 if(l&&!r&&!b&&f)return 2;if(l&&!r&&b&&!f)return 3;if(!l&&r&&!b&&f)return 4;if(!l&&r&&b&&!f)return 5;
 if(l&&r&&!b&&f)return 6;if(l&&!r&&b&&f)return 7;if(!l&&r&&b&&f)return 8;if(l&&r&&b&&!f)return 9;
 if((l||r)&&!b&&!f)return 0;if(!l&&!r&&(b||f))return 1;return -1;
}
} // namespace

void JDInput::SetKey(int code,bool down){
 if(code<0||code>=256)return;
 const auto k=static_cast<std::size_t>(code);
 const bool pressed=down&&!held_[k];
 if(pressed)pending_[k]=true;
 held_[k]=down;
 if(pressed)for(std::size_t player=0;player<mapping_.players.size();++player)
  for(std::size_t action=0;action<mapping_.players[player].actions.size();++action)
   if(mapping_.players[player].actions[action].keyboardScan==static_cast<std::uint8_t>(code))
    actionPending_[player][action]=true;
 RefreshMappedActions();
}
void JDInput::SetKeyMapping(const ::magebros::vulkan::KeyMapping& mapping){
 mapping_=::magebros::vulkan::NormalizeKeyMapping(mapping);actionHeld_={};actionPending_={};actionPressed_={};actionInitialized_.fill(false);
 RefreshMappedActions();
}
bool JDInput::UsesStandardDirectionGamepad(int player) const{
 if(player<0||player>=static_cast<int>(mapping_.players.size()))return false;
 const auto& actions=mapping_.players[static_cast<std::size_t>(player)].actions;
 for(const auto action:{::magebros::vulkan::GameAction::Up,::magebros::vulkan::GameAction::Down,
                        ::magebros::vulkan::GameAction::Left,::magebros::vulkan::GameAction::Right})
  if(actions[static_cast<std::size_t>(action)].gamepadType==::magebros::vulkan::GamepadBindingType::Standard)
   return true;
 return false;
}
void JDInput::SetGamepadState(int player,const ::magebros::vulkan::GamepadState& state){
 if(player<0||player>=static_cast<int>(gamepads_.size()))return;
 const auto i=static_cast<std::size_t>(player);
 gamepads_[i]=state.connected?state: ::magebros::vulkan::GamepadState{};
 const auto buttons=gamepads_[i].buttons;
 const bool current[4]={bool(buttons&::magebros::vulkan::kGamepadFire),bool(buttons&::magebros::vulkan::kGamepadJump),bool(buttons&::magebros::vulkan::kGamepadCancel),bool(buttons&::magebros::vulkan::kGamepadConfirm)};
 const auto directions=gamepads_[i].directions;const float x=gamepads_[i].x,y=gamepads_[i].y;
 const bool direction[4]={bool((directions&::magebros::vulkan::kGamepadLeft)||x< -0.55f),bool((directions&::magebros::vulkan::kGamepadRight)||x>0.55f),bool((directions&::magebros::vulkan::kGamepadUp)||y>0.55f),bool((directions&::magebros::vulkan::kGamepadDown)||y< -0.55f)};
 for(std::size_t b=0;b<4;++b){
  if(joyInitialized_[i]){
   joyPending_[i][b]=joyPending_[i][b]||(current[b]&&!joyHeld_[i][b]);
   joyDirectionPending_[i][b]=joyDirectionPending_[i][b]||(direction[b]&&!joyDirectionHeld_[i][b]);
  }
  joyHeld_[i][b]=current[b];
  joyDirectionHeld_[i][b]=direction[b];
 }
 joyInitialized_[i]=true;
 RefreshMappedActions();
}
void JDInput::RefreshMappedActions(){
 for(std::size_t player=0;player<mapping_.players.size();++player){
  for(std::size_t action=0;action<mapping_.players[player].actions.size();++action){
   const auto gameAction=static_cast<::magebros::vulkan::GameAction>(action);
   const auto& binding=mapping_.players[player].actions[action];
   const bool keyboard=binding.keyboardScan<held_.size()&&held_[binding.keyboardScan];
   const bool down=keyboard||::magebros::vulkan::GamepadActionDown(
       gamepads_[player],binding,gameAction,true);
   if(actionInitialized_[player]&&down&&!actionHeld_[player][action])
    actionPending_[player][action]=true;
   actionHeld_[player][action]=down;
  }
  actionInitialized_[player]=true;
 }
}
void JDInput::BeginFrame(){pressed_=pending_;pending_.fill(false);joyPressed_=joyPending_;joyDirectionPressed_=joyDirectionPending_;actionPressed_=actionPending_;actionPending_={};for(auto& player:joyPending_)player.fill(false);for(auto& player:joyDirectionPending_)player.fill(false);}
void JDInput::Clear(){held_.fill(false);pending_.fill(false);pressed_.fill(false);gamepads_={};actionHeld_={};actionPending_={};actionPressed_={};actionInitialized_.fill(false);for(auto& player:joyHeld_)player.fill(false);for(auto& player:joyPending_)player.fill(false);for(auto& player:joyPressed_)player.fill(false);for(auto& player:joyDirectionHeld_)player.fill(false);for(auto& player:joyDirectionPending_)player.fill(false);for(auto& player:joyDirectionPressed_)player.fill(false);joyInitialized_.fill(false);}
int JDInput::GetKeyboardState(int k) const{return k>=0&&k<256&&held_[static_cast<std::size_t>(k)];}
int JDInput::GetKeyboardPressed(int k) const{return k>=0&&k<256&&pressed_[static_cast<std::size_t>(k)];}
int JDInput::GetActionState(int player,::magebros::vulkan::GameAction action,bool includeAnalog) const{
 if(player<0||player>=static_cast<int>(mapping_.players.size())||action==::magebros::vulkan::GameAction::Count)return 0;
 const auto p=static_cast<std::size_t>(player),a=static_cast<std::size_t>(action);
 const auto& binding=mapping_.players[p].actions[a];
 const bool keyboard=binding.keyboardScan<held_.size()&&held_[binding.keyboardScan];
 return keyboard||::magebros::vulkan::GamepadActionDown(gamepads_[p],binding,action,includeAnalog);
}
int JDInput::GetActionPressed(int player,::magebros::vulkan::GameAction action) const{
 if(player<0||player>=static_cast<int>(mapping_.players.size())||action==::magebros::vulkan::GameAction::Count)return 0;
 return actionPressed_[static_cast<std::size_t>(player)][static_cast<std::size_t>(action)];
}
int JDInput::GetJoyButtonPressed(int player,int button) const{return player>=0&&player<2&&button>=0&&button<4&&joyPressed_[static_cast<std::size_t>(player)][static_cast<std::size_t>(button)];}
int JDInput::GetJoyButtonState(int player,int button) const{return player>=0&&player<2&&button>=0&&button<4&&joyHeld_[static_cast<std::size_t>(player)][static_cast<std::size_t>(button)];}
int JDInput::GetJoyDirectionPressed(int player,int direction) const{return player>=0&&player<2&&direction>=0&&direction<4&&joyDirectionPressed_[static_cast<std::size_t>(player)][static_cast<std::size_t>(direction)];}
float JDInput::GetJoyDirValueX(int player) const{
 if(player<0||player>=2)return 0.0f;const auto& p=gamepads_[static_cast<std::size_t>(player)];
 const auto d=p.directions;return (d&::magebros::vulkan::kGamepadUp)?1.0f:(d&::magebros::vulkan::kGamepadDown)?-1.0f:p.y;
}
float JDInput::GetJoyDirValueY(int player) const{
 if(player<0||player>=2)return 0.0f;const auto& p=gamepads_[static_cast<std::size_t>(player)];
 const auto d=p.directions;return (d&::magebros::vulkan::kGamepadRight)?1.0f:(d&::magebros::vulkan::kGamepadLeft)?-1.0f:p.x;
}
void JObject3DX::Render(){if(!list_||frame_<0||static_cast<std::size_t>(frame_)>=frames_.size())return;part_.resource=frames_[frame_];list_->draws.push_back(part_);}
int RegInfo_GetDisableJoystick(){return 0;}
float NormaliseAngle(float angle){if(!std::isfinite(angle))return angle;angle=std::fmod(angle,twoPi);return angle<0?angle+twoPi:angle;}
float FindYaw(float x,float z){return NormaliseAngle(static_cast<float>(std::atan2(static_cast<double>(x),static_cast<double>(z))));}
float FindDirectionXZ(const D3DVECTOR& a,const D3DVECTOR& b){return FindYaw(b.x-a.x,b.z-a.z);}
float MakeValueCloseTo(float a,float b,float weight,float min,float max){const float difference=std::fabs(a-b);if(min>difference)return b;float step=difference*weight;if(min>step)step=min;else if(step>max)step=max;return b>a?a+step:a-step;}
float MakeValueCloseTo_Constant(float a,float b,float unit){const float difference=std::fabs(a-b);return unit>=difference?b:(b>a?a+unit:a-unit);}
float MakeAngleCloseTo(float a,float b,float weight,float min,float max){a=NormaliseAngle(a);b=NormaliseAngle(b);if(std::fabs(a-b)>pi){if(b>a)a+=twoPi;else a-=twoPi;}return NormaliseAngle(MakeValueCloseTo(a,b,weight,min,max));}
float MakeAngleCloseTo_Constant(float a,float b,float unit){a=NormaliseAngle(a);b=NormaliseAngle(b);if(std::fabs(a-b)>pi){if(b>a)a+=twoPi;else a-=twoPi;}const float d=std::fabs(a-b);return NormaliseAngle(unit>=d?b:(b>a?a+unit:a-unit));}
float AngleDifference(float a,float b){a=NormaliseAngle(a);b=NormaliseAngle(b);float d=std::fabs(a-b);if(d>pi)d=twoPi-d;return d;}
 D3DVECTOR D3DVectorInterpolate(const D3DVECTOR& a,const D3DVECTOR& b,const float& f){return {a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,a.z+(b.z-a.z)*f};}
float FindPitch(const D3DVECTOR& a,const D3DVECTOR& b){const float horizontal=ExactDistanceXZ(a,b);const float vertical=b.y-a.y;return horizontal==0.0f?(vertical>=0.0f?pi*0.5f:-pi*0.5f):std::atan(vertical/horizontal);}
float ApproxDistance(const D3DVECTOR& a,const D3DVECTOR& b){float x=std::fabs(b.x-a.x),y=std::fabs(b.y-a.y),z=std::fabs(b.z-a.z);float e=x+y+z;if(e>0){const float sq=x*x+y*y+z*z;e=(sq/e+e)*0.5f;e=(sq/e+e)*0.5f;}return e;}
float ApproxDistanceXZ(const D3DVECTOR& a,const D3DVECTOR& b){float x=std::fabs(b.x-a.x),z=std::fabs(b.z-a.z),e=x+z;if(e>0){const float sq=x*x+z*z;e=(sq/e+e)*0.5f;e=(sq/e+e)*0.5f;}return e;}
float ExactDistanceXZ(const D3DVECTOR& a,const D3DVECTOR& b){return std::hypot(b.x-a.x,b.z-a.z);}
float ExactDistanceXY(const D3DVECTOR& a,const D3DVECTOR& b){return std::hypot(b.x-a.x,b.y-a.y);}
float ExactDistanceZY(const D3DVECTOR& a,const D3DVECTOR& b){return std::hypot(b.z-a.z,b.y-a.y);}
float GetMinF(float a,float b){return (std::min)(a,b);}
long Random(long max){return max>0?std::rand()%max:0;}long RandomI(long a,long b,int inclusive){return a+Random(b-a+(inclusive?1:0));}
float UnitRand(){return static_cast<float>(std::rand()%1000)/1000.0f;}float RandomF(float a,float b){return a+UnitRand()*(b-a);}
D3DVECTOR RandomPosXZ(const D3DVECTOR& p,float radius){const float angle=UnitRand()*twoPi,dist=UnitRand()*radius;return {p.x+std::sin(angle)*dist,p.y,p.z+std::cos(angle)*dist};}
void D3DUtil_SetIdentityMatrix(D3DMATRIX& m){for(int i=0;i<16;++i)m.values[i]=0.0f;for(int i=0;i<4;++i)m.values[i*5]=1.0f;}
void D3DMath_MatrixMultiply(D3DMATRIX& out,D3DMATRIX& a,D3DMATRIX& b){D3DMATRIX result{};for(int r=0;r<4;++r)for(int c=0;c<4;++c)for(int k=0;k<4;++k)result.values[r*4+c]+=a.values[r*4+k]*b.values[k*4+c];out=result;}
int D3DMath_VectorMatrixMultiply(D3DVECTOR& out,D3DVECTOR& v,D3DMATRIX& m){
 const float x=v.x*m.values[0]+v.y*m.values[4]+v.z*m.values[8]+m.values[12];
 const float y=v.x*m.values[1]+v.y*m.values[5]+v.z*m.values[9]+m.values[13];
 const float z=v.x*m.values[2]+v.y*m.values[6]+v.z*m.values[10]+m.values[14];out={x,y,z};return 0;
}

XMap::XMap(LevelData level):level_(std::move(level)){
 for(int z=0;z<level_.Rows();++z)for(int x=0;x<5;++x){const char object=level_.cells[static_cast<std::size_t>(z)*5+x].object;
  if(object=='#'){goal_={x*40.0f+20,level_.Height(x,z)*25.0f+0.1f,z*40.0f+20};hasGoal_=true;}
  if(object>='6'&&object<='9')hasBoss_=true;
 }
}
void XMap::TickGoal(int lit,int total,bool bossDefeated){++goalTimer_;if(!ready_&&hasGoal_&&goalTimer_>300&&(hasBoss_?bossDefeated:lit>=total))ready_=true;}
int XMap::ConvertPosXToMapX(float p,int lower) const{return Cell(p,40.0f,lower!=0);}
int XMap::ConvertPosZToMapZ(float p,int lower) const{return Cell(p,40.0f,lower!=0);}
int XMap::ConvertPosYToMapY(float p) const{return Cell(p,25.0f,true);}
int XMap::GetFloorLevel(int x,int z) const{return level_.Height(x,z);}
int XMap::IsBlocked(int x,int z,int y) const{if(x<0||x>=5||z<0||z>=level_.Rows())return 1;return y<GetFloorLevel(x,z);}
int XMap::IsFloorLevelDifferent(int x,int z,int h) const{if(x<0||x>=5||z<0||z>=level_.Rows())return 1;return GetFloorLevel(x,z)!=h;}
int XMap::IsInvisibleBlock(int x,int z) const{if(x<0||x>=5||z<0||z>=level_.Rows())return 1;return level_.cells[static_cast<std::size_t>(z)*5+x].object=='!';}
int XMap::CollisionCheckY(float& desiredY,float x,float z) const{
 const int mapX=ConvertPosXToMapX(x,1),mapZ=ConvertPosZToMapZ(z,1);
 const int mapY=ConvertPosYToMapY(desiredY);
 if(!IsBlocked(mapX,mapZ,mapY))return 0;
 desiredY=static_cast<float>(mapY+1)*25.0f;return 1;
}
namespace {
constexpr float kShadowOffset=0.35f;
constexpr float kShadowFadeHeight=200.0f;

bool ResolveShadowFloor(XGameObject* game,const D3DVECTOR& position,
                        bool hasExplicitFloor,int explicitFloor,int& floorLevel){
 if(!game||!game->map||!std::isfinite(position.x)||!std::isfinite(position.z))return false;
 const int x=game->map->ConvertPosXToMapX(position.x,1);
 const int z=game->map->ConvertPosZToMapZ(position.z,1);
 if(x<0||x>=5||z<0||z>=game->map->Data().Rows())return false;
 floorLevel=hasExplicitFloor?explicitFloor:game->map->GetFloorLevel(x,z);
 return floorLevel>=0;
}

void AppendGroundShadow(XApplication* app,const D3DVECTOR& position,float baseSize,
                        float altitude,std::uint32_t drawId){
 if(!app||!(baseSize>0.0f)||!std::isfinite(altitude))return;
 altitude=(std::max)(0.0f,altitude);
 DrawPart shadow{};
 shadow.resource=ParticleDrawResource(0x0a3);
 shadow.drawId=drawId;
 shadow.position={position.x,position.y+kShadowOffset,position.z};
 const float sizeFactor=std::clamp(1.0f-altitude/kShadowFadeHeight,0.45f,1.0f);
 shadow.scale=baseSize*sizeFactor;
 shadow.alpha=std::clamp(0.62f-altitude*0.0035f,0.16f,0.62f);
 app->models.draws.push_back(shadow);
}
}

XShadow::XShadow(XGameObject* game,float size):game_(game),size_(size),drawIds_(4){
 if(game_&&game_->app)for(auto& id:drawIds_)id=game_->app->GetModelList()->AllocateDrawId();
}
XShadow::~XShadow()=default;
void XShadow::SetPos(const D3DVECTOR& pos){pos_=pos;}
void XShadow::Render(){
 if(!game_||!game_->app||!game_->map||!(size_>0)||!std::isfinite(pos_.x)||!std::isfinite(pos_.z))return;
 auto* map=game_->map;const float half=size_*.5f;
 const int x0=map->ConvertPosXToMapX(pos_.x-half,1),x1=map->ConvertPosXToMapX(pos_.x+half,0);
 const int z0=map->ConvertPosZToMapZ(pos_.z-half,1),z1=map->ConvertPosZToMapZ(pos_.z+half,0);
 const int first=map->GetFloorLevel(x0,z0);bool uniform=true;
 for(int z=z0;z<=z1;++z)for(int x=x0;x<=x1;++x)uniform&=map->GetFloorLevel(x,z)==first;
 if(uniform){if(first<0||pos_.y-first*25.0f < -8)return;
  AppendGroundShadow(game_->app,{pos_.x,first*25.0f,pos_.z},size_,pos_.y-first*25.0f,drawIds_[0]);return;}
 const auto count=static_cast<std::size_t>((x1-x0+1)*(z1-z0+1));
 while(drawIds_.size()<count)drawIds_.push_back(game_->app->GetModelList()->AllocateDrawId());
 for(int z=z0;z<=z1;++z)for(int x=x0;x<=x1;++x){
  const int floor=map->GetFloorLevel(x,z);if(floor<0)continue;
  const float y=floor*25.0f,altitude=pos_.y-y;if(altitude < -8)continue;
  const auto before=game_->app->models.draws.size();
  AppendGroundShadow(game_->app,{pos_.x,y,pos_.z},size_,altitude,drawIds_[static_cast<std::size_t>((z-z0)*(x1-x0+1)+x-x0)]);
  if(game_->app->models.draws.size()==before)continue;
  auto& part=game_->app->models.draws.back();const float size=part.scale;
  part.clipXZ={{(std::max)(-.5f,(x*40.0f-pos_.x)/size),(std::min)(.5f,((x+1)*40.0f-pos_.x)/size),
                (std::max)(-.5f,(z*40.0f-pos_.z)/size),(std::min)(.5f,((z+1)*40.0f-pos_.z)/size)}};
  part.clipEnabled=true;
  if(part.clipXZ[0]>=part.clipXZ[1]||part.clipXZ[2]>=part.clipXZ[3])game_->app->models.draws.pop_back();
 }
}

XShadowSimple::XShadowSimple(XGameObject* game,float size)
 :game_(game),size_(size),scale_(1.0f),actorY_(0.0f),floorLevel_(0),hasFloorLevel_(false){
 if(game_&&game_->app)drawId_=game_->app->GetModelList()->AllocateDrawId();
}
XShadowSimple::~XShadowSimple()=default;
void XShadowSimple::SetPos(const D3DVECTOR& pos){pos_=pos;actorY_=pos.y;}
void XShadowSimple::SetPosXZ(const D3DVECTOR& pos){pos_.x=pos.x;pos_.z=pos.z;actorY_=pos.y;}
void XShadowSimple::SetFloorLevel(int floorLevel){floorLevel_=floorLevel;hasFloorLevel_=true;}
void XShadowSimple::SetScale(float scale){scale_=scale;}
void XShadowSimple::Render(){
 int floorLevel=0;
 if(!ResolveShadowFloor(game_,pos_,hasFloorLevel_,floorLevel_,floorLevel))return;
 const float floorY=static_cast<float>(floorLevel)*25.0f;
 const float altitude=actorY_-floorY;
 if(altitude < -8.0f)return;
 AppendGroundShadow(game_->app,{pos_.x,floorY,pos_.z},size_*scale_,altitude,drawId_);
}

int XCamera::IsVisible(const D3DVECTOR& p) const{return std::fabs(target_.z-p.z)<visibleRange_;}
int XCamera::IsUpdatable(const D3DVECTOR& p) const{return std::fabs(target_.z-p.z)<visibleRange_+80.0f;}
XStaticObjBase* XCollisionList::CreateCollideBox(const D3DVECTOR& p,float width,float height){auto object=std::make_unique<XStaticObjBase>(app_,p,width,height);auto* result=object.get();boxes_.push_back(std::move(object));return result;}
XStaticObjBase* XCollisionList::CreateCollideBox(const D3DVECTOR& p,const D3DVECTOR& size){auto object=std::make_unique<XStaticObjBase>(app_,p,size);auto* result=object.get();boxes_.push_back(std::move(object));return result;}
XStaticObj_GenieLamp* XCollisionList::CreateGenieLamp(const D3DVECTOR& p){genieLamp_=std::make_unique<XStaticObj_GenieLamp>(game_,p);return genieLamp_.get();}
void XCollisionList::Add(XApplication* app,D3DVECTOR p,float widthX,float height,float widthZ){auto object=std::make_unique<XStaticObjBase>(app,p,MakeD3DVector(widthX,height,widthZ));boxes_.push_back(std::move(object));}
void XCollisionList::Clear(){boxes_.clear();genieLamp_.reset();}
void XCollisionList::ProcessFrame(){if(genieLamp_)genieLamp_->ProcessFrame();}
void XCollisionList::Render(){if(genieLamp_)genieLamp_->Render();}
int XCollisionList::CollisionCheck(const D3DVECTOR& p) const{for(const auto& o:boxes_)if(o->Enabled()&&o->GetCollideBox().CollisionCheck(p))return 1;return genieLamp_&&genieLamp_->GetCollideBox().CollisionCheck(p);}
int XCollisionList::CollisionCheck_Fire(const D3DVECTOR& p) const{for(const auto& o:boxes_)if(o->Enabled()&&o->BlockFire()&&o->GetCollideBox().CollisionCheck(p))return 1;return genieLamp_&&genieLamp_->GetCollideBox().CollisionCheck(p);}
int XCollisionList::CollisionCheckX(float& x,const XCollideBox& box,int ignoreY) const{int hit=0;for(const auto& o:boxes_)if(o->Enabled())hit|=o->GetCollideBox().CollisionCheckX(x,box,ignoreY);if(genieLamp_)hit|=genieLamp_->GetCollideBox().CollisionCheckX(x,box,ignoreY);return hit;}
int XCollisionList::CollisionCheckZ(float& z,const XCollideBox& box,int ignoreY) const{int hit=0;for(const auto& o:boxes_)if(o->Enabled())hit|=o->GetCollideBox().CollisionCheckZ(z,box,ignoreY);if(genieLamp_)hit|=genieLamp_->GetCollideBox().CollisionCheckZ(z,box,ignoreY);return hit;}
int XCollisionList::CollisionCheckY(float& y,const XCollideBox& box) const{int hit=0;for(const auto& o:boxes_)if(o->Enabled())hit|=o->GetCollideBox().CollisionCheckY(y,box);if(genieLamp_)hit|=genieLamp_->GetCollideBox().CollisionCheckY(y,box);return hit;}

XHeroBase* XGameObject::GetCloserHero(const D3DVECTOR& p) const{
 const float inf=(std::numeric_limits<float>::max)();
 const float a=heroA->GetLiveState()==XHeroBase::NORMAL?ApproxDistance(p,heroA->GetPos()):inf;
 const float b=heroB->GetLiveState()==XHeroBase::NORMAL?ApproxDistance(p,heroB->GetPos()):inf;return a>b?heroB:heroA;
}
float XGameObject::FindDistanceToCloserHero(const D3DVECTOR& p) const{
 const float inf=(std::numeric_limits<float>::max)();
 const float a=heroA->GetLiveState()==XHeroBase::NORMAL?ApproxDistance(p,heroA->GetPos()):inf;
 const float b=heroB->GetLiveState()==XHeroBase::NORMAL?ApproxDistance(p,heroB->GetPos()):inf;return (std::min)(a,b);
}
float XGameObject::FindDistanceToCloserHeroXZ(const D3DVECTOR& p) const{
 const float inf=(std::numeric_limits<float>::max)();D3DVECTOR flat{p.x,0.0f,p.z};
 const float a=heroA->GetLiveState()==XHeroBase::NORMAL?ApproxDistance(flat,D3DVECTOR{heroA->GetPos().x,0.0f,heroA->GetPos().z}):inf;
 const float b=heroB->GetLiveState()==XHeroBase::NORMAL?ApproxDistance(flat,D3DVECTOR{heroB->GetPos().x,0.0f,heroB->GetPos().z}):inf;return (std::min)(a,b);
}
float XGameObject::FindDirToCloserHero(const D3DVECTOR& p) const{return FindDirectionXZ(p,GetCloserHero(p)->GetPos());}
void JObject3D_Particle::Render2(const D3DMATRIX&){
 if(!app_||!texture_)return;
 if(!drawId_)drawId_=app_->GetModelList()->AllocateDrawId();
 DrawPart part{};
 part.resource=ParticleDrawResource(texture_,frame_);
 part.drawId=drawId_;part.position=pos_;part.scale=width_*scale_;part.alpha=alpha_;
 app_->models.draws.push_back(part);
}
void XParticleList::Add(Item item){
 if(game_&&game_->app)item.drawId=game_->app->GetModelList()->AllocateDrawId();
 items_.push_back(item);
}
void XParticleList::CreateSmoke(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x198,10,1,0,0};item.riseSpeed=1.3f;item.alphaStep=0.015f;
 item.growthRate=0.12f;item.growthDecay=0.9f;Add(item);
}
void XParticleList::CreateWaterWave(const D3DVECTOR& p,int large,int playSound){
 if(items_.size()>=300)return;
 Item item{p,0x18f,large?36.0f:24.0f,1,0,0};
 item.sizeIncrement=large?3.5f:3.0f;Add(item);
 if(playSound&&game_&&game_->app&&game_->camera)game_->app->PlaySoundA(0x278,p.z,game_->camera->GetLookAtPos().z);
}
void XParticleList::CreateLampSteam(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x198,6,1,0,0};item.riseSpeed=1.3f;item.alphaStep=0.007f;
 item.growthRate=0.1f;item.growthDecay=0.962f;Add(item);
}
void XParticleList::CreateWarpRing(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item ring{p,0x1a5,15,1,0,0};ring.sizeIncrement=3;Add(ring);
}
void XParticleList::CreateHeroFireSmoke(const D3DVECTOR& p,int typeA,int large){
 if(items_.size()>=300)return;
 Item item{p,static_cast<WORD>(typeA?0x15d:0x185),large?17.0f:13.6f,1,0,0};
 item.alphaStep=0.05f;item.shrinkRate=0.97f;Add(item);
}
void XParticleList::CreateHeroFireFlash(const D3DVECTOR& p,int typeA,int large){
 if(items_.size()>=300)return;
 Item item{p,static_cast<WORD>(typeA?0x194:0x195),large?70.0f:63.0f,1,0,0};
 item.frameCount=9;item.randomFrames=true;item.currentFrame=static_cast<int>(Random(9));
 item.alphaStep=0.06f;item.shrinkRate=0.94f;item.verticalFlash=true;Add(item);
}
void XParticleList::CreateTorchFire1(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x187,110*RandomF(0.9f,1.1f),1,0,0};item.baseSize=110;item.flicker=true;Add(item);
}
void XParticleList::CreateTorchFire2(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x188,34,1,0,0};item.riseSpeed=1.6f;item.shrinkRate=0.96f;item.alphaStep=0.04f;Add(item);
}
void XParticleList::CreateCandleFire1(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x187,80*RandomF(0.9f,1.1f),0.7f,0,0};item.baseSize=80;item.flicker=true;Add(item);
}
void XParticleList::CreateCandleFire2(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x188,20,0.8f,0,0};item.riseSpeed=0.8f;item.shrinkRate=0.965f;item.alphaStep=0.05f;Add(item);
}
void XParticleList::CreateFloorImpact(const D3DVECTOR& p,float size,float growth,int fadeAfter){
 if(items_.size()>=300)return;
 Item item{p,0x295,size,1,0,0};item.sizeIncrement=growth;item.fadeAfter=fadeAfter;Add(item);
}
void XParticleList::CreateLandEffect(const D3DVECTOR& p){CreateFloorImpact(p,30,3.5f,10);}
void XParticleList::CreateHammerEffect(const D3DVECTOR& p){CreateFloorImpact(p,60,4,15);}
void XParticleList::CreateEnemyExplode(const D3DVECTOR& p,int large){
 if(items_.size()>=300)return;
 Item item{p,0x190,large?180.0f:100.0f,1,96,0};item.frameDuration=6;item.frameCount=16;Add(item);
}
void XParticleList::CreateBulletExplode(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x192,60,1,64,0};item.frameDuration=4;item.frameCount=16;Add(item);
 if(game_&&game_->app&&game_->camera)game_->app->PlaySoundA(0x279,p.z,game_->camera->GetLookAtPos().z);
}
void XParticleList::CreateWizardFireFlash(const D3DVECTOR& p){
 if(items_.size()>=300)return;
 Item item{p,0x194,150,1,0,0};item.frameCount=9;item.randomFrames=true;
 item.currentFrame=static_cast<int>(Random(9));item.shrinkRate=0.95f;item.alphaStep=0.12f;Add(item);
}
void XParticleList::CreateGetCoinEffect(const D3DVECTOR& p){
 for(int i=0;i<3&&items_.size()<300;++i){
  const float angle=-pi*0.5f+static_cast<float>(i)*twoPi/3.0f;
  Item item{p,0x294,18,1,0,0};
  const auto direction=Normalize(D3DVECTOR{std::sin(angle),3,std::cos(angle)});
  item.velocity=direction*1.6f;Add(item);
 }
}
void XParticleList::CreateHeroWarpPhoton(int typeA){
 if(items_.size()>=300||!game_)return;
 auto* hero=typeA?game_->heroA:game_->heroB;if(!hero)return;
 Item p{hero->GetPos(),static_cast<WORD>(typeA?0x15c:0x184),18,0,600,0};
 p.photon=1;p.heroA=typeA;p.height=UnitRand()*40;
 p.distFactor=RandomF(0.9f,1.2f);p.speedFactor=RandomF(0.6f,1.0f);
 p.pos.y+=p.height;p.pos.z+=70*p.distFactor;Add(p);
}
void XParticleList::Tick(){
 // Photon trails are appended after iteration so Add cannot invalidate references.
 std::vector<std::pair<D3DVECTOR,int>> trails;
 for(auto& p:items_){
  ++p.age;
  if(p.photon&&game_){
   auto* hero=p.heroA?game_->heroA:game_->heroB;
   if(hero){
    const float wave=std::sin(static_cast<float>(p.age)/300.0f*pi);
    const float distance=(p.age<300?((1-wave)*48+22):22)*p.distFactor;
    const float speed=(p.age<300?(6*wave+0.1f):8)*p.speedFactor;
    p.angle=NormaliseAngle(p.angle-speed*0.01745329252f);
    const auto& h=hero->GetPos();p.pos={h.x+std::sin(p.angle)*distance,h.y+p.height,h.z+std::cos(p.angle)*distance};
    p.alpha=0.5f*(p.age<100?static_cast<float>(p.age)/100:(p.age>=500?static_cast<float>(600-p.age)/100:1.0f));
    if(p.age%5==0)trails.emplace_back(p.pos,p.heroA);
   }
   p.expired=p.age>=p.life;continue;
  }
  if(p.texture==0x294){
   p.pos=p.pos+p.velocity;if(p.age>20)p.alpha*=0.9f;p.expired=p.alpha<=0.03f;continue;
  }
  if(p.texture==0x18f){
   p.size+=p.sizeIncrement;p.sizeIncrement*=0.95f;p.alpha*=0.97f;p.expired=p.alpha<=0.03f;continue;
  }
  if(p.texture==0x1a5){
   p.size+=p.sizeIncrement;p.sizeIncrement*=0.985f;
   if(p.age>50)p.alpha*=0.975f;p.expired=p.alpha<=0.03f;continue;
  }
  if(p.texture==0x295){
   p.size+=p.sizeIncrement;p.sizeIncrement*=0.92f;
   if(p.age>p.fadeAfter)p.alpha*=0.92f;p.expired=p.alpha<=0.03f;continue;
  }
  if(p.frameDuration>0){p.expired=p.age>=p.life;continue;}
  if(p.flicker){
   if(p.age%2==0)p.size=p.baseSize*RandomF(0.9f,1.1f);
   continue;
  }
  p.pos.y+=p.riseSpeed;
  p.alpha-=p.alphaStep;
  p.growthRate*=p.growthDecay;
  if(p.alpha<=p.minAlpha){p.expired=true;continue;}
  p.size*=p.shrinkRate*(1+p.growthRate);
  if(p.randomFrames)p.currentFrame=static_cast<int>(Random(p.frameCount));
 }
 items_.erase(std::remove_if(items_.begin(),items_.end(),[](const auto& p){return p.expired;}),items_.end());
 for(const auto& trail:trails)CreateHeroFireSmoke(trail.first,trail.second,1);
}
void XParticleList::Render(JModelList& list) const{
 for(const auto& p:items_){
  int frame=p.frameDuration>0?(p.age/p.frameDuration)%p.frameCount:0;
  if(p.randomFrames)frame=p.currentFrame+1;
  DrawPart part{};
  part.resource=ParticleDrawResource(p.texture,static_cast<WORD>(frame));
  part.drawId=p.drawId;part.position=p.pos;part.scale=p.size;part.alpha=p.alpha;
  if(p.texture==0x18f){part.yaw=pi*0.5f;part.roll=0.9599310886f;}
  if(p.verticalFlash){part.yaw=0.6108652382f;part.pitch=pi*0.5f;part.scaleZ=1.5f;}
  list.draws.push_back(part);
 }
}

Runtime::Runtime(LevelData level,bool singlePlayer,const std::array<XHeroStatus,2>& status,CollisionLoader loader,BitmapSizes bitmapSizes)
 :map_(PrepareLevel(std::move(level))),bullets_(&game_),coins_(&game_),projectiles_(&game_),torches_(&game_),enemies_(&game_),bitmapSizes_(std::move(bitmapSizes)){
 app_.singlePlayer=singlePlayer;app_.status=status;app_.models.loader=std::move(loader);
 app_.level.currentWorld=map_.Data().world;app_.level.currentLevel=map_.Data().level;
 game_.app=&app_;game_.camera=&camera_;game_.map=&map_;game_.staticObjList=&solids_;game_.candleList=&candles_;
 game_.platformList=&platforms_;game_.heroFireList=&projectiles_;game_.particleList=&particles_;game_.enemyList=&enemies_;game_.torchList=&torches_;game_.bulletList=&bullets_;game_.coinList=&coins_;
 solids_.SetApplication(&app_);solids_.SetGame(&game_);candles_.SetApplication(&app_);candles_.SetGame(&game_);platforms_.SetGame(&game_);coins_.SetGame(&game_);particles_.SetGame(&game_);heroA_=std::make_unique<XHeroA>(&game_);heroB_=std::make_unique<XHeroB>(&game_);game_.heroA=heroA_.get();game_.heroB=heroB_.get();
 heroA_->SetStartPos(MakeD3DVector(singlePlayer?100.0f:60.0f,0,60));heroB_->SetStartPos(MakeD3DVector(140,0,60));Restart();
}
Runtime::~Runtime(){delete game_.boss;game_.boss=nullptr;}
void Runtime::CreateSolids(){
 const auto& map=map_.Data();
 hazards_.clear();
 shopStands_.clear();
 for(int z=0;z<map.Rows();++z){
  if(map.walls[static_cast<std::size_t>(z)]=='C'){
   const D3DVECTOR candle{19.8f,175,z*40.0f+20};candles_.Add(&app_,candle,25,12,25);
   D3DVECTOR fire{candle.x,candle.y+22,candle.z};candleFirePositions_.push_back(fire);
   auto flame=fire;flame.x+=6;flame.y+=6;particles_.CreateCandleFire1(flame);
  }
  for(int x=0;x<5;++x){
   const char c=map.cells[static_cast<std::size_t>(z)*5+x].object;
   D3DVECTOR p{x*40.0f+20,map.Height(x,z)*25.0f,z*40.0f+20};
   const auto add=[&](D3DVECTOR pos,float w,float h,float d){solids_.Add(&app_,pos,w,h,d);};
   const auto square=[&](float w,float h){add(p,w,h,w);};
   float shadowWidth=0;
   switch(c){case 'H':case 'I':case 'J':case 'K':case 'N':shadowWidth=38;break;
    case 'M':shadowWidth=40;break;case 'O':shadowWidth=37;break;case 'U':shadowWidth=28;break;default:break;}
   if(shadowWidth>0){
    auto shadow=std::make_unique<XShadowSimple>(&game_,shadowWidth);shadow->SetPos(p);
    shadow->SetFloorLevel(map.Height(x,z));sceneryShadows_.push_back(std::move(shadow));
   }
   switch(c){
   case 'H':case 'I':case 'J':square(33,34);hazards_.push_back({c,p,0,c=='H'?4:(c=='J'?2:0),0,0.0f,0.0f,app_.models.AllocateDrawId()});break;
   case 'K':{auto q=p;q.y+=30;add(q,32,22,32);square(18,40);hazards_.push_back({c,p,0,0,0,pi*0.5f,0.0f,app_.models.AllocateDrawId()});break;}
   case 'M':square(32,35);square(17,80);break;case 'N':square(30,40);break;case 'O':square(27,42.8f);break;
   case 'P':if(map.Height(x,z)<0)p.y=-38;square(27,map.world==2?165.0f:146.5f);break;case 'Q':square(20,78);break;
   case 'R':square(34,40);hazards_.push_back({c,p});break;case 'S':{add(p,112,1000,120);auto check=p;check.x+=60.0f;shopStands_.push_back({check,{false,false}});break;}
   case 'T':square(35,5);square(12,134.4f);break;
   case 'U':square(24,20);break; // Original XStaticObj_Plant box: 24 wide, 20 high.
   case '/':{
    const int t=FenceType(map,x,z);if(t<0)break;
    if(t==0)add(p,40,100,10);else if(t==1)add(p,10,100,40);else{
     auto q=p;q.x+=(t==2||t==3||t==6||t==7)?-10:10;add(q,30,100,10);
     const auto extra=[&](float dx,float dz,float w,float d){auto v=p;v.x+=dx;v.z+=dz;add(v,w,100,d);};
     switch(t){case 2:case 4:extra(0,-10,10,30);break;case 3:case 5:extra(0,10,10,30);break;
      case 6:extra(0,-10,10,30);extra(10,0,30,10);break;case 7:case 8:extra(0,10,10,30);extra(0,-10,10,30);break;
      case 9:extra(0,10,10,30);extra(-10,0,30,10);break;}
    }break;
   }
   default:break;
   }
  }
 }
}
void Runtime::CreateActors(){
 const auto& map=map_.Data();
 for(int z=0;z<map.Rows();++z)for(int x=0;x<5;++x){const auto& cell=map.cells[static_cast<std::size_t>(z)*5+x];
  const D3DVECTOR p{x*40.0f+20,map.Height(x,z)*25.0f,z*40.0f+20};
  if(cell.object=='$'){auto* coin=coins_.CreateCoin(p);if(coin)coin->SetFloorLevel(map.Height(x,z));}
  else if(cell.object=='*'||cell.object=='+'){auto* torch=torches_.CreateTorch(p,cell.object=='*');if(torch)torch->SetFloorLevel(map.Height(x,z));}
  else if(cell.object>='A'&&cell.object<='G'){auto* platform=platforms_.CreatePlatform(p,static_cast<unsigned char>(cell.object));if(platform)platform->SetFloorLevel(map.Height(x,z));}
  else if(cell.object>='6'&&cell.object<='9'){
   switch(cell.object){case '6':game_.boss=new XBoss_Dragon(&game_,p);break;case '7':game_.boss=new XBoss_Genie(&game_,p);break;case '8':game_.boss=new XBoss_Nest(&game_,p);break;case '9':game_.boss=new XBoss_Wizard(&game_,p);break;default:break;}
  }else {auto* enemy=enemies_.CreateEnemy(p,static_cast<unsigned char>(cell.object));if(enemy)enemy->SetFloorLevel(map.Height(x,z));}
 }
}
void Runtime::Restart(){
 (void)app_.midiList.TakeStopRequest();
 delete game_.boss;game_.boss=nullptr;app_.input.Clear();shopInputHandled_=false;shopPhase_=ShopPhase::CLOSED;shopHero_=nullptr;shopTicks_=0;shopSelection_=0;projectiles_.Empty();bullets_.Empty();enemies_.Empty();torches_.Empty();platforms_.Empty();coins_.Empty();particles_.Clear();solids_.Clear();candles_.Clear();hazards_.clear();shopStands_.clear();sceneryShadows_.clear();candleFirePositions_.clear();candleFireTimer_=0;waterTicks_=0;camera_.ResetShaking();app_.display={};
 CreateSolids();heroA_->Reset();if(!app_.singlePlayer)heroB_->Reset();map_.ResetGoal();cameraZ_=160;camera_.SetZ(cameraZ_);CreateActors();
}
void Runtime::ProcessHazards(){
 constexpr float piOverFour=0.785398185f;
 for(auto& hazard:hazards_){
  ++hazard.counter;
  if(hazard.type=='H'||hazard.type=='I'||hazard.type=='J'){
   if(hazard.counter%550u==0u){D3DVECTOR spawn=hazard.pos;spawn.y+=21.0f;
    if(app_.level.currentWorld<=1)bullets_.CreateCannonRBall(spawn,static_cast<float>(hazard.direction)*piOverFour);
    else bullets_.CreateCannonBall(spawn,hazard.direction);
    hazard.pitch=-0.13962634f;app_.PlaySoundA(0x262,hazard.pos.z,camera_.GetLookAtPos().z);
   }else hazard.pitch=MakeAngleCloseTo_Constant(hazard.pitch,0.0f,0.00261799386f);
  }else if(hazard.type=='K'){
   if(hazard.phase==0){hazard.yaw=MakeAngleCloseTo_Constant(hazard.yaw,game_.FindDirToCloserHero(hazard.pos),0.0104719754f);
    if(hazard.counter>=430u){hazard.counter=0;hazard.phase=1;}
   }else{
    if(hazard.counter==60u){D3DVECTOR spawn=hazard.pos;spawn.x+=std::sin(hazard.yaw)*5.0f;spawn.y+=40.0f;spawn.z+=std::cos(hazard.yaw)*5.0f;
     bullets_.CreateCannonRBall(spawn,hazard.yaw);hazard.pitch=-0.13962634f;app_.PlaySoundA(0x262,hazard.pos.z,camera_.GetLookAtPos().z);}
    if(hazard.counter>=120u){hazard.counter=0;hazard.phase=0;}
   }
   hazard.pitch=MakeAngleCloseTo_Constant(hazard.pitch,0.0f,0.00261799386f);
  }else if(hazard.type=='R'&&hazard.counter%1000u==0u){bullets_.CreateRocket(hazard.pos);}
 }
}
void Runtime::DrawHazards(){
 constexpr float piOverFour=0.785398185f;
 for(const auto& hazard:hazards_){
  if(hazard.type=='H'||hazard.type=='I'||hazard.type=='J'){
   DrawPart cannon{};cannon.resource=0x18c;cannon.position=hazard.pos;cannon.yaw=static_cast<float>(hazard.direction)*piOverFour;cannon.pitch=hazard.pitch;cannon.drawId=hazard.drawId;app_.models.draws.push_back(cannon);
  }else if(hazard.type=='K'){
   DrawPart base{};base.resource=0x1f3;base.position=hazard.pos;app_.models.draws.push_back(base);
   DrawPart turret{};turret.resource=0x1f4;turret.position=hazard.pos;turret.yaw=hazard.yaw;turret.pitch=hazard.pitch;turret.drawId=hazard.drawId;app_.models.draws.push_back(turret);
  }
 }
}
void Runtime::RefreshShopItems(){
 const int world=app_.level.currentWorld;
 shopItems_[0]={6,20,0x212,false};shopItems_[1]={7,100,0x214,false};
 if(world<=0){shopItems_[2]={3,200,0x215,false};shopItems_[3]={1,300,0x210,false};}
 else if(world==1){shopItems_[2]={1,200,0x210,false};shopItems_[3]={4,300,0x211,false};}
 else if(world==2){shopItems_[2]={4,300,0x211,false};shopItems_[3]={2,400,0x216,false};}
 else{shopItems_[2]={2,400,0x216,false};shopItems_[3]={5,500,0x217,false};}
 if(!shopHero_)return;
 const auto& status=app_.status[shopHero_->IsHeroA()?0:1];
 for(auto& item:shopItems_)item.enabled=status.gold>=item.price;
 if(status.life>=5)shopItems_[0].enabled=false;
 if(status.magicLevel>=7)shopItems_[1].enabled=false;
 for(std::size_t i=2;i<shopItems_.size();++i)
  if(status.wandType==shopItems_[i].type)shopItems_[i].enabled=false;
}
void Runtime::StartShop(XHeroBase* hero){
 if(!hero||shopPhase_!=ShopPhase::CLOSED)return;
 shopHero_=hero;shopSelection_=4;shopTicks_=0;shopPhase_=ShopPhase::FADE_IN;RefreshShopItems();
}
void Runtime::CheckShopTriggers(){
 XHeroBase* heroes[2]={heroA_.get(),app_.singlePlayer?nullptr:heroB_.get()};
 for(auto& shop:shopStands_)for(int i=0;i<2;++i){
  if(!heroes[i])continue;
  // Rearm only outside the entry radius. Rearming at 22 while entry allows
  // 30 immediately reopened the shop for a visitor still standing near it.
  if(ApproxDistance(shop.checkPos,heroes[i]->GetPos())>=30.0f)shop.heroTriggered[static_cast<std::size_t>(i)]=false;
 }
 if(shopPhase_!=ShopPhase::CLOSED)return;
 float bestDistance=30.0f;ShopStand* nearestShop=nullptr;XHeroBase* nearestHero=nullptr;
 for(auto& shop:shopStands_)for(int i=0;i<2;++i){
  XHeroBase* hero=heroes[i];if(!hero||shop.heroTriggered[static_cast<std::size_t>(i)]||hero->GetLiveState()!=XHeroBase::NORMAL)continue;
  const float distance=ApproxDistance(shop.checkPos,hero->GetPos());
  if(distance<bestDistance){bestDistance=distance;nearestShop=&shop;nearestHero=hero;}
 }
 if(!nearestShop||!nearestHero)return;
 // Mark every nearby player as entered; otherwise the other player can
 // reopen the modal immediately after the first player closes it.
 for(int i=0;i<2;++i)if(heroes[i]&&ApproxDistance(nearestShop->checkPos,heroes[i]->GetPos())<30.0f)
  nearestShop->heroTriggered[static_cast<std::size_t>(i)]=true;
 StartShop(nearestHero);
}
void Runtime::TickShop(){
 if(shopPhase_==ShopPhase::CLOSED)return;
 ++shopTicks_;
 if(shopPhase_==ShopPhase::FADE_IN&&shopTicks_>=40){shopPhase_=ShopPhase::ACTIVE;shopTicks_=0;}
 else if(shopPhase_==ShopPhase::FADE_OUT&&shopTicks_>=40){shopPhase_=ShopPhase::CLOSED;shopTicks_=0;shopHero_=nullptr;return;}
 if(shopPhase_!=ShopPhase::ACTIVE||shopInputHandled_)return;
 shopInputHandled_=true;
 auto& input=app_.input;
 const int joyNo=shopHero_&&!shopHero_->IsHeroA()?1:0;
 using ::magebros::vulkan::GameAction;
 const bool left=input.GetActionPressed(joyNo,GameAction::Left)!=0;
 const bool right=input.GetActionPressed(joyNo,GameAction::Right)!=0;
 const bool up=input.GetActionPressed(joyNo,GameAction::Up)!=0;
 const bool down=input.GetActionPressed(joyNo,GameAction::Down)!=0;
 const bool action=input.GetActionPressed(joyNo,GameAction::Fire)||
                   input.GetActionPressed(joyNo,GameAction::Jump)||
                   input.GetActionPressed(joyNo,GameAction::Start);
 if(input.GetActionPressed(joyNo,GameAction::Back)){app_.GetSoundList()->PlayMono(0xed,1.0f,0);shopPhase_=ShopPhase::FADE_OUT;shopTicks_=0;return;}
 int next=shopSelection_;
 if(left){if(next==4)next=3;else if((next&1)==0)++next;else --next;}
 else if(right){if(next==4)next=0;else if((next&1)==0)++next;else --next;}
 else if(up){if(next==4)next=2;else if(next<2)next+=2;else next-=2;}
 else if(down){if(next==4)next=0;else if(next>=2)next=4;else next+=2;}
 if(next!=shopSelection_){shopSelection_=next;app_.GetSoundList()->PlayMono(0xec,1.0f,0);}
 if(!action)return;
 if(shopSelection_==4){app_.GetSoundList()->PlayMono(0xed,1.0f,0);shopPhase_=ShopPhase::FADE_OUT;shopTicks_=0;return;}
 RefreshShopItems();const auto& item=shopItems_[static_cast<std::size_t>(shopSelection_)];
 if(!item.enabled||!shopHero_)return;
 app_.GetSoundList()->PlayMono(0xed,1.0f,0);
 auto& status=app_.status[shopHero_->IsHeroA()?0:1];
 if(item.type==6)++status.life;
 else if(item.type==7)++status.magicLevel;
 else status.wandType=static_cast<signed char>(item.type);
 shopHero_->UpdateMagicLevel();
 shopHero_->DecreaseGold(item.price);RefreshShopItems();
}
void Runtime::Tick(){
 ++waterTicks_;
 if(shopPhase_!=ShopPhase::CLOSED){TickShop();app_.display.ProcessFrame();camera_.ProcessShakeFrame();return;}
 particles_.Tick();app_.display.ProcessFrame();if(!candleFirePositions_.empty()&&++candleFireTimer_%15u==0u)
  for(const auto& fire:candleFirePositions_)particles_.CreateCandleFire2(RandomPosXZ(fire,6.0f));
 projectiles_.ProcessFrame();
 bullets_.ProcessFrame();
 heroA_->ProcessFrame(*heroB_);heroB_->ProcessFrame(*heroA_);
 enemies_.ProcessFrame();if(game_.boss)game_.boss->ProcessFrame();coins_.ProcessFrame();torches_.ProcessFrame();platforms_.ProcessFrame();ProcessHazards();solids_.ProcessFrame();
 map_.TickGoal(torches_.GetLitTorch(),torches_.GetNumTorch(),game_.boss&&game_.boss->BossDefeated());
 if(map_.ReadyForWarp()){
  const auto timer=map_.GoalTimer();
  if(timer%60u==0u){auto ring=map_.GetGoalPos();ring.y+=0.5f;particles_.CreateWarpRing(ring);}
  if(timer%120u==0u)app_.PlaySoundA(0x00ea,map_.GetGoalPos().z,camera_.GetLookAtPos().z);
 }
 const bool a=heroA_->GetLiveState()!=XHeroBase::NON&&heroA_->GetLiveState()!=XHeroBase::DEAD&&heroA_->GetLiveState()!=XHeroBase::COMPLETED;
 const bool b=heroB_->GetLiveState()!=XHeroBase::NON&&heroB_->GetLiveState()!=XHeroBase::DEAD&&heroB_->GetLiveState()!=XHeroBase::COMPLETED;
 if(a||b){float target=a?heroA_->GetPos().z:heroB_->GetPos().z;if(a&&b){const float z1=heroA_->GetPos().z,z2=heroB_->GetPos().z;target=(std::max)(z1,z2)-(std::min)(std::fabs(z1-z2),240.0f)*0.5f;}
  target=std::clamp(target,160.0f,(std::max)(160.0f,static_cast<float>(map_.Data().Rows()-4)*40.0f));
  cameraZ_=MakeValueCloseTo(cameraZ_,target,0.5f,0.5f,5.0f);
 }
 camera_.SetZ(cameraZ_);
 camera_.ProcessShakeFrame();
 CheckShopTriggers();
}
bool Runtime::Completed() const{
 const auto a=heroA_->GetLiveState(),b=heroB_->GetLiveState();
 if(app_.singlePlayer)return a==XHeroBase::COMPLETED;
 return (a==XHeroBase::COMPLETED&&(b==XHeroBase::COMPLETED||b==XHeroBase::DEAD))||(a==XHeroBase::DEAD&&b==XHeroBase::COMPLETED);
}
bool Runtime::Failed() const{
 const auto a=heroA_->GetLiveState(),b=heroB_->GetLiveState();
 return app_.singlePlayer?a==XHeroBase::DEAD:(a==XHeroBase::DEAD&&b==XHeroBase::DEAD);
}
void Runtime::TriggerEscapeDeath(){
 shopPhase_=ShopPhase::CLOSED;
 shopHero_=nullptr;
 XHeroBase* const heroes[]={heroA_.get(),heroB_.get()};
 for(auto* hero:heroes){
  const auto state=hero->GetLiveState();
  if(state==XHeroBase::NORMAL||state==XHeroBase::WARP)hero->StartDying();
 }
}
const std::vector<DrawPart>& Runtime::Draws(){
 app_.models.draws.clear();solids_.Render();enemies_.Render();if(game_.boss)game_.boss->Render();
 const auto drawHero=[&](XHeroBase& hero,unsigned player){
  const auto first=app_.models.draws.size();hero.Render();
  for(auto i=first;i<app_.models.draws.size();++i){
   auto& part=app_.models.draws[i];part.resource=RemapPlayerWand(part.resource,player);
  }
 };
 drawHero(*heroA_,0);drawHero(*heroB_,1);
 projectiles_.Render(camera_.GetViewMatrix());bullets_.Render();coins_.Render();platforms_.Render();DrawHazards();
 for(const auto& shadow:sceneryShadows_)shadow->Render();
 particles_.Render(app_.models);return app_.models.draws;
}
void Runtime::DrawShop(std::vector<DrawPart>& draws) const{
 if(shopPhase_==ShopPhase::CLOSED||!shopHero_)return;
 float fade=1.0f;
 if(shopPhase_==ShopPhase::FADE_IN)fade=std::clamp(static_cast<float>(shopTicks_)/40.0f,0.0f,1.0f);
 else if(shopPhase_==ShopPhase::FADE_OUT)fade=1.0f-std::clamp(static_cast<float>(shopTicks_)/40.0f,0.0f,1.0f);
 const auto dimensions=[&](WORD id)->std::array<std::uint32_t,2>{const auto it=bitmapSizes_.find(id);return it==bitmapSizes_.end()?std::array<std::uint32_t,2>{0,0}:it->second;};
 const auto sprite=[&](WORD id,int frame,int x,int y,float scale=1.0f,float alpha=1.0f){
  if(dimensions(id)[0]==0)return;DrawPart part{};part.resource=HudDrawResource(id,static_cast<WORD>(frame));
  part.position={static_cast<float>(x),static_cast<float>(y),0};part.scale=scale;part.alpha=alpha;part.screenSpace=true;draws.push_back(part);
 };
 const auto number=[&](int value,int x,int y){
  const std::string text=std::to_string((std::max)(0,value));const int pitch=static_cast<int>(dimensions(0x0ba)[0]/3);
  for(std::size_t i=0;i<text.size();++i)sprite(0x0ba,text[i]-'0',x+static_cast<int>(i)*pitch,y,1.0f,fade);
 };
 // Bitmap 0x218 is a solid black tile, kept un-keyed in the scene atlas.
 DrawPart shade{};shade.resource=HudDrawResource(0x218);shade.position={0,0,0};shade.scale=10.0f;shade.alpha=0.72f*fade;shade.screenSpace=true;shade.anchor=HudAnchor::FullScreen;draws.push_back(shade);
 sprite(0x221,0,181,16,1.0f,fade);
 sprite(0x213,0,38,82,0.48f,fade);
 const auto& status=app_.status[shopHero_->IsHeroA()?0:1];
 sprite(shopHero_->IsHeroA()?0x1fd:0x1fe,0,39,204,1.0f,fade);
 sprite(0x21f,0,82,208,1.0f,fade);
 sprite(0x21c,std::clamp<int>(status.wandType,0,5),39,237,1.0f,fade);
 sprite(0x220,0,39,274,1.0f,fade);number(status.magicLevel,174,274);
 const int itemX[4]={220,358,220,358};const int itemY[4]={83,83,226,226};
 for(int i=0;i<4;++i){
  const int x=itemX[i],y=itemY[i];
  sprite(0x21b,shopSelection_==i?0:1,x,y,1.0f,fade);
  sprite(shopItems_[static_cast<std::size_t>(i)].texture,shopItems_[static_cast<std::size_t>(i)].enabled?0:1,x+11,y+10,1.0f,fade);
 }
 sprite(0x219,0,273,395,shopSelection_==4?1.12f:1.0f,fade);
}
void Runtime::BuildHudDraws(std::vector<DrawPart>& draws,int fps) const{
 draws.clear();
 HudAnchor anchor=HudAnchor::TopLeft;
 const auto dimensions=[&](WORD id)->std::array<std::uint32_t,2>{const auto it=bitmapSizes_.find(id);return it==bitmapSizes_.end()?std::array<std::uint32_t,2>{0,0}:it->second;};
 const auto width=[&](WORD id){return static_cast<int>(dimensions(id)[0]);};
 const auto height=[&](WORD id,int frames=1){return frames>0?static_cast<int>(dimensions(id)[1]/static_cast<std::uint32_t>(frames)):0;};
 const auto sprite=[&](WORD id,int frame,int x,int y){
  if(dimensions(id)[0]==0)return;
  DrawPart part{};part.resource=HudDrawResource(id,static_cast<WORD>(frame));
  part.position={static_cast<float>(x),static_cast<float>(y),0};part.screenSpace=true;
  part.anchor=anchor;draws.push_back(part);
 };
 const auto number=[&](int value,int digits,int x,int y){
  if(digits<=0)return;std::string text=std::to_string((std::max)(0,value));
  if(static_cast<int>(text.size())<digits)text.insert(text.begin(),static_cast<std::size_t>(digits-static_cast<int>(text.size())),'0');
  if(static_cast<int>(text.size())>digits)text.erase(0,text.size()-static_cast<std::size_t>(digits));
  const int pitch=width(0x0ba)/3;
  for(std::size_t i=0;i<text.size();++i)sprite(0x0ba,text[i]-'0',x+static_cast<int>(i)*pitch,y);
 };
 constexpr int topY=4;int x=8;
 sprite(0x0b9,0,x,topY);x+=width(0x0b9)+4;
 number(static_cast<int>(app_.level.currentWorld)+1,1,x,topY);x+=width(0x0ba)/3;
 sprite(0x1a3,0,x,topY);x+=width(0x1a3)/3;
 number(static_cast<int>(app_.level.currentLevel)+1,2,x,topY);
 const int rowY=height(0x0b9)+10;
 if(!game_.boss){
  x=8;sprite(0x1a1,0,x,rowY);x+=width(0x1a1)+4;
  number(torches_.GetLitTorch(),2,x,rowY);x+=width(0x0ba)/3*2;
  sprite(0x1a2,0,x,rowY);x+=width(0x1a2)/3;
  number(torches_.GetNumTorch(),2,x,rowY);
 }else{
  x=8;sprite(0x20f,0,x,rowY);x+=width(0x20f)+4;
  const int blink=static_cast<int>((app_.display.localCounter>>4)%4u);
  for(int i=0;i<game_.boss->GetHealthMain();++i){sprite(0x20e,blink,x,rowY+1);x+=width(0x20e)/2-8;}
 }
 const auto hero=[&](bool heroA,int iconX,int labelX){
  const auto& stats=app_.status[heroA?0:1];const XHeroBase& character=heroA?static_cast<const XHeroBase&>(*heroA_):static_cast<const XHeroBase&>(*heroB_);
  const WORD icon=heroA?0x1fd:0x1fe,lifeLabel=heroA?0x19b:0x19c,goldLabel=heroA?0x199:0x19a,magicLabel=heroA?0x19d:0x19e;
  sprite(icon,0,iconX,topY);sprite(lifeLabel,0,labelX,topY);
  int heartX=labelX+width(lifeLabel)+4;
  const int heartFrame=static_cast<int>((app_.display.localCounter>>4)%4u);
  if(character.GetLiveState()!=XHeroBase::DEAD)
   for(int i=0;i<stats.life;++i){sprite(0x1a0,heartFrame,heartX,topY+1);heartX+=width(0x1a0)/2-6;}
  int y=topY+height(lifeLabel)+2;sprite(goldLabel,0,labelX,y);number(stats.gold,4,labelX+width(goldLabel)+4,y);
  y+=height(goldLabel)+2;sprite(magicLabel,0,labelX,y);
  int ledX=labelX+width(magicLabel)+4;const int ledY=y+2;const bool dead=character.GetLiveState()==XHeroBase::DEAD;
  for(int i=0;i<10;++i){sprite(0x19f,!dead&&i<stats.magicPoint?1:0,ledX,ledY);ledX+=width(0x19f)/4;}
 };
 anchor=HudAnchor::TopRight;
 hero(true,0x1c2,0x1ec);
 if(!app_.singlePlayer)hero(false,0x104,0x12e);
 anchor=HudAnchor::Center;
 const auto lost=[&](bool heroA){
  const int timer=heroA?app_.display.lostGoldTimerA:app_.display.lostGoldTimerB;if(timer<=0)return;
  const WORD label=heroA?0x230:0x231;
  const int labelY=(heroA?0x0f0:0x10b)-height(label)/2;
  const int labelX=0x140-width(label)/2;sprite(label,0,labelX,labelY);
  // The baked message has its baseline at 26, while HUD digits use 21.
  number(heroA?app_.display.lostGoldA:app_.display.lostGoldB,3,labelX+198,labelY+5);
 };
 lost(false);lost(true);DrawShop(draws);
 if(fps>=0){
  // Use the same fitted 4:3 area as the menu and ending.
  const int digitWidth=width(0x0bb)/3;
  const auto position=PlaceFps(width(0x0bf),height(0x0bf),digitWidth);
  sprite(0x0bf,0,position.labelX,position.y);
  int digitX=position.numberX;
  fps=(std::min)(fps,999);
  for(int place:{100,10,1}){
   sprite(0x0bb,fps/place%10,digitX,position.y);
   digitX+=digitWidth;
  }
 }
}
std::vector<WORD> Runtime::TakeSounds(){auto out=std::move(app_.sounds);app_.sounds.clear();app_.soundPans.clear();return out;}
std::vector<SoundEvent> Runtime::TakeSoundEvents(){
 std::vector<SoundEvent> out;out.reserve(app_.sounds.size());
 for(std::size_t i=0;i<app_.sounds.size();++i)
  out.push_back({app_.sounds[i],i<app_.soundPans.size()?app_.soundPans[i]:0.0f});
 app_.sounds.clear();app_.soundPans.clear();return out;
}
} // namespace magebros::vulkan::legacy
