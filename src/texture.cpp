#include "texture.hpp"
#include <stb_image.h>

Texture2D Texture2D::create(
    u32 width,
    u32 height,
    u8* data,
    bool nearest,
    bool rgb
) {
    u32 id;
    glGenTextures(1, &id);

    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        rgb ? GL_RGBA : GL_RED,
        width,
        height,
        0,
        rgb ? GL_RGBA : GL_RED,
        GL_UNSIGNED_BYTE,
        data
    );

    glGenerateTextureMipmap(id);

    glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(
        id, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR
    );

    // Convert alpha-only texture to white + alpha
    if (!rgb) {
        glTextureParameteri(id, GL_TEXTURE_SWIZZLE_R, GL_ONE);
        glTextureParameteri(id, GL_TEXTURE_SWIZZLE_G, GL_ONE);
        glTextureParameteri(id, GL_TEXTURE_SWIZZLE_B, GL_ONE);
        glTextureParameteri(id, GL_TEXTURE_SWIZZLE_A, GL_RED);
    }

    return Texture2D(id);
}

Texture2D Texture2D::from_fn(
    u32 width,
    u32 height,
    std::function<std::array<u8, 4>(u32 x, u32 y)> fn,
    bool nearest
) {
    std::vector<u8> data;
    data.reserve(4 * width * height);

    for (u32 y = 0; y < height; y++) {
        for (u32 x = 0; x < width; x++) {
            auto [r, g, b, a] = fn(x, y);
            data.push_back(r);
            data.push_back(g);
            data.push_back(b);
            data.push_back(a);
        }
    }

    return Texture2D::create(width, height, data.data(), nearest);
}

Texture2D Texture2D::read(std::string path, bool nearest) {
    i32 width, height, channels;
    auto data = stbi_load(path.c_str(), &width, &height, &channels, 4);

    auto result = Texture2D::create(width, height, data, nearest);
    stbi_image_free(data);
    return result;
}

Texture2D Texture2D::read2(std::span<const u8> data, bool nearest) {
    i32 width, height, channels;
    auto data_2 = stbi_load_from_memory(
        data.data(), data.size(), &width, &height, &channels, 4
    );

    auto result = Texture2D::create(width, height, data_2, nearest);
    stbi_image_free(data_2);
    return result;
}

void Texture2D::bind() const { glBindTexture(GL_TEXTURE_2D, id); }

void Texture2D::unbind() { glBindTexture(GL_TEXTURE_2D, 0); }
