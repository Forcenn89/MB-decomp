#include "recovered_sprite.hpp"

#include "recovered_standard.hpp"

JSprite::JSprite(JSurfaceList* surfaceListValue, unsigned short resourceId,
                 int frameCount)
    : surfaceList(surfaceListValue), resId(resourceId), posX(0.0f),
      posY(0.0f), width(-1), height(-1), drawWidth(-1), drawHeight(-1),
      currentFrame(0), numFrames(frameCount) {
    JSurface* surface = surfaceList->GetByResId(resId);
    width = surface->GetWidth();
    height = surface->GetHeight() / numFrames;
}

JSprite::~JSprite() = default;

float JSprite::GetPosX() const { return posX; }
float JSprite::GetPosY() const { return posY; }

int JSprite::GetPosIntX() const {
    return static_cast<int>(Round(posX));
}

int JSprite::GetPosIntY() const {
    return static_cast<int>(Round(posY));
}

int JSprite::GetCenterIntX() const {
    return GetPosIntX() + width / 2;
}

int JSprite::GetCenterIntY() const {
    return GetPosIntY() + height / 2;
}

int JSprite::GetWidth() const { return width; }
int JSprite::GetHeight() const { return height; }
int JSprite::GetCurrentFrame() const { return currentFrame; }
int JSprite::GetNumFrames() const { return numFrames; }

void JSprite::SetPosition(int x, int y) {
    posX = static_cast<float>(x);
    posY = static_cast<float>(y);
}

void JSprite::SetPosX(int x) { posX = static_cast<float>(x); }
void JSprite::SetPosY(int y) { posY = static_cast<float>(y); }
void JSprite::ShiftPosX(float dx) { posX += dx; }
void JSprite::ShiftPosY(float dy) { posY += dy; }

void JSprite::SetCenterPos(int x, int y) {
    posX = static_cast<float>(x - width / 2);
    posY = static_cast<float>(y - height / 2);
}

void JSprite::SetCurrentFrame(int frame) { currentFrame = frame; }

void JSprite::IncrCurrentFrame() {
    currentFrame = (currentFrame + 1) % numFrames;
}

void JSprite::SetDrawSize(int requestedWidth, int requestedHeight) {
    drawWidth = requestedWidth;
    drawHeight = requestedHeight;
}

void JSprite::Draw(IDirectDrawSurface7* destination) {
    if (destination == nullptr) return;

    JSurface* surface = surfaceList->GetByResId(resId);
    IDirectDrawSurface7* sourceSurface = surface->GetDDSurface();

    RECT destinationRect{};
    destinationRect.left = GetPosIntX();
    destinationRect.top = GetPosIntY();
    const int targetWidth = drawWidth < 0 ? width : drawWidth;
    const int targetHeight = drawHeight < 0 ? height : drawHeight;
    destinationRect.right = destinationRect.left + targetWidth;
    destinationRect.bottom = destinationRect.top + targetHeight;

    RECT sourceRect{};
    sourceRect.left = 0;
    sourceRect.top = currentFrame * height;
    sourceRect.right = width;
    sourceRect.bottom = sourceRect.top + height;

    const DWORD flags = surface->UseColorKey() ? 0x01008000u : 0x01000000u;
    destination->Blt(&destinationRect, sourceSurface, &sourceRect, flags,
                     nullptr);
}

void JSprite::DrawScale(IDirectDrawSurface7* destination, float amount) {
    DrawScaleXY(destination, amount, amount);
}

void JSprite::DrawScaleX(IDirectDrawSurface7* destination, float amountX) {
    DrawScaleXY(destination, amountX, 1.0f);
}

void JSprite::DrawScaleY(IDirectDrawSurface7* destination, float amountY) {
    DrawScaleXY(destination, 1.0f, amountY);
}

void JSprite::DrawScaleXY(IDirectDrawSurface7* destination,
                          float amountX, float amountY) {
    if (destination == nullptr) return;

    JSurface* surface = surfaceList->GetByResId(resId);
    IDirectDrawSurface7* sourceSurface = surface->GetDDSurface();

    const int targetWidth = static_cast<int>(Round(
        static_cast<float>(width) * amountX));
    const int targetHeight = static_cast<int>(Round(
        static_cast<float>(height) * amountY));
    const int left = GetCenterIntX() - targetWidth / 2;
    const int top = GetCenterIntY() - targetHeight / 2;

    RECT destinationRect{};
    destinationRect.left = left;
    destinationRect.top = top;
    destinationRect.right = left + targetWidth;
    destinationRect.bottom = top + targetHeight;

    RECT sourceRect{};
    sourceRect.left = 0;
    sourceRect.top = currentFrame * height;
    sourceRect.right = width;
    sourceRect.bottom = sourceRect.top + height;

    const DWORD flags = surface->UseColorKey() ? 0x01008000u : 0x01000000u;
    destination->Blt(&destinationRect, sourceSurface, &sourceRect, flags,
                     nullptr);
}
