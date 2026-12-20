#include "controls.hpp"
#include <print>
#include <algorithm>

Controls Controls::read(GLFWwindow* window) {
    Controls result;

    result.start = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS) ||
                   (glfwGetKey(window, GLFW_KEY_KP_ENTER) == GLFW_PRESS);
    result.pause = glfwGetKey(window, GLFW_KEY_P);
    result.next_frame = glfwGetKey(window, GLFW_KEY_L);

    result.horizontal =
        glfwGetKey(window, GLFW_KEY_D) - glfwGetKey(window, GLFW_KEY_A);
    result.vertical =
        glfwGetKey(window, GLFW_KEY_W) - glfwGetKey(window, GLFW_KEY_S);

    result.camera_horizontal =
        glfwGetKey(window, GLFW_KEY_LEFT) - glfwGetKey(window, GLFW_KEY_RIGHT);
    result.camera_vertical =
        glfwGetKey(window, GLFW_KEY_UP) - glfwGetKey(window, GLFW_KEY_DOWN);

    result.boost = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT);
    result.jump = glfwGetKey(window, GLFW_KEY_SPACE);
    result.roll = glfwGetKey(window, GLFW_KEY_LEFT_CONTROL);
    result.reset = glfwGetKey(window, GLFW_KEY_R);

    result.scale_change =
        glfwGetKey(window, GLFW_KEY_M) - glfwGetKey(window, GLFW_KEY_N);
    result.scale_reset = glfwGetKey(window, GLFW_KEY_0);

    result.mouse_left =
        glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

    result.exit = glfwGetKey(window, GLFW_KEY_ESCAPE);

    for (int i = 0; i <= GLFW_JOYSTICK_LAST; i++) {
        auto present = glfwJoystickPresent(i);
        if (present) {
            int count;

            auto buttons = glfwGetJoystickButtons(i, &count);
            for (int j = 0; j < count; j++) {
                std::println("button {} = {}", j, buttons[j]);
            }

            auto axes = glfwGetJoystickAxes(i, &count);
            for (int j = 0; j < count; j++) {
                std::println("axis {} = {}", j, axes[j]);
            }

            result.jump = buttons[0];
            result.boost = buttons[1];

            result.horizontal = std::clamp(axes[0] * 2.0f, -1.0f, 1.0f);
            result.vertical = std::clamp(-axes[1] * 2.0f, -1.0f, 1.0f);
        }
    }

    return result;
}
