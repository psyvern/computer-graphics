#include "car.hpp"
#include "constants.hpp"

#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

glm::quat offsetOrientation(
    glm::quat orientation,
    glm::vec3 axis,
    float angle,
    bool relative = true
) {
    axis = glm::normalize(axis) * glm::sin(angle / 2);

    auto offset = glm::quat(glm::cos(angle / 2), axis);

    if (relative) {
        orientation = orientation * offset;
    } else {
        orientation = offset * orientation;
    }

    return glm::normalize(orientation);
}

glm::vec3 Car::front() {
    auto front = orientation * glm::vec3(0.0f, 0.0f, -1.0f);
    front.y = 0;
    return glm::normalize(front);
}

float Car::yaw() {
    auto front = this->front();
    auto forward = glm::vec3(0.0f, 0.0f, -1.0f);
    auto up = glm::vec3(0.0f, 1.0f, 0.0f);

    return std::atan2(glm::dot(glm::cross(forward, front), up), glm::dot(forward, front));
}

void Car::move(
    Controls controls,
    const Track& track,
    float speed_multiplier = 1.5f
) {
    auto is_turning = controls.horizontal != 0.0f;

    // speed_multiplier defined by difficulty
    auto max_speed = (controls.boost ? MAX_BOOST_SPEED : MAX_SPEED) *
                        (is_turning ? TURN_SPEED_MULTIPLIER : 1) *
                        speed_multiplier;

    if (on_floor) {
        wheel_direction = controls.horizontal;
    } else {
        wheel_direction = 0;
    }

    float yaw = 0;
    float pitch = 0;
    float roll = 0;

    if (rotation_speed == glm::vec2(0.0f)) {
        if (on_floor)
            yaw -= glm::radians(
                controls.horizontal * 2.0f * controls.vertical
            );
        else {
            if (controls.boost) {
                roll -= 3 * glm::radians(controls.horizontal);
            } else {
                yaw -= 3 * glm::radians(controls.horizontal);
            }
            pitch -= 3 * glm::radians(controls.vertical);
        }
    }

    if (on_floor) {
        auto front = this->orientation * glm::vec3(0.0f, 0.0f, -1.0f);
        auto acceleration =
            (controls.boost ? BOOST_ACCELERATION : ACCELERATION) *
            (is_turning ? TURN_SPEED_MULTIPLIER : 1);
        speed += controls.vertical * acceleration * front;

        auto speed_magnitude = glm::length(speed);
        if (speed_magnitude > 0.0f) {
            if (speed_magnitude < DRAG) {
                speed = glm::vec3(0.0f);
            } else {
                speed -= DRAG * glm::normalize(speed);
            }
        }

        // This is already horizontal, since we're on the floor
        if (glm::length(speed) > max_speed) {
            speed = glm::normalize(speed) * max_speed;
        }
    }

    auto front = this->front();

    if (controls.jump) {
        if (on_floor && !space_last_pressed) {
            speed += this->orientation * glm::vec3(0.0f, 1.0f, 0.0f) * 0.25f;
            on_floor = false;
        } else {
            auto right = glm::cross(front, { 0, 1, 0 });

            if (jump_state == 1 && !space_last_pressed) {
                rotation_speed =
                    glm::vec2(-controls.horizontal, -controls.vertical);
                if (rotation_speed != glm::vec2(0.0f)) {
                    jump_state = -FLIP_TIME;
                    rotation_speed = glm::normalize(rotation_speed);
                    speed = front * (controls.vertical * 0.3f) +
                            right * (controls.horizontal * 0.3f);
                } else {
                    auto up = orientation * glm::vec3(0.0f, 1.0f, 0.0f);
                    speed = up * 0.25f;
                }
            }
        }
    }

    space_last_pressed = controls.jump;

    if (jump_state < 0) {
        roll += 2.0f * std::numbers::pi / FLIP_TIME * rotation_speed.x;
        pitch += 2.0f * std::numbers::pi / FLIP_TIME * rotation_speed.y;
        jump_state += 1;

        if (jump_state == 0)
            rotation_speed = glm::vec2(0);
    } else {
        if (!on_floor)
            speed -= surface_up * 0.01f;
    }

    orientation = offsetOrientation(orientation, glm::vec3(0, 1, 0), yaw);
    orientation = offsetOrientation(orientation, glm::vec3(1, 0, 0), pitch);
    orientation = offsetOrientation(orientation, glm::vec3(0, 0, 1), roll);

    position += speed;

    auto road = track.find_vertex(this->position, track_cursor);
    surface_up = road.up;

    on_floor = on_floor || road.distance < 1e-3f;

    if (on_floor) {
        auto forward = this->orientation * glm::vec3(0, 0, -1);
        auto left = glm::cross(road.up, forward);
        forward = glm::cross(left, road.up);

        this->position = road.position;
        this->orientation = glm::quatLookAt(forward, road.up);
        // this->speed = vec3(0);
        rotation_speed = glm::vec2(0);
        jump_state = 1;
    }
}