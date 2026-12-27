#pragma once

#include "objects.hpp"
#include "types.h"
#include <functional>
#include <span>
#include <string>

class Texture2D {
  public:
    static Texture2D create(
        u32 width,
        u32 height,
        u8* data,
        bool nearest = false,
        bool rgb = true
    );

    static Texture2D from_fn(
        u32 width,
        u32 height,
        std::function<std::array<u8, 4>(u32 x, u32 y)> fn,
        bool nearest = false
    );

    static Texture2D read(std::string path, bool nearest = true);
    static Texture2D read2(std::span<const u8> data, bool nearest = true);

    void bind() const;

    static void unbind();

    DELETE_FUNCS_2(Texture2D, glDeleteTextures, "texture")
};
