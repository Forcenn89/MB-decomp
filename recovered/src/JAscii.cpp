#include "recovered_sprite.hpp"

#include <charconv>
#include <cstddef>

namespace {

// JNumber::Draw used a shared decimal buffer at original VA 0x004d6be0.
char numberText[16];

} // namespace

JNumber::JNumber(JSurfaceList* surfaceList, unsigned short resId,
                 int numFrames)
    : numberSprite(new JSprite(surfaceList, resId, numFrames)), posX(0),
      posY(0), displayZero(1), numDigits(0), number(0) {}

JNumber::~JNumber() {
    delete numberSprite;
    numberSprite = nullptr;
}

void JNumber::SetPosition(int x, int y) {
    posX = x;
    posY = y;
}

void JNumber::SetDisplayZero(int display) { displayZero = display; }
void JNumber::SetNumDigits(int digits) { numDigits = digits; }
void JNumber::SetNumber(int value) { number = value; }

void JNumber::Draw(IDirectDrawSurface7* destination) {
    const auto conversion = std::to_chars(numberText,
                                          numberText + sizeof(numberText) - 1,
                                          number, 10);
    *conversion.ptr = '\0';
    const int textLength = static_cast<int>(conversion.ptr - numberText);
    int x = posX;

    if (numDigits > 0 && textLength < numDigits) {
        const int padding = numDigits - textLength;
        for (int index = 0; index < padding; ++index) {
            numberSprite->SetCurrentFrame(0);
            numberSprite->SetPosition(x, posY);
            if (displayZero != 0) numberSprite->Draw(destination);
            x += GetDigitWidth();
        }
    }

    for (int index = 0; index < textLength; ++index) {
        if (textLength - index > numDigits) continue;

        numberSprite->SetCurrentFrame(numberText[index] - '0');
        numberSprite->SetPosition(x, posY);
        numberSprite->Draw(destination);
        x += GetDigitWidth();
    }
}

int JNumber::GetPosX() const { return posX; }
int JNumber::GetPosY() const { return posY; }

int JNumber::GetDigitWidth() const {
    return numberSprite->GetWidth() / 3;
}

int JNumber::GetWidth() const {
    return GetDigitWidth() * numDigits;
}

int JNumber::GetHeight() const {
    return numberSprite->GetHeight();
}
