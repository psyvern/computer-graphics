#pragma once

#include "objects.hpp"
#include "types.h"
#include <GL/glew.h>
#include <print>
#include <span>
#include <string>
#include <vector>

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
            std::string log;
            log.reserve(result);
            glGetShaderInfoLog(id, result, NULL, log.data());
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

    static Shader vertex(std::span<const u8> data) {
        return create(GL_VERTEX_SHADER, (char*) data.data(), data.size());
    }

    static Shader fragment(std::string string, size_t length) {
        return create(GL_FRAGMENT_SHADER, string.c_str(), length);
    }

    static Shader fragment(std::span<const u8> data) {
        return create(GL_FRAGMENT_SHADER, (char*) data.data(), data.size());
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

    DELETE_FUNCS(ShaderProgram, glDeleteProgram, "program")
};
