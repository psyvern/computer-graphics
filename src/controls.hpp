#pragma once

#include "types.h"
#include <GL/glew.h>
#include <GLFW/glfw3.h>

class Controls {
  public:
    bool start;
    bool pause;
    bool next_frame;

    f32 horizontal;
    f32 vertical;

    float camera_horizontal;
    float camera_vertical;

    bool boost;
    bool jump;
    bool roll;

    i8 scale_change;
    bool scale_reset;

    bool mouse_left;

    bool reset;
    bool exit;

    static Controls read(GLFWwindow* window);
};
