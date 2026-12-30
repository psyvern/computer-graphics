#pragma once

#include "types.h"

#include <GL/glew.h>
#include <array>
#include <glm/common.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <utility>
#include <vector>

#define DELETE_FUNCS(name, function, friendly)                                 \
  private:                                                                     \
    name(u32 id) { this->id = id; }                                            \
                                                                               \
  public:                                                                      \
    u32 id;                                                                    \
                                                                               \
    static name empty() { return name(0); }                                    \
                                                                               \
    ~name() {                                                                  \
        if (id != 0) {                                                         \
            function(id);                                                      \
            /* std::println("Deleted {}: {}", friendly, id); */                \
        }                                                                      \
    }                                                                          \
                                                                               \
    name& operator=(name&& other) {                                            \
        if (this != &other) {                                                  \
            this->id = other.id;                                               \
            other.id = 0;                                                      \
        }                                                                      \
                                                                               \
        return *this;                                                          \
    }

#define DELETE_FUNCS_2(name, function, friendly)                               \
  private:                                                                     \
    name(u32 id) { this->id = id; }                                            \
                                                                               \
  public:                                                                      \
    u32 id;                                                                    \
                                                                               \
    static name empty() { return name(0); }                                    \
                                                                               \
    ~name() {                                                                  \
        if (id != 0) {                                                         \
            function(1, &id);                                                  \
            /* std::println("Deleted {}: {}", friendly, id); */                \
        }                                                                      \
    }                                                                          \
                                                                               \
    name(name&& other) : id(std::exchange(other.id, 0)) {}                     \
                                                                               \
    name& operator=(name&& other) {                                            \
        if (this != &other) {                                                  \
            this->id = other.id;                                               \
            other.id = 0;                                                      \
        }                                                                      \
                                                                               \
        return *this;                                                          \
    }

class VAO {
  public:
    static VAO gen();

    void bind();

    void enableAttributeArray(u32 index);

    DELETE_FUNCS_2(VAO, glDeleteVertexArrays, "VAO")
};

class VBData {
  public:
    u32 type;
    u32 amount;
    bool normalized;

    u64 size() {
        return amount * (type == GL_FLOAT ? sizeof(f32) : sizeof(u32));
    }
};

class VBO {
  public:
    static VBO create(std::vector<VBData> attributes);

    void bind(u32 type);

    void data(u32 size, const void* data, u32 usage);

    template <typename T> void data(const std::vector<T>& data, u32 usage) {
        this->data(sizeof(T) * data.size(), data.data(), usage);
    }

    template <typename T, std::size_t N>
    void data(const std::array<T, N>& data, u32 usage) {
        this->data(sizeof(T) * N, data.data(), usage);
    }

  private:
    VBO(u32 id, u64 stride) : id(id), stride(stride) {}

  public:
    u32 id;
    u64 stride;

    static VBO empty() { return VBO(0, 0); }

    ~VBO() {
        if (id != 0) {
            glDeleteBuffers(1, &id);
            /* std::println("Deleted {}: {}", "buffer", id); */
        }
    }

    VBO& operator=(VBO&& other) {
        if (this != &other) {
            this->id = other.id;
            this->stride = other.stride;
            other.id = 0;
            other.stride = 0;
        }

        return *this;
    }
};
