#pragma once

#include "recovered_services.hpp"

class JSprite {
public:
    JSprite(JSurfaceList* surfaceList, unsigned short resId, int numFrames);
    virtual ~JSprite();

    float GetPosX() const;
    float GetPosY() const;
    int GetPosIntX() const;
    int GetPosIntY() const;
    int GetCenterIntX() const;
    int GetCenterIntY() const;
    int GetWidth() const;
    int GetHeight() const;
    int GetCurrentFrame() const;
    int GetNumFrames() const;
    void SetPosition(int x, int y);
    void SetPosX(int x);
    void SetPosY(int y);
    void ShiftPosX(float dx);
    void ShiftPosY(float dy);
    void SetCenterPos(int x, int y);
    void SetCurrentFrame(int currentFrame);
    void IncrCurrentFrame();
    void SetDrawSize(int drawWidth, int drawHeight);
    void Draw(IDirectDrawSurface7* destination);
    void DrawScale(IDirectDrawSurface7* destination, float amount);
    void DrawScaleX(IDirectDrawSurface7* destination, float amountX);
    void DrawScaleY(IDirectDrawSurface7* destination, float amountY);
    void DrawScaleXY(IDirectDrawSurface7* destination,
                     float amountX, float amountY);

private:
    JSurfaceList* surfaceList;
    unsigned short resId;
    float posX;
    float posY;
    int width;
    int height;
    int drawWidth;
    int drawHeight;
    int currentFrame;
    int numFrames;
};

class JNumber {
public:
    JNumber(JSurfaceList* surfaceList, unsigned short resId, int numFrames);
    virtual ~JNumber();

    void SetPosition(int x, int y);
    void SetDisplayZero(int display);
    void SetNumDigits(int numDigits);
    void SetNumber(int number);
    void Draw(IDirectDrawSurface7* destination);
    int GetPosX() const;
    int GetPosY() const;
    int GetDigitWidth() const;
    int GetWidth() const;
    int GetHeight() const;

private:
    JNumber(const JNumber&);
    const JNumber& operator=(const JNumber&);

    JSprite* numberSprite;
    int posX;
    int posY;
    int displayZero;
    int numDigits;
    int number;
};

#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
static_assert(sizeof(JSprite) == 44, "PDB JSprite");
static_assert(sizeof(JNumber) == 28, "PDB JNumber");
#endif
