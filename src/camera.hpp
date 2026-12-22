#pragma once

#include <glm/glm.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <string>

#include "car.hpp"

struct CameraParams {
    float distance;                 /* The distance of the Camera behind the Car when stopped */
    float extraDistanceAtMaxSpeed;  /* Extra distance added when Car is moving at full speed  */
    float height;                   /* Camera's height above the Car */
    float lookAhead;                /* How far in front of the Car the Camera looks */
    float heightAboveTarget;        /* Height offset applied to Camera's lookAt target */
    float speedSmoothing;           /* How quickly the Camera reacts to changes in speed */
    float chaseSpeed;               /* How quickly the Camera follows the Car */
};

class Camera {
    
private:
    glm::vec3 position;
    glm::vec3 rotation;
    glm::vec3 target;
    glm::vec3 up;   
    float smoothedSpeedRatio = 0.5f;

    CameraParams params;

public:

    glm::mat4 viewMatrix() const { return glm::lookAt(position, target, up); };

    void update(const Car& car, const FindVertexResult& road);
    void setRotation(glm::vec3 rot);

    void loadParams(const std::string& path);

    const glm::vec3& getPosition() const { return position; }
};