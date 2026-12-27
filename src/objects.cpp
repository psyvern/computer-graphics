#include "objects.hpp"
#include <print>

VAO VAO::gen() {
    u32 id;
    glGenVertexArrays(1, &id);

    glBindVertexArray(id);
    return VAO(id);
}

void VAO::bind() { glBindVertexArray(id); }

void VAO::enableAttributeArray(u32 index) {
    glEnableVertexArrayAttrib(id, index);
}

VBO VBO::create(std::vector<VBData> attributes) {
    u32 id;
    glGenBuffers(1, &id);
    glBindBuffer(GL_ARRAY_BUFFER, id);

    u64 stride = 0;
    for (auto attribute : attributes) {
        stride += attribute.size();
    }

    u32 index = 0;
    u64 current_stride = 0;
    for (auto attribute : attributes) {
        glVertexAttribPointer(
            index,
            attribute.amount,
            attribute.type,
            attribute.normalized,
            stride,
            (void*) current_stride
        );

        index += 1;
        current_stride += attribute.size();
    }

    return VBO(id, stride);
}

void VBO::bind(u32 type) { glBindBuffer(type, id); }

void VBO::data(u32 size, const void* data, u32 usage) {
    if (size % stride != 0) {
        std::println("{} vs {}", this->stride, size);
    }
    glNamedBufferData(id, size, data, usage);
}
