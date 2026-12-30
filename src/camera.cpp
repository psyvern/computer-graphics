#include "camera.hpp"
#include "constants.hpp"

#include <fstream>
#include <stdexcept>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <rfl.hpp>
#include <rfl/yaml.hpp>

struct CameraConfig {
    rfl::Rename<"CameraParams", CameraParams> cameraParams;
};

void Camera::update(const Car& car) {
    auto distance_from_floor =
        glm::clamp(car.track_contact.distance * 2 / params.height, 0.0f, 1.0f);
    auto target_orientation = glm::shortMix(
        car.track_contact.orientation,
        car.track_contact.base_orientation,
        distance_from_floor
    );

    orientation = glm::shortMix(orientation, target_orientation, 0.125f);

    up = car.track_contact.base_orientation * glm::vec3(0, 1, 0);

    auto o_up = orientation * glm::vec3(0, 1, 0);
    auto o_fwd = orientation * glm::vec3(0, 0, -1);

    auto speed = glm::dot(car.getSpeed(), o_fwd);
    auto targetDistance = glm::clamp(speed / MAX_BOOST_SPEED, -1.0f, 1.0f);

    distance = glm::mix(distance, targetDistance, params.chaseSpeed);

    position =
        car.getPosition() -
        o_fwd * (params.distance + params.extraDistanceAtMaxSpeed * distance) +
        o_up * params.height;

    target = car.getPosition() + o_fwd * params.lookAhead +
             o_up * params.heightAboveTarget;
}

void Camera::loadParams(const std::string& path) {
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("File " + path + " cannot be opened.");

    auto result = rfl::yaml::read<CameraConfig>(file);
    if (!result) {
        throw std::runtime_error(
            "Failed to parse camera parameters from " + path + ": " +
            result.error().what()
        );
    }
    params = result->cameraParams.get();
}
