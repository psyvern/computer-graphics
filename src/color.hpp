#pragma once

#include "glm/glm.hpp"
#include "types.h"

class Color {
  private:
    glm::vec4 inner;

  public:
    Color(glm::vec4 rgba) : inner(rgba) {};
    Color(u32 argb);

    Color darker(f32 amount);

    operator glm::vec4() const { return inner; }

    static Color White;
    static Color Black;
    static Color Transparent;
};
