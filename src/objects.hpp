#pragma once

#include "path_utils.hpp"
#include "types.h"

#include <array>
#include <functional>
#include <GL/glew.h>
#include <glm/common.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <print>
#include <vector>
#include <functional>
#include <print>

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

class Shader {
  public:
    static Shader create(i32 type, const char* string, size_t length) {
        u32 id = glCreateShader(type);
        GLint source_length = static_cast<GLint>(length);

        glShaderSource(id, 1, &string, &source_length);
        glCompileShader(id);

        i32 result;
        glGetShaderiv(id, GL_COMPILE_STATUS, &result);

        if (!result) {
            glGetShaderiv(id, GL_INFO_LOG_LENGTH, &result);
            char* log = (char*) malloc(result);
            glGetShaderInfoLog(id, result, NULL, log);
            std::print("\033[1;91mError in shader\033[0m: {}", log);

            return 0;
        }

        return Shader(id);
    }

    static Shader vertex(std::string string) {
        return create(GL_VERTEX_SHADER, string.c_str(), string.length());
    }

    static Shader vertex(std::string string, size_t length) {
        return create(GL_VERTEX_SHADER, string.c_str(), length);
    }

    static Shader fragment(std::string string, size_t length) {
        return create(GL_FRAGMENT_SHADER, string.c_str(), length);
    }

    DELETE_FUNCS(Shader, glDeleteShader, "shader")
};

class ShaderProgram {
  public:
    static ShaderProgram create(std::vector<Shader*> shaders) {
        auto id = glCreateProgram();
        for (auto shader : shaders) {
            glAttachShader(id, shader->id);
        }

        glLinkProgram(id);
        return ShaderProgram(id);
    }

    void use() { glUseProgram(id); }

    void uniform(const char* name, int data) {
        u32 location = glGetUniformLocation(id, name);
        glProgramUniform1i(id, location, data);
    }

    void uniform(const char* name, float data) {
        u32 location = glGetUniformLocation(id, name);
        glProgramUniform1f(id, location, data);
    }

    void uniform(const char* name, glm::vec3 data) {
        u32 location = glGetUniformLocation(id, name);
        glProgramUniform3f(id, location, data.x, data.y, data.z);
    }

    void uniform(const char* name, glm::vec4 data) {
        u32 location = glGetUniformLocation(id, name);
        glProgramUniform4f(id, location, data.x, data.y, data.z, data.w);
    }

    void uniform(const char* name, glm::mat3 data, bool transpose = false) {
        u32 location = glGetUniformLocation(id, name);
        glProgramUniformMatrix3fv(
            id, location, 1, transpose, glm::value_ptr(data)
        );
    }

    void uniform(const char* name, glm::mat4 data, bool transpose = false) {
        u32 location = glGetUniformLocation(id, name);
        glProgramUniformMatrix4fv(
            id, location, 1, transpose, glm::value_ptr(data)
        );
    }

    static ShaderProgram loadProgram(const char* vs, const char* fs) {
        std::string v = path_utils::loadTextFile(path_utils::assetPath(vs));
        std::string f = path_utils::loadTextFile(path_utils::assetPath(fs));

        auto vertex = Shader::vertex(v.c_str(), v.size());
        auto fragment = Shader::fragment(f.c_str(), f.size());
        return ShaderProgram::create({ &vertex, &fragment });
    }

    DELETE_FUNCS(ShaderProgram, glDeleteProgram, "program")
};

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

    void bind();

    static void unbind();

    DELETE_FUNCS_2(Texture2D, glDeleteTextures, "texture")
};
