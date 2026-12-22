#include "audio.hpp"
#include "car.hpp"
#include "constants.hpp"

#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <rfl.hpp>
#include <rfl/yaml.hpp>

struct CarConfig {
    rfl::Rename<"CarParams", CarParams> carParams;
};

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

    return std::atan2(
        glm::dot(glm::cross(forward, front), up), glm::dot(forward, front)
    );
}

void Car::move(
    Controls controls,
    const Track& track,
    const std::vector<std::shared_ptr<Obstacle>>& obstacles,
    AudioManager& audio,
    float speed_multiplier = 1.5f
) {
    auto is_turning = controls.horizontal != 0.0f;

    // speed_multiplier defined by difficulty
    auto max_speed = (controls.boost ? params.maxBoostSpeed : params.maxSpeed) *
                     (is_turning ? params.turnSpeedMultiplier : 1) *
                     speed_multiplier;

    wheel_direction = controls.horizontal;

    float yaw = 0;
    float pitch = 0;
    float roll = 0;

    if (controls.vertical && on_floor) {
        sound_counter = std::min(sound_counter + 1, (u32) 60);
    } else {
        if (sound_counter > 0) {
            sound_counter -= 1;
        }
    }

    // Between 0.5 and 1.0
    audio.sources.car.pitch((sound_counter / 60.0f) / 2.0f + 0.5f);
    // Between 0 and 1
    audio.sources.car.gain(sound_counter / 60.0f);

    if (rotation_speed == glm::vec2(0.0f)) {
        if (on_floor)
            yaw -= glm::radians(
                controls.horizontal * params.groundedTurnSpeed *
                controls.vertical
            );
        else {
            if (controls.roll) {
                roll -= params.airborneRollSpeed *
                        glm::radians(controls.horizontal);
            } else {
                yaw -=
                    params.airborneYawSpeed * glm::radians(controls.horizontal);
            }
            pitch -=
                params.airbornePitchSpeed * glm::radians(controls.vertical);
        }
    }

    if (on_floor) {
        auto front = this->orientation * glm::vec3(0.0f, 0.0f, -1.0f);
        auto acceleration = (controls.boost ? params.boostAcceleration
                                            : params.boostAcceleration) *
                            (is_turning ? params.turnSpeedMultiplier : 1);
        speed += controls.vertical * acceleration * front;

        auto speed_magnitude = glm::length(speed);
        if (speed_magnitude > 0.0f) {
            if (speed_magnitude < params.drag) {
                speed = glm::vec3(0.0f);
            } else {
                speed -= params.drag * glm::normalize(speed);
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

            audio.sources.other.stop();
            audio.sources.other.buffer(audio.buffers.jump);
            audio.sources.other.play();
        } else {
            auto right = glm::cross(front, { 0, 1, 0 });

            if (jump_state == 1 && !space_last_pressed) {
                rotation_speed =
                    glm::vec2(-controls.horizontal, -controls.vertical);
                if (rotation_speed != glm::vec2(0.0f)) {
                    jump_state = -params.flipTime;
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
        roll += 2.0f * std::numbers::pi / params.flipTime * rotation_speed.x;
        pitch += 2.0f * std::numbers::pi / params.flipTime * rotation_speed.y;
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

    auto cumulative_position = glm::vec3(0);
    auto cumulative_speed = glm::vec3(0);

    const float carDistance = track.distanceAt(track_cursor);

    for (auto& obstacle : obstacles) {
        // Skip collision checks for obstacles that are too far away
        if (std::abs(obstacle->getTrackDistance() - carDistance) >
            OBSTACLE_COLLISION_RANGE)
            continue;

        auto carPos = position;
        auto carSpeed = speed;
        bool hit = false;

        CarCollisionContext ctx{
            .position = carPos,
            .speed = carSpeed,
            .orientation = orientation,
            .radius = scale.x * CAR_SIZE,
            .collided = hit,
        };
        obstacle->checkAndHandleCollision(ctx);

        if (hit) {
            cumulative_position += carPos - position;
            cumulative_speed += carSpeed - speed;

            audio.sources.other.stop();
            audio.sources.other.buffer(audio.buffers.bumper);
            audio.sources.other.play();
        }
    }

    position += cumulative_position;
    speed += cumulative_speed;

    position += speed;

    auto road = track.find_vertex(this->position, track_cursor);

    if (!falling && road.overshoot > params.edgeTolerance) {
        falling = true;
        fall_frames = 0;
    }

    if (falling) {
        fall_frames++;
        on_floor = false;
        surface_up = road.up;

        const float drop = glm::dot(road.position - position, road.up);
        if (drop > params.fallDepth || fall_frames > params.fallFrames)
            respawn(track);
        return;
    }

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

void Car::respawn(const Track& track) {
    auto [position, orientation] = track.respawn(track_cursor);

    this->position = position;
    this->orientation = orientation;

    speed = glm::vec3(0.0f);
    rotation_speed = glm::vec2(0.0f);
    jump_state = 1;

    on_floor = true;
    falling = false;
    fall_frames = 0;
    surface_up = orientation * glm::vec3(0, 1, 0);
}

void Car::loadParams(const std::string& path) {
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("File " + path + " cannot be opened.");

    auto result = rfl::yaml::read<CarConfig>(file);
    if (!result) {
        throw std::runtime_error(
            "Failed to parse camera parameters from " + path + ": " +
            result.error().what()
        );
    }
    params = result->carParams.get();
}
