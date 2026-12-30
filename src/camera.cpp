#include "camera.hpp"
#include "constants.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

void Camera::update(const Car& car) {
    auto distance_from_floor =
        glm::clamp(car.track_contact.distance * 2 / config.height, 0.0f, 1.0f);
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

    distance = glm::mix(distance, targetDistance, config.chaseSpeed);

    position =
        car.getPosition() -
        o_fwd * (config.distance + config.extraDistanceAtMaxSpeed * distance) +
        o_up * config.height;

    target = car.getPosition() + o_fwd * config.lookAhead +
             o_up * config.heightAboveTarget;
}
