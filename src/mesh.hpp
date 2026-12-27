#pragma once

#include "objects.hpp"
#include "types.h"
#include <glm/common.hpp>
#include <glm/gtx/component_wise.hpp>
#include <span>
#include <string>
#include <vector>

struct ObjBounds {
    glm::vec3 min = glm::vec3(0);
    glm::vec3 max = glm::vec3(0);

    glm::vec3 size() const { return glm::max(max - min, glm::vec3(1e-5)); }

    glm::vec3 center() const { return 0.5f * (min + max); }

    f32 max_extent() const { return glm::compMax(size()); }
};

class Mesh {
  public:
    std::vector<f32> data;
    std::vector<u32> indices;
    ObjBounds bounds;

    static Mesh read(std::string path);
    static Mesh read(std::span<const u8> data);

    void draw(VBO& vbo) const;
};
