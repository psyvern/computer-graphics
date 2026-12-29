#include "audio.hpp"
#include "car.hpp"
#include "constants.hpp"
#include "glm_ext.hpp"

#include <algorithm>
#include <cmath>
#include <glm/ext/quaternion_common.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/projection.hpp>
#include <numbers>
#include <rfl.hpp>
#include <rfl/yaml.hpp>

using glm::vec3;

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

    if (on_floor && slide_time > 0) {
        slide_time -= 1;
        controls.vertical = 0;
    }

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

    if (rotation_speed == glm::vec2(0)) {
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
        auto front = orientation * vec3(0, 0, -1);
        auto acceleration = (controls.boost ? params.boostAcceleration
                                            : params.boostAcceleration) *
                            (is_turning ? params.turnSpeedMultiplier : 1);
        speed += controls.vertical * acceleration * front;

        auto speed_magnitude = glm::length(speed);
        if (speed_magnitude > 0.0f) {
            if (speed_magnitude < params.drag) {
                speed = vec3(0);
            } else {
                speed -= params.drag * glm::normalize(speed);
            }
        }

        // This is already horizontal, since we're on the floor
        if (glm::length(speed) > max_speed) {
            speed = glm::normalize(speed) * max_speed;
        }
    }

    if (controls.jump && !space_last_pressed) {
        if (on_floor) {
            speed += orientation * vec3(0, 1, 0) * 0.25f;
            on_floor = false;

            audio.sources.other.play(audio.sounds.jump);
        } else if (jump_state == 1) {
            rotation_speed =
                glm::vec2(-controls.horizontal, -controls.vertical);
            if (rotation_speed != glm::vec2(0)) {
                auto up = track_contact.base_orientation * vec3(0, 1, 0);

                auto forward = orientation * vec3(0, 0, -1);
                auto dot = glm::dot(forward, up);

                if (dot < -0.75) {
                    // Car is pointing mostly down, use top of car
                    forward = orientation * vec3(0, 1, 0);
                    dot = glm::dot(forward, up);
                } else if (dot > 0.75) {
                    // Car is pointing mostly up, use bottom of car
                    forward = orientation * vec3(0, -1, 0);
                    dot = glm::dot(forward, up);
                }

                forward -= dot * up;
                forward = glm::normalize(forward);

                auto right = glm::cross(forward, up);

                jump_state = -params.flipTime;
                rotation_speed = glm::normalize(rotation_speed);
                speed = forward * (controls.vertical * 0.3f) +
                        right * (controls.horizontal * 0.3f);
            } else {
                auto up = orientation * vec3(0, 1, 0);
                speed = up * 0.25f;
            }

            audio.sources.other.play(audio.sounds.jump, 0.75);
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
        if (!on_floor) {
            speed -= track_contact.base_orientation * vec3(0, 1, 0) * 0.01f;
        }
    }

    orientation = offsetOrientation(orientation, vec3(0, 1, 0), yaw);
    orientation = offsetOrientation(orientation, vec3(1, 0, 0), pitch);
    orientation = offsetOrientation(orientation, vec3(0, 0, 1), roll);

    auto cumulative_position = vec3(0);
    auto cumulative_speed = vec3(0);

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

            slide_time = 20 * glm::length(speed) / max_speed;
            slide_time = std::max(slide_time, static_cast<u32>(20));

            if (audio.sources.other.state() != AudioSourceState::PLAYING) {
                audio.sources.other.play(obstacle->get_sound(audio.sounds));
            }
        }
    }

    position += cumulative_position;
    speed += cumulative_speed;

    position += speed;

    auto prev_distance = track_contact.distance;
    track_contact = track.locate(this->position, track_cursor);

    bool inHole = false;
    const auto& holes = track.getHolesAroundCursor(track_cursor);

    if (holes.size() != 0) {
        const PlacedSegment& seg = track.getSegment(track_cursor.segment);
        const auto& nodes = seg.segment->getNodes();
        const float dist = seg.distanceFromStart + glm::mix(
            nodes[track_cursor.node].distance,
            nodes[track_cursor.node + 1].distance,
            track_contact.lambda
        );
        
        for (int i = 0; i < holes.size() && !inHole; i++) {
            const TrackHole& h = holes.at(i);
            inHole |= glm::length(glm::vec2(
                track_contact.s() - h.u,
                dist - h.distance
            )) < h.radius;
        }
    }

    auto prev_on_floor = on_floor;
    on_floor = !inHole && (on_floor && track_contact.overshoot <= params.edgeTolerance) ||
               (track_contact.overshoot <= 0 &&
                   track_contact.distance < 1e-3f && prev_distance >= 0);

    if (!prev_on_floor && on_floor) {
        audio.sources.other.play(audio.sounds.land);
    }

    if (!on_floor) {
        auto drop = glm::dot(
            track_contact.position - position,
            track_contact.orientation * vec3(0, 1, 0)
        );

        if (drop > params.fallDepth) {
            respawn(track, obstacles);
            return;
        }
    }

    if (on_floor) {
        auto forward = orientation * vec3(0, 0, -1);
        auto left =
            glm::cross(track_contact.orientation * vec3(0, 1, 0), forward);
        forward = glm::cross(left, track_contact.orientation * vec3(0, 1, 0));

        position = track_contact.position;
        orientation =
            glm::quatLookAt(forward, track_contact.orientation * vec3(0, 1, 0));

        auto up = track_contact.orientation * vec3(0, 1, 0);
        auto perpendicular = glm::dot(this->speed, up);
        speed -= perpendicular * up;

        rotation_speed = glm::vec2(0);
        jump_state = 1;
    }
}

void Car::respawn(const Track& track, const std::vector<std::shared_ptr<Obstacle>>& obstacles) {
    int penalty = 10;
    int maxIterations = 10, i = 0;
    bool valid;

    glm::vec3 position;
    glm::quat orientation;

    do {
        valid = true;
        auto [p, o] = track.respawn(track_cursor, penalty);
        position = p;
        orientation = o;
        for (auto& obstacle : obstacles) {
            if (std::abs(obstacle->getTrackDistance() - track.distanceAt(track_cursor)) < 2.0f) {
                penalty = 1;
                valid = false;
            }
        }

        bool inHole = false;
        const auto& holes = track.getHolesAroundCursor(track_cursor);
        if (holes.size() != 0) {
            const PlacedSegment& seg = track.getSegment(track_cursor.segment);
            const auto& nodes = seg.segment->getNodes();
            const float dist = seg.distanceFromStart + glm::mix(
                nodes[track_cursor.node].distance,
                nodes[track_cursor.node + 1].distance,
                track_contact.lambda
            );
            
            for (int i = 0; i < holes.size() && !inHole; i++) {
                const TrackHole& h = holes.at(i);
                inHole |= glm::length(glm::vec2(
                    track_contact.s() - h.u,
                    dist - h.distance
                )) < h.radius;
            }
        }

    } while(!valid && i++ < maxIterations);

    this->position = position;
    this->orientation = orientation;

    speed = glm::vec3(0.0f);
    rotation_speed = glm::vec2(0.0f);
    jump_state = 1;

    on_floor = true;
    falling = false;
    fall_frames = 0;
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
