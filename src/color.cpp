#include "color.hpp"
#include "glm/glm.hpp"
#include "types.h"

Color::Color(u32 argb) {
    inner = { ((argb >> 16) & 0xFF) / 256.0f,
        ((argb >> 8) & 0xFF) / 256.0f,
        ((argb >> 0) & 0xFF) / 256.0f,
        ((argb >> 24) & 0xFF) / 256.0f };
}

Color Color::White = 0xFFFFFFFF;
Color Color::Black = 0xFF000000;
Color Color::Transparent = 0x00000000;
