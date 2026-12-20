#pragma once

#include "objects.hpp"
#include "types.h"
#include <string>
#include <vector>

class Mesh {
  public:
    std::vector<f32> data;
    std::vector<u32> indices;

    static Mesh read(std::string path);

    void draw(VBO& vbo) const;
};
