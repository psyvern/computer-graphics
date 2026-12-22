#pragma once

#include "audio.hpp"
#include "controls.hpp"
#include "obstacles.h"
#include "track.h"
#include "types.h"

#include <glm/gtc/quaternion.hpp>

struct CarParams {
    float maxSpeed;
    float maxBoostSpeed;
    float groundedTurnSpeed;
    float airborneRollSpeed;
    float airborneYawSpeed;
    float airbornePitchSpeed;
    float turnSpeedMultiplier;
    float acceleration;
    float boostAcceleration;
    float drag;
    float airDrag;
    float flipTime;
    float edgeTolerance;
    float fallDepth;
    int fallFrames;
};

class Car {

  private:
    glm::vec3 position = glm::vec3(0.0f, 0.0f, -7.5f);
    glm::vec3 scale = glm::vec3(0.25f);
    glm::quat orientation = glm::quat();
    glm::vec3 surface_up = glm::vec3(0.0f, 1.0f, 0.0f);

    glm::vec3 speed = glm::vec3(0.0f);
    glm::vec2 rotation_speed = glm::vec2(0.0f);

    bool space_last_pressed = false;
    i32 jump_state = 1;
    float wheel_direction = 0.0f;

    u32 sound_counter = 0;

    bool on_floor = true;

    bool falling = false;
    int fall_frames = 0;

    TrackCursor track_cursor;
    CarParams params;

  public:
    Car() = default;

    const glm::vec3& getPosition() const { return position; }
    const glm::quat& getOrientation() const { return orientation; }
    const glm::vec3& getSurfaceUp() const { return surface_up; }
    const glm::vec3& getSpeed() const { return speed; }
    const glm::vec3& getScale() const { return scale; }

    TrackCursor& getCursor() { return track_cursor; }

    const bool isOnFloor() const { return on_floor; }
    const i32 getJumpState() const { return jump_state; }

    const float getWheelDirection() const { return wheel_direction; }

    void setPosition(const glm::vec3& position) { this->position = position; }
    void setOrientation(const glm::quat& orientation) {
        this->orientation = orientation;
    }
    void setSpeed(const glm::vec3& speed) { this->speed = speed; }

    glm::vec3 front();
    float yaw();
    void move(
        Controls controls,
        const Track& track,
        const std::vector<std::shared_ptr<Obstacle>>& obstacles,
        AudioManager& audio,
        float speed_multiplier
    );
    void respawn(const Track& track);

    void loadParams(const std::string& path);
};
