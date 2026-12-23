#pragma once

#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <string>

#include "car.hpp"

struct CameraParams {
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

class Camera {

  private:
    glm::vec3 position;
    glm::vec3 rotation;
    glm::vec3 target;
    glm::vec3 up;
    glm::quat orientation;
    f32 distance;

    float smoothedSpeedRatio = 0.5f;

    CameraParams params;

  public:
    glm::mat4 viewMatrix() const { return glm::lookAt(position, target, up); };

    void update(const Car& car);

    void loadParams(const std::string& path);

    const glm::vec3& getPosition() const { return position; }
};
