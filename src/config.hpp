#pragma once

#include "rfl/yaml/read.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace config {
    struct Camera {
        /// The distance of the Camera behind the Car when stopped
        float distance;
        /// Extra distance added when Car is moving at full speed
        float extraDistanceAtMaxSpeed;
        /// Camera's height above the Car
        float height;
        /// How far in front of the Car the Camera looks
        float lookAhead;
        /// Height offset applied to Camera's lookAt target
        float heightAboveTarget;
        /// How quickly the Camera reacts to changes in speed
        float speedSmoothing;
        /// How quickly the Camera follows the Car
        float chaseSpeed;
    };

    struct Car {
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

    struct Config {
        Camera camera;
        Car car;

        static Config load(std::filesystem::path path) {
            std::ifstream file(path);
            if (!file)
                throw std::runtime_error(
                    std::format("File {} cannot be opened.", path)
                );

            auto result = rfl::yaml::read<Config>(file);
            if (!result) {
                throw std::runtime_error(
                    std::format(
                        "Failed to parse config from {}: {}",
                        path,
                        result.error().what()
                    )
                );
            }

            return *result;
        }
    };
};
