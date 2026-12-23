#include "recovered_enemy.hpp"

#include "recovered_services.hpp"
#include "recovered_standard.hpp"

#include <cfloat>
#include <cmath>
#include <new>

XEnemyBase::XEnemyBase(XGameObject* _game, int _OID,
                       const D3DVECTOR& _pos, SIZETYPE _sizeType)
    : game(_game), OID(_OID), sizeType(_sizeType), liveState(NON),
      localCounter(0), startPos(_pos), pos(_pos), dir(0.0f), roll(0.0f),
      pitch(0.0f), yaw(0.0f), health(0), floorLevel(0), frame(0),
      damageCounter(0), damagable(1), chasable(0), collidable(1),
      noCollisionWhenHeroDamaged(0), verticalSpeed(0.0f), model(nullptr),
      shadow(nullptr), collideBox(nullptr) {}

XEnemyBase::~XEnemyBase() {
    delete model;
    model = nullptr;
    delete shadow;
    shadow = nullptr;
    delete collideBox;
    collideBox = nullptr;
}

const int& XEnemyBase::GetOID() const { return OID; }
const XEnemyBase::LIVESTATE& XEnemyBase::GetLiveState() const {
    return liveState;
}
const XCollideBox& XEnemyBase::GetCollideBox() const { return *collideBox; }
const D3DVECTOR& XEnemyBase::GetPos() const { return pos; }
int XEnemyBase::Damagable() const { return damagable; }
int XEnemyBase::Chasable() const { return chasable; }
int XEnemyBase::Collidable() const { return collidable; }
XEnemyBase::SIZETYPE XEnemyBase::GetSizeType() const { return sizeType; }
int XEnemyBase::GetFloorLevel() const { return floorLevel; }

void XEnemyBase::SetFloorLevel(int _floorLevel) {
    floorLevel = _floorLevel;
    if (shadow != nullptr)
        shadow->SetFloorLevel(floorLevel);
}

int XEnemyBase::CollisionCheck_Fire(const XHeroFire& fire) {
    if (liveState != NORMAL)
        return 0;

    const D3DVECTOR& firePos = fire.GetPos();
    const float radius = fire.GetRadius();
    const float reach = collideBox->WidthZ() + radius;
    if (std::fabs(pos.z - firePos.z) > reach)
        return 0;
    if (std::fabs(pos.x - firePos.x) > reach)
        return 0;
    if (!model->CheckCollision_Sphere(firePos, radius))
        return 0;

    _Damage(fire.GetOwnerHero()->GetPos());
    return 1;
}

void XEnemyBase::Render() {
    if (liveState == NON || !game->camera->IsVisible(pos))
        return;

    if (shadow != nullptr) {
        shadow->SetPosXZ(pos);
        shadow->Render();
    }
    model->SetCurrentFrame(frame);
    model->Render();
    collideBox->Render();
}

void XEnemyBase::ProcessFrame() {
    if (liveState == NON)
        return;

    ++localCounter;
    if (damageCounter > 0) {
        --damageCounter;
        if (damageCounter <= 0)
            model->UseWhiteMaterial(0);
    }
    if (liveState != DEAD)
        return;

    if (localCounter == 1) {
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x027d, pos.z, lookAt.z);
        verticalSpeed = 4.0f;
    }

    const float newY = pos.y + verticalSpeed;
    _SetPosY(newY);
    yaw = NormaliseAngle(yaw + 0.2443460971f);
    verticalSpeed -= 0.08f;
    if (verticalSpeed < -3.0f) {
        pos.y += collideBox->Height() * 0.5f;
        game->particleList->CreateEnemyExplode(pos, sizeType != SMALL);
        game->coinList->CreateEnemyCoin(*this);
        const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
        game->app->PlaySoundA(0x026b, pos.z, lookAt.z);
        liveState = NON;
        return;
    }

    _UpdateWorldMatrix();
}

void XEnemyBase::_Damage(const D3DVECTOR& damagePos) {
    if (!damagable)
        return;

    const D3DVECTOR& lookAt = game->camera->GetLookAtPos();
    game->app->PlaySoundA(0x0270, damagePos.z, lookAt.z);
    damageCounter = 12;
    model->UseWhiteMaterial(1);
    --health;
    if (health <= 0) {
        localCounter = 0;
        liveState = DEAD;
    }
}

int XEnemyBase::_CollisionCheck_Hero(XHeroBase& hero) {
    if (liveState != NORMAL || hero.GetLiveState() != XHeroBase::NORMAL)
        return 0;
    if (noCollisionWhenHeroDamaged && hero.BeingDamage())
        return 0;
    if (!collideBox->CollisionCheck(hero.GetCollideBox()))
        return 0;
    if (!model->CheckCollision(hero.GetModel()))
        return 0;

    hero.Damage();
    hero.KnockBack(pos);
    return 1;
}

void XEnemyBase::_UpdateWorldMatrix() {
    model->SetRoll(roll);
    model->SetPitch(pitch);
    model->SetYaw(yaw);
    model->SetPos(pos);
    model->UpdateWorldMatrix();
}

int XEnemyBase::_UpdatePosX(float& desiredX) {
    const int enemyCollision = game->enemyList->CollisionCheckX(desiredX, *this);
    const int staticCollision = game->staticObjList->CollisionCheckX(
        desiredX, *collideBox, 1);
    const int platformCollision = game->platformList->CollisionCheckX(
        desiredX, *collideBox, 1);
    const int mapCollision = game->map->CollisionCheckX_Floor(
        desiredX, *collideBox, floorLevel);
    _SetPosX(desiredX);
    return enemyCollision | staticCollision | platformCollision | mapCollision;
}

int XEnemyBase::_UpdatePosZ(float& desiredZ) {
    const int enemyCollision = game->enemyList->CollisionCheckZ(desiredZ, *this);
    const int staticCollision = game->staticObjList->CollisionCheckZ(
        desiredZ, *collideBox, 1);
    const int platformCollision = game->platformList->CollisionCheckZ(
        desiredZ, *collideBox, 1);
    const int mapCollision = game->map->CollisionCheckZ_Floor(
        desiredZ, *collideBox, floorLevel);
    _SetPosZ(desiredZ);
    return enemyCollision | staticCollision | platformCollision | mapCollision;
}

int XEnemyBase::_UpdatePosY(float& desiredY) {
    _SetPosY(desiredY);
    return 0;
}

void XEnemyBase::_SetPos(const D3DVECTOR& _pos) {
    _SetPosX(_pos.x);
    _SetPosZ(_pos.z);
    _SetPosY(_pos.y);
}

void XEnemyBase::_SetPosX(const float& x) {
    pos.x = x;
    collideBox->SetPosX(x);
}

void XEnemyBase::_SetPosZ(const float& z) {
    pos.z = z;
    collideBox->SetPosZ(z);
}

void XEnemyBase::_SetPosY(const float& y) {
    pos.y = y;
    collideBox->SetPosY(y);
}

D3DVECTOR XEnemyBase::_GenerateRandomPos() const {
    D3DVECTOR result;
    result.x = RandomF(20.0f, 180.0f);
    result.y = startPos.y;
    result.z = RandomF(startPos.z - 140.0f, startPos.z + 140.0f);
    return result;
}

D3DVECTOR XEnemyBase::_GenerateBehindPos() const {
    D3DVECTOR result = pos;
    const float angle = NormaliseAngle(
        dir + RandomF(120.0f, 240.0f) * 0.0174532924f);
    result.x += std::sin(angle) * 40.0f;
    result.z += std::cos(angle) * 40.0f;
    return result;
}

XEnemyList::XEnemyList(XGameObject* _game)
    : game(_game), enemyArray{}, lastOID(0) {}

XEnemyList::~XEnemyList() { Empty(); }

XEnemyBase* XEnemyList::GetClosestEnemy(const D3DVECTOR& _pos,
                                        float visibleRange) const {
    XEnemyBase* closestEnemy = nullptr;
    float closestDistance = FLT_MAX;
    for (int i = 0; i < 110; ++i) {
        XEnemyBase* enemy = enemyArray[i];
        if (enemy == nullptr)
            break;
        if (!enemy->Chasable() || enemy->GetLiveState() != XEnemyBase::NORMAL)
            continue;
        if (std::fabs(enemy->GetPos().z - _pos.z) > visibleRange)
            continue;

        const float distance = ApproxDistance(_pos, enemy->GetPos());
        if (distance < closestDistance) {
            closestDistance = distance;
            closestEnemy = enemy;
        }
    }
    return closestEnemy;
}

void XEnemyList::Empty() {
    for (int i = 0; i < 110; ++i) {
        delete enemyArray[i];
        enemyArray[i] = nullptr;
    }
}

int XEnemyList::CollisionCheckX(float& desiredX,
                                const XCollideBox& otherBox,
                                int ignoreY) const {
    int collision = 0;
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i) {
        XEnemyBase* enemy = enemyArray[i];
        if (enemy->GetLiveState() == XEnemyBase::NORMAL && enemy->Collidable())
            collision |= enemy->GetCollideBox().CollisionCheckX(
                desiredX, otherBox, ignoreY);
    }
    return collision;
}

int XEnemyList::CollisionCheckZ(float& desiredZ,
                                const XCollideBox& otherBox,
                                int ignoreY) const {
    int collision = 0;
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i) {
        XEnemyBase* enemy = enemyArray[i];
        if (enemy->GetLiveState() == XEnemyBase::NORMAL && enemy->Collidable())
            collision |= enemy->GetCollideBox().CollisionCheckZ(
                desiredZ, otherBox, ignoreY);
    }
    return collision;
}

int XEnemyList::CollisionCheckX(float& desiredX,
                                const XEnemyBase& otherEnemy) const {
    int collision = 0;
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i) {
        XEnemyBase* enemy = enemyArray[i];
        if (enemy->GetLiveState() != XEnemyBase::NORMAL ||
            !enemy->Collidable() || enemy->GetOID() == otherEnemy.GetOID())
            continue;
        collision |= enemy->GetCollideBox().CollisionCheckX(
            desiredX, otherEnemy.GetCollideBox(), 1);
    }
    return collision;
}

int XEnemyList::CollisionCheckZ(float& desiredZ,
                                const XEnemyBase& otherEnemy) const {
    int collision = 0;
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i) {
        XEnemyBase* enemy = enemyArray[i];
        if (enemy->GetLiveState() != XEnemyBase::NORMAL ||
            !enemy->Collidable() || enemy->GetOID() == otherEnemy.GetOID())
            continue;
        collision |= enemy->GetCollideBox().CollisionCheckZ(
            desiredZ, otherEnemy.GetCollideBox(), 1);
    }
    return collision;
}

int XEnemyList::CollisionCheck_Fire(const XHeroFire& fire) {
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i) {
        if (enemyArray[i]->CollisionCheck_Fire(fire))
            return 1;
    }
    return 0;
}

void XEnemyList::ProcessFrame() {
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i)
        enemyArray[i]->ProcessFrame();
}

void XEnemyList::Render() {
    for (int i = 0; i < 110 && enemyArray[i] != nullptr; ++i)
        enemyArray[i]->Render();
}

int XEnemyList::GetNullIndex() const {
    for (int i = 0; i < 110; ++i) {
        if (enemyArray[i] == nullptr)
            return i;
    }
    return -1;
}

XEnemy_Slime::XEnemy_Slime(XGameObject* _game, int _OID,
                           const D3DVECTOR& _pos, SIZETYPE _sizeType)
    : XEnemyBase(_game, _OID, _pos, _sizeType), moveState(NON),
      countdown_LongWait(0), countdown_Jump(0), prevPosForWalk{0.0f, 0.0f, 0.0f} {
    float shadowScale;
    float boxWidth;
    float boxHeight;

    if (sizeType == SMALL) {
        model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x016f);
        if (model != nullptr) {
            model->AppendFrame(0x016e);
            model->AppendFrame(0x016d);
            model->AppendFrame(0x016e);
            model->SetCollisionModel(0x0177);
        }
        shadowScale = 34.0f;
        boxWidth = 34.0f;
        boxHeight = 18.0f;
        health = 1;
    } else if (sizeType == KING) {
        model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x01e1);
        if (model != nullptr) {
            model->AppendFrame(0x01e2);
            model->AppendFrame(0x01e3);
            model->AppendFrame(0x01e2);
            model->SetCollisionModel(0x01e4);
        }
        shadowScale = 68.0f;
        boxWidth = 68.0f;
        boxHeight = 36.0f;
        health = 20;
    } else {
        startPos.x = 100.0f;
        pos = startPos;
        model = new (std::nothrow) JObject3DX(game->app->GetModelList(), 0x02c2);
        if (model != nullptr) {
            model->AppendFrame(0x02c0);
            model->AppendFrame(0x02c1);
            model->AppendFrame(0x02c0);
            model->SetCollisionModel(0x02bf);
        }
        shadowScale = 163.2f;
        boxWidth = 163.2f;
        boxHeight = 86.4f;
        health = 120;
    }

    shadow = new (std::nothrow) XShadowSimple(game, shadowScale);
    collideBox = new (std::nothrow) XCollideBox(game->app, boxWidth, boxHeight);
    if (collideBox != nullptr)
        collideBox->SetPos(pos);

    dir = UnitRand() * 6.28318548f;
    yaw = dir;
    _UpdateWorldMatrix();

    countdown_LongWait = static_cast<int>(Random(5)) + 2;
    countdown_Jump = static_cast<int>(Random(4)) + 3;
    chasable = 1;
    liveState = NORMAL;
    frame = 1;
    moveState = WALK;
}

XEnemy_Slime::~XEnemy_Slime() {}

void XEnemy_Slime::ProcessFrame() {
    if (!game->camera->IsUpdatable(pos))
        return;

    XEnemyBase::ProcessFrame();
    if (liveState != NORMAL)
        return;

    switch (moveState) {
    case WALK: _ProcessFrame_Walk(); break;
    case WAIT: _ProcessFrame_Wait(); break;
    case JUMP: _ProcessFrame_Jump(); break;
    case LONGWAIT: _ProcessFrame_LongWait(); break;
    case NON: default: break;
    }

    if (sizeType == QUEEN)
        yaw = MakeAngleCloseTo(yaw, dir, 0.02f, 0.0f, FLT_MAX);
    else
        yaw = MakeAngleCloseTo(yaw, dir, 0.06f, 0.0f, FLT_MAX);
    _UpdateWorldMatrix();
    _CollisionCheck_Hero(*game->heroA);
    _CollisionCheck_Hero(*game->heroB);
}

void XEnemy_Slime::_ProcessFrame_Walk() {
    float step = 0.5f;
    if (sizeType == KING)
        step *= 1.5f;
    else if (sizeType == QUEEN)
        step = 0.0f;

    if (localCounter == 1)
        prevPosForWalk = pos;

    D3DVECTOR target = pos;
    target.x += std::sin(dir) * step;
    target.z += std::cos(dir) * step;
    _UpdatePosX(target.x);
    _UpdatePosZ(target.z);

    frame = static_cast<int>(((localCounter / 10) + 1) % 4);
    if (localCounter < 40)
        return;

    frame = 0;
    if (sizeType != QUEEN && ApproxDistance(prevPosForWalk, pos) < 10.0f)
        countdown_LongWait = 0;
    localCounter = 0;
    moveState = WAIT;
}

void XEnemy_Slime::_ProcessFrame_Wait() {
    if (localCounter < 10)
        return;

    --countdown_LongWait;
    if (countdown_LongWait <= 0) {
        countdown_LongWait = static_cast<int>(Random(5)) + 2;
        moveState = LONGWAIT;
    } else {
        moveState = WALK;
    }
    localCounter = 0;
}

void XEnemy_Slime::_ProcessFrame_Jump() {
    int frameCount = 100;
    float jumpHeight = 60.0f;
    float earlyStep = 0.2f;
    float lateStep = 1.1f;
    if (sizeType == KING) {
        jumpHeight *= 1.5f;
        earlyStep *= 1.5f;
        lateStep *= 1.5f;
    } else if (sizeType == QUEEN) {
        frameCount = 120;
        jumpHeight *= 2.5f;
        earlyStep = 0.0f;
        lateStep = 0.0f;
    }

    D3DVECTOR target = pos;
    if (localCounter < static_cast<unsigned int>(frameCount / 2)) {
        target.x += std::sin(dir) * earlyStep;
        target.z += std::cos(dir) * earlyStep;
        frame = 2;
        pitch = MakeAngleCloseTo(pitch, -0.34906584f, 0.06f, 0.0f, FLT_MAX);
    } else {
        target.x += std::sin(dir) * lateStep;
        target.z += std::cos(dir) * lateStep;
        frame = 1;
        pitch = MakeAngleCloseTo(pitch, 0.34906584f, 0.06f, 0.0f, FLT_MAX);
    }

    const float progress = static_cast<float>(localCounter) /
                           static_cast<float>(frameCount);
    target.y = std::sin(progress * 3.14159274f) * jumpHeight +
               static_cast<float>(floorLevel) * 25.0f;
    _UpdatePosX(target.x);
    _UpdatePosZ(target.z);
    _UpdatePosY(target.y);

    if (localCounter >= static_cast<unsigned int>(frameCount)) {
        frame = 0;
        pitch = 0.0f;
        localCounter = 0;
        moveState = WAIT;
    }
}

void XEnemy_Slime::_ProcessFrame_LongWait() {
    if (localCounter < 60)
        return;

    --countdown_Jump;
    const D3DVECTOR target = _GenerateRandomPos();
    const float direction = FindDirectionXZ(pos, target);
    dir = MakeAngleCloseTo_Constant(dir, direction, 2.09439516f);
    if (countdown_Jump <= 0) {
        countdown_Jump = static_cast<int>(Random(4)) + 3;
        if (game->FindDistanceToCloserHero(pos) < 120.0f) {
            dir = game->FindDirToCloserHero(pos);
            localCounter = 0;
            moveState = JUMP;
            return;
        }
    }

    localCounter = 0;
    moveState = WALK;
}
