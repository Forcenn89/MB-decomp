#include "legacy_compat.hpp"
#include <cmath>

namespace magebros::vulkan::legacy {
XStaticObj_GenieLamp::XStaticObj_GenieLamp(XGameObject* _game,const D3DVECTOR& _position)
 :game(_game),localCounter(0),moveState(NORMAL),pos(_position),holePos{_position.x,_position.y+28.0f,_position.z-30.0f},
  model(new JObject3DX(_game->app->GetModelList(),0x01ea)),shadow(new XShadowSimple(_game,36.0f)),collideBox(new XCollideBox(_game->app,30.0f,24.0f)){
 model->SetPos(pos);model->SetYaw(3.14159265358979323846f);model->UpdateWorldMatrix();shadow->SetPosXZ(pos);collideBox->SetPos(pos);
}
XStaticObj_GenieLamp::~XStaticObj_GenieLamp(){delete model;delete shadow;delete collideBox;}
void XStaticObj_GenieLamp::ProcessFrame(){
 ++localCounter;if(moveState!=SHAKE)return;
 const float phase=(static_cast<float>(localCounter)/500.0f)*120.0f*3.14159265358979323846f;
 model->SetPitch(std::sin(phase)*0.06981317f);model->UpdateWorldMatrix();
 if(localCounter%16u==0u&&game->particleList)game->particleList->CreateLampSteam(holePos);
 if(localCounter>=500u){localCounter=0;moveState=NORMAL;}
}
void XStaticObj_GenieLamp::Render(){model->Render();if(shadow){shadow->SetPosXZ(pos);shadow->Render();}}
void XStaticObj_GenieLamp::StartShaking(){localCounter=0;moveState=SHAKE;}
}
