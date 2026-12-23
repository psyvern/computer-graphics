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
    auto target_orientation = car.isOnFloor()
                                  ? car.track_contact.orientation
                                  : car.track_contact.base_orientation;

    auto a = car.isOnFloor() ? 0.1f : 0.05f;
    orientation = glm::shortMix(orientation, target_orientation, a);

    up = car.track_contact.base_orientation * glm::vec3(0, 1, 0);

    auto o_up = orientation * glm::vec3(0, 1, 0);
    auto o_fwd = orientation * glm::vec3(0, 0, -1);

    auto speed = glm::dot(car.getSpeed(), o_fwd);
    auto targetDistance = glm::clamp(speed / MAX_BOOST_SPEED, -1.0f, 1.0f);

    // smoothedSpeedRatio =
    //     glm::mix(smoothedSpeedRatio, targetSpeedRatio,
    //     params.speedSmoothing);

    distance = glm::mix(distance, targetDistance, 0.2f);

    position =
        car.getPosition() -
        o_fwd * (params.distance + params.extraDistanceAtMaxSpeed * distance) +
        o_up * params.height;

    target = car.getPosition() + o_fwd * params.lookAhead +
             o_up * params.heightAboveTarget;

    // auto trackForward = car.track_contact.orientation * glm::vec3(0, 0, -1);
    // auto track_up = (car.isOnFloor() ? car.track_contact.orientation
    //                                  : car.track_contact.base_orientation) *
    //                 glm::vec3(0, 1, 0);

    // float targetSpeedRatio =
    //     glm::clamp(glm::length(car.getSpeed()) / MAX_BOOST_SPEED,
    //     0.0f, 1.0f);
    // smoothedSpeedRatio =
    //     glm::mix(smoothedSpeedRatio, targetSpeedRatio,
    //     params.speedSmoothing);
    // float currentDistance =
    //     params.distance + params.extraDistanceAtMaxSpeed *
    //     smoothedSpeedRatio;

    // glm::vec3 desiredPosition = car.getPosition() -
    //                             trackForward * currentDistance +
    //                             track_up * params.height;

    // glm::vec3 desiredTarget = car.getPosition() +
    //                           trackForward * params.lookAhead +
    //                           track_up * params.heightAboveTarget;

    // position = glm::mix(position, desiredPosition, params.chaseSpeed);
    // target = glm::mix(target, desiredTarget, params.chaseSpeed);

    // const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    // glm::vec3 referenceUp =
    //     worldUp - trackForward * glm::dot(worldUp, trackForward);

    // if (glm::dot(referenceUp, referenceUp) < 1e-6f) {
    //     const glm::vec3 alternateUp(1.0f, 0.0f, 0.0f);
    //     referenceUp =
    //         alternateUp - trackForward * glm::dot(alternateUp, trackForward);
    // }

    // referenceUp = glm::normalize(referenceUp);
    // glm::vec3 bankedUp =
    //     glm::angleAxis(-car.track_contact.tilt, trackForward) * referenceUp;

    // glm::vec3 viewForward = glm::normalize(target - position);
    // up = bankedUp - viewForward * glm::dot(bankedUp, viewForward);
    // if (glm::dot(up, up) < 1e-6f) {
    //     up = worldUp - viewForward * glm::dot(worldUp, viewForward);
    //     if (glm::dot(up, up) < 1e-6f) {
    //         const glm::vec3 alternateUp(1.0f, 0.0f, 0.0f);
    //         up = alternateUp - viewForward * glm::dot(alternateUp,
    //         viewForward);
    //     }
    // }
    // up = glm::normalize(up);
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
