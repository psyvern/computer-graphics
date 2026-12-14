#include "camera.hpp"
#include "constants.hpp"

#include <fstream>
#include <stdexcept>

#include <glm/gtc/quaternion.hpp>
#include <rfl.hpp>
#include <rfl/yaml.hpp>

struct CameraConfig {
    rfl::Rename<"CameraParams", CameraParams> cameraParams;
};


void Camera::setRotation(glm::vec3 rot) {
    const float PI = glm::pi<float>();
    const float TWO_PI = 2.0f * PI;
    const float HALF_PI = PI / 2.0f;

    rotation.x = glm::clamp(rot.x, -HALF_PI, HALF_PI);
    rotation.y = std::remainder(rot.y, TWO_PI);
    rotation.z = 0.0f;        
}

void Camera::update(const Car& car, const FindVertexResult& road) {
    const glm::vec3& trackForward = road.forward;
    float targetSpeedRatio = glm::clamp(
        glm::length(car.getSpeed()) / MAX_BOOST_SPEED, 0.0f, 1.0f
    );
    smoothedSpeedRatio = glm::mix(smoothedSpeedRatio, targetSpeedRatio, params.speedSmoothing);
    float currentDistance = params.distance + params.extraDistanceAtMaxSpeed * smoothedSpeedRatio;

    glm::vec3 desiredPosition =
        car.getPosition() - trackForward * currentDistance +
        road.up * params.height;
        
    glm::vec3 desiredTarget =
        car.getPosition() + trackForward * params.lookAhead +
        road.up * params.heightAboveTarget;

    position = glm::mix(position, desiredPosition, params.chaseSpeed);
    target = glm::mix(target, desiredTarget, params.chaseSpeed);

    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    glm::vec3 referenceUp = worldUp - trackForward * glm::dot(worldUp, trackForward);

    if (glm::dot(referenceUp, referenceUp) < 1e-6f) {
        const glm::vec3 alternateUp(1.0f, 0.0f, 0.0f);
        referenceUp = alternateUp - trackForward * glm::dot(alternateUp, trackForward);
    }

    referenceUp = glm::normalize(referenceUp);
    glm::vec3 bankedUp = glm::angleAxis(-road.tilt, trackForward) * referenceUp;

    glm::vec3 viewForward = glm::normalize(target - position);
    up = bankedUp - viewForward * glm::dot(bankedUp, viewForward);
    if (glm::dot(up, up) < 1e-6f) {
        up = worldUp - viewForward * glm::dot(worldUp, viewForward);
        if (glm::dot(up, up) < 1e-6f) {
            const glm::vec3 alternateUp(1.0f, 0.0f, 0.0f);
            up = alternateUp - viewForward * glm::dot(alternateUp, viewForward);
        }
    }
    up = glm::normalize(up);
}

void Camera::loadParams(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("File " + path + " cannot be opened.");

    auto result = rfl::yaml::read<CameraConfig>(file);
    if (!result) {
        throw std::runtime_error(
            "Failed to parse camera parameters from " + path + ": " +
            result.error().what()
        );
    }
    params = result->cameraParams.get();
}