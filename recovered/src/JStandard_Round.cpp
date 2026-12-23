#include "recovered_standard.hpp"

// Original 0x00422930 / JStandard.obj. The binary adds or subtracts 0.5f,
// then truncates toward zero, so half values round away from zero.
long Round(float value) {
    if (value >= 0.0f) return static_cast<long>(value + 0.5f);
    return static_cast<long>(value - 0.5f);
}
