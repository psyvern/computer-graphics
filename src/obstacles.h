#pragma once

#include "collision.hpp"
#include "track.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <random>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Forward declarations for rendering types defined in main.cpp
class ShaderProgram;
class Mesh;
class VBO;
class Texture2D;

struct CarCollisionContext {
    glm::vec3& position;
    glm::vec3& speed;
    glm::quat orientation;
    float radius;
    bool& collided;
};

class Obstacle {
public:
    virtual ~Obstacle() = default;

    bool checkAndHandleCollision(CarCollisionContext& ctx) {
        CollisionEntity target{
            ctx.position,
            ctx.speed,
            ctx.orientation,
            ctx.radius,
        };

        auto hit = collider_->collide(target);
        lastCollision_ = hit.has_value();
        ctx.collided = lastCollision_;

        if (!hit.has_value()) {
            return false;
        }

        onCollision(*hit, ctx);
        return true;
    }

    bool hasCollided() const { return lastCollision_; }

    virtual void draw(
        ShaderProgram& shader,
        const glm::mat4& vp,
        Mesh& sphereMesh,
        Mesh& cubeMesh,
        VBO& vbo,
        Texture2D& activeTexture
    ) const = 0;

protected:
    explicit Obstacle(std::shared_ptr<Collider> collider)
        : collider_(std::move(collider)) {}

    // Defined separately by each obstacle type
    virtual void onCollision(const Collision& hit, CarCollisionContext& ctx) = 0;

    std::shared_ptr<Collider> collider_;
    bool lastCollision_ = false;
};

class BouncySphereObstacle final : public Obstacle {
public:
    BouncySphereObstacle(
        const glm::vec3& position,
        float radius,
        float restitution,
        float bounceBoost = 1.25f
    )
        : Obstacle(std::make_shared<Sphere>(position, radius, restitution)),
          position_(position),
          radius_(radius),
          restitution_(restitution),
          bounceBoost_(bounceBoost) {}

    void draw(
        ShaderProgram& shader,
        const glm::mat4& vp,
        Mesh& sphereMesh,
        Mesh& /*cubeMesh*/,
        VBO& vbo,
        Texture2D& activeTexture
    ) const override {
        activeTexture.bind();
        Transform transform{
            .position = position_,
            .scale = glm::vec3(radius_),
        };
        shader.uniform("MVP", vp * transform.matrix());
        sphereMesh.draw(vbo);
    }

protected:
    void onCollision(const Collision& hit, CarCollisionContext& ctx) override {
        ctx.position += hit.position;
        ctx.speed = (ctx.speed + hit.speed) * bounceBoost_;
    }

private:
    glm::vec3 position_;
    float radius_;
    float restitution_;
    float bounceBoost_;
};

class BarrierBoxObstacle final : public Obstacle {
public:
    BarrierBoxObstacle(
        const glm::vec3& position,
        const glm::vec3& size,
        const glm::quat& orientation,
        float restitution,
        float speedDamping = 0.7f
    )
        : Obstacle(std::make_shared<Box>(position, size, orientation, restitution)),
          position_(position),
          size_(size),
          orientation_(orientation),
          restitution_(restitution),
          speedDamping_(speedDamping) {}

    void draw(
        ShaderProgram& shader,
        const glm::mat4& vp,
        Mesh& /*sphereMesh*/,
        Mesh& cubeMesh,
        VBO& vbo,
        Texture2D& activeTexture
    ) const override {
        activeTexture.bind();
        Transform transform{
            .position = position_,
            .scale = size_ * 0.5f,
            .rotation = orientation_,
        };
        shader.uniform("MVP", vp * transform.matrix());
        cubeMesh.draw(vbo);
    }

protected:
    void onCollision(const Collision& hit, CarCollisionContext& ctx) override {
        ctx.position += hit.position;
        ctx.speed = (ctx.speed + hit.speed) * speedDamping_;
    }

private:
    glm::vec3 position_;
    glm::vec3 size_;
    glm::quat orientation_;
    float restitution_;
    float speedDamping_;
};

struct ObstacleBlueprint {
    float weight = 1.0f;
    float heightOffset = 0.0f;
    std::function<std::shared_ptr<Obstacle>(
        const glm::vec3& worldPos,
        const glm::quat& worldRot
    )> create;
};

class SegmentObstacleSpawner {
public:
    SegmentObstacleSpawner(
        std::vector<ObstacleBlueprint> blueprints,
        float spacing,
        float halfWidth,
        float edgeMargin = 0.5f,
        float gaussianSigmaRatio = 0.35f,
        float jitterRatio = 0.0f // 0.0f = strictement régulier, ex. 0.15f = léger jitter
    )
        : blueprints_(std::move(blueprints)),
          spacing_(std::max(0.1f, spacing)),
          halfWidth_(halfWidth),
          edgeMargin_(edgeMargin),
          gaussianSigmaRatio_(gaussianSigmaRatio),
          jitterRatio_(std::clamp(jitterRatio, 0.0f, 0.45f)) {}

    void spawnForSegment(
        const PlacedSegment& placedSegment,
        const TrackProfile& profile,
        std::vector<std::shared_ptr<Obstacle>>& outObstacles
    ) {
        const auto& nodes = placedSegment.segment->getNodes();
        if (nodes.size() < 2 || blueprints_.empty()) {
            return;
        }

        const float totalLength = nodes.back().distance;
        if (totalLength <= 0.0f) {
            return;
        }

        const float segmentStartGlobal = placedSegment.distanceFromStart;
        const float segmentEndGlobal = segmentStartGlobal + totalLength;

        // Petite marge pour ne pas coller exactement au bord d'un segment
        const float minGlobal = segmentStartGlobal + std::min(totalLength * 0.05f, spacing_ * 0.5f);
        const float maxGlobal = segmentEndGlobal - std::min(totalLength * 0.05f, spacing_ * 0.5f);

        if (nextGlobalDistance_ < minGlobal) {
            const float offsetFromMin = minGlobal - nextGlobalDistance_;
            const float stepsToSkip = std::ceil(offsetFromMin / spacing_);
            nextGlobalDistance_ += stepsToSkip * spacing_;
        }

        const float sigma = std::max(0.05f, halfWidth_ * gaussianSigmaRatio_);
        std::normal_distribution<float> lateralGaussianDist(0.0f, sigma);

        std::vector<float> weights;
        weights.reserve(blueprints_.size());
        for (const auto& bp : blueprints_) {
            weights.push_back(bp.weight);
        }
        std::discrete_distribution<size_t> blueprintDist(weights.begin(), weights.end());

        std::uniform_real_distribution<float> jitterDist(-spacing_ * jitterRatio_, spacing_ * jitterRatio_);

        const float maxLateral = std::max(0.1f, halfWidth_ - edgeMargin_) * 0.95;

        while (nextGlobalDistance_ <= maxGlobal) {
            float candidateGlobal = nextGlobalDistance_ + (jitterRatio_ > 0.0f ? jitterDist(rng_) : 0.0f);
            candidateGlobal = std::clamp(candidateGlobal, segmentStartGlobal, segmentEndGlobal);

            const float localDist = candidateGlobal - segmentStartGlobal;
            const TrackNode sampledLocal = interpolateNodeAtDistance(nodes, localDist);
            const TrackNode worldNode = placedSegment.nodeToWorld(sampledLocal);

            const float lateralOffset = std::clamp(
                lateralGaussianDist(rng_),
                -maxLateral,
                maxLateral
            );
            const float profileHeight = sampleProfileY(profile, lateralOffset);

            const auto& bp = blueprints_[blueprintDist(rng_)];
            const glm::vec3 spawnPos = worldNode.position
                                   + worldNode.right * lateralOffset
                                   + worldNode.tiltedUp * (profileHeight + bp.heightOffset);

            const glm::mat3 basis(worldNode.right, worldNode.tiltedUp, worldNode.forward);
            const glm::quat spawnRot = glm::quat_cast(basis);

            outObstacles.push_back(bp.create(spawnPos, spawnRot));

            nextGlobalDistance_ += spacing_;
        }
    }

    void reset() {
        nextGlobalDistance_ = 0.0f;
    }

private:
    // Gardez interpolateNodeAtDistance et sampleProfileY identiques à la version précédente
    static TrackNode interpolateNodeAtDistance(
        const std::vector<TrackNode>& nodes,
        float distance
    ) {
        if (distance <= nodes.front().distance) {
            return nodes.front();
        }
        if (distance >= nodes.back().distance) {
            return nodes.back();
        }

        for (size_t i = 0; i + 1 < nodes.size(); ++i) {
            const float d0 = nodes[i].distance;
            const float d1 = nodes[i + 1].distance;
            if (d0 <= distance && distance <= d1) {
                const float span = d1 - d0;
                const float alpha = (span > 1e-6f) ? (distance - d0) / span : 0.0f;

                TrackNode result = nodes[i];
                result.position = glm::mix(nodes[i].position, nodes[i + 1].position, alpha);
                result.forward = glm::normalize(glm::mix(nodes[i].forward, nodes[i + 1].forward, alpha));
                result.tiltedUp = glm::normalize(glm::mix(nodes[i].tiltedUp, nodes[i + 1].tiltedUp, alpha));
                result.right = glm::normalize(glm::cross(result.forward, result.tiltedUp));
                result.distance = distance;
                return result;
            }
        }

        return nodes.back();
    }

    static float sampleProfileY(const TrackProfile& profile, float x) {
        const auto& points = profile.getPoints();
        if (points.empty()) {
            return 0.0f;
        }

        for (size_t i = 0; i + 1 < points.size(); ++i) {
            const float x0 = points[i].position.x;
            const float x1 = points[i + 1].position.x;
            if ((x0 <= x && x <= x1) || (x1 <= x && x <= x0)) {
                const float dx = x1 - x0;
                const float t = (std::abs(dx) > 1e-6f) ? (x - x0) / dx : 0.0f;
                return glm::mix(points[i].position.y, points[i + 1].position.y, t);
            }
        }

        return points.front().position.y;
    }

    std::vector<ObstacleBlueprint> blueprints_;
    float spacing_;
    float halfWidth_;
    float edgeMargin_;
    float gaussianSigmaRatio_;
    float jitterRatio_;
    float nextGlobalDistance_ = 0.0f;
    std::mt19937 rng_{std::random_device{}()};
};
