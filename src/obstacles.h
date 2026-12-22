#pragma once

#include "collision.hpp"
#include "mesh.hpp"
#include "path_utils.hpp"
#include "track.h"
#include "transform.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

struct CarCollisionContext {
    glm::vec3& position;
    glm::vec3& speed;
    glm::quat orientation;
    float radius;
    bool& collided;
};

struct ObjBounds {
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
    bool valid = false;

    glm::vec3 size() const {
        if (!valid) {
            return glm::vec3(1.0f);
        }
        glm::vec3 d = max - min;
        return glm::vec3(
            std::max(d.x, 1e-5f),
            std::max(d.y, 1e-5f),
            std::max(d.z, 1e-5f)
        );
    }

    glm::vec3 center() const {
        return valid ? (0.5f * (min + max)) : glm::vec3(0.0f);
    }

    float maxExtent() const {
        const glm::vec3 s = size();
        return std::max({s.x, s.y, s.z});
    }
};

struct ObstacleAssetSpec {
    std::string objPath;
    std::string pngPath;
    bool flipPngY = true;
};

inline ObjBounds parseObjBounds(const std::string& resolvedObjPath) {
    ObjBounds bounds;
    std::ifstream file(resolvedObjPath);
    if (!file.is_open()) {
        return bounds;
    }

    glm::vec3 minV(std::numeric_limits<float>::max());
    glm::vec3 maxV(std::numeric_limits<float>::lowest());
    bool foundVertex = false;

    std::string line;
    while (std::getline(file, line)) {
        // Ignore les lignes vides et ne lit que les sommets géométriques "v x y z"
        if (line.size() < 2 || line[0] != 'v' || line[1] != ' ') {
            continue;
        }

        std::istringstream iss(line.substr(2));
        float x = 0.0f, y = 0.0f, z = 0.0f;
        if (iss >> x >> y >> z &&
            std::isfinite(x) && std::isfinite(y) && std::isfinite(z)) {
            minV.x = std::min(minV.x, x);
            minV.y = std::min(minV.y, y);
            minV.z = std::min(minV.z, z);

            maxV.x = std::max(maxV.x, x);
            maxV.y = std::max(maxV.y, y);
            maxV.z = std::max(maxV.z, z);
            foundVertex = true;
        }
    }

    if (foundVertex) {
        bounds.min = minV;
        bounds.max = maxV;
        bounds.valid = true;
    }
    return bounds;
}

class ObstacleAssetCache {
public:
    static ObstacleAssetCache& instance() {
        static ObstacleAssetCache cache;
        return cache;
    }

    Mesh& getMesh(const std::string& objPath) {
        auto it = meshes_.find(objPath);
        if (it == meshes_.end()) {
            const std::string resolved = resolveAssetPath(objPath);
            auto [inserted, _] = meshes_.emplace(
                objPath, std::unique_ptr<Mesh>(new Mesh(Mesh::read(resolved)))
            );
            return *inserted->second;
        }
        return *it->second;
    }

    Texture2D& getTexture(const std::string& pngPath, bool flipY = true) {
        const std::string key = pngPath + (flipY ? "#flipY" : "#noFlipY");
        auto it = textures_.find(key);
        if (it == textures_.end()) {
            const std::string resolved = resolveAssetPath(pngPath);
            auto [inserted, _] = textures_.emplace(
                key,
                std::unique_ptr<Texture2D>(
                    new Texture2D(Texture2D::read(resolved, flipY))
                )
            );
            return *inserted->second;
        }
        return *it->second;
    }

    const ObjBounds& getObjBounds(const std::string& objPath) {
        auto it = bounds_.find(objPath);
        if (it == bounds_.end()) {
            const std::string resolved = resolveAssetPath(objPath);
            auto [inserted, _] = bounds_.emplace(objPath, parseObjBounds(resolved));
            return inserted->second;
        }
        return it->second;
    }

    void clear() {
        meshes_.clear();
        bounds_.clear();
        textures_.clear();
    }

private:
    ObstacleAssetCache() = default;

    static std::string resolveAssetPath(const std::string& path) {
        if (path.empty()) {
            return path;
        }
        return path_utils::assetPath(path).string();
    }

    std::unordered_map<std::string, std::unique_ptr<Mesh>> meshes_;
    std::unordered_map<std::string, ObjBounds> bounds_;
    std::unordered_map<std::string, std::unique_ptr<Texture2D>> textures_;
};

class Obstacle {
public:
    virtual ~Obstacle() = default;

    const std::string& objPath() const { return assets_.objPath; }
    const std::string& texturePath() const { return assets_.pngPath; }
    const ObstacleAssetSpec& assetSpec() const { return assets_; }

    Mesh& mesh() const {
        return ObstacleAssetCache::instance().getMesh(assets_.objPath);
    }

    const ObjBounds& objBounds() const {
        return ObstacleAssetCache::instance().getObjBounds(assets_.objPath);
    }

    Texture2D& texture() const {
        return ObstacleAssetCache::instance().getTexture(
            assets_.pngPath, assets_.flipPngY
        );
    }

    void setAssets(ObstacleAssetSpec assets) {
        assets_ = std::move(assets);
        reloadResources();
        onAssetsChanged(assets_);
    }

    void setObjPath(std::string path) {
        assets_.objPath = std::move(path);
        if (!assets_.objPath.empty()) {
            ObstacleAssetCache::instance().getObjBounds(assets_.objPath);
        }
        onAssetsChanged(assets_);
    }

    void setTexturePath(std::string path) {
        assets_.pngPath = std::move(path);
        onAssetsChanged(assets_);
    }

    virtual bool checkAndHandleCollision(CarCollisionContext& ctx) {
        if (!collider_) {
            return false;
        }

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
        VBO& vbo,
        Texture2D* overrideTexture = nullptr
    ) const = 0;

    virtual AudioBuffer const& get_sound(const AudioManagerBuffers& buffers) {
        return buffers.bumper;
    }

    void setTrackDistance(float distance) { trackDistance_ = distance; }
    float getTrackDistance() const { return trackDistance_; }

protected:
    Obstacle(std::shared_ptr<Collider> collider, ObstacleAssetSpec assets)
        : collider_(std::move(collider)),
        assets_(std::move(assets)) {
        if (!assets_.objPath.empty()) {
            ObstacleAssetCache::instance().getObjBounds(assets_.objPath);
        }
    }

    void reloadResources() {
        if (!assets_.objPath.empty()) {
            ObstacleAssetCache::instance().getObjBounds(assets_.objPath);
        }
    }

    virtual void onCollision(
        const Collision<3>& hit,
        CarCollisionContext& ctx
    ) {
        ctx.position = hit.position;
        ctx.speed = hit.speed;
    }

    virtual void onAssetsChanged(const ObstacleAssetSpec& /*assets*/) {}

    std::shared_ptr<Collider> collider_;
    ObstacleAssetSpec assets_;
    bool lastCollision_ = false;
    float trackDistance_ = 0.0f;
};

class BouncySphereObstacle final : public Obstacle {
public:
    static inline const std::string kDefaultObjPath = "assets/sphere.obj";
    static inline const std::string kDefaultPngPath = "assets/bouncy_sphere.png";

    BouncySphereObstacle(
        const glm::vec3& position,
        const glm::quat& orientation,
        float radius,
        float restitution,
        std::string objPath = kDefaultObjPath,
        std::string pngPath = kDefaultPngPath
    )
        : Obstacle(
              nullptr,
              ObstacleAssetSpec{
                  .objPath = std::move(objPath),
                  .pngPath = std::move(pngPath),
                  .flipPngY = true,
              }
          ),
          position_(position), orientation_(orientation), radius_(radius),
          restitution_(restitution) {
        rebuildColliderFromObj();
    }

    bool checkAndHandleCollision(CarCollisionContext& ctx) override {
        bounce_time = std::max(bounce_time - 1, 0);
        if (lastCollision_) bounce_time = 30;
        
        return this->Obstacle::checkAndHandleCollision(ctx);
    }

    void draw(
        ShaderProgram& shader,
        const glm::mat4& vp,
        VBO& vbo,
        Texture2D* overrideTexture = nullptr
    ) const override {
        Texture2D& tex = overrideTexture ? *overrideTexture : texture();
        tex.bind();

        const ObjBounds& bounds = objBounds();
        const float maxExtent = std::max(bounds.maxExtent(), 1e-5f);
        // Met la plus grande dimension du .obj à un diamètre de 2 * radius_
        const float meshScale = (2.0f * radius_) / maxExtent
            * (pow((f32) bounce_time / 30, 2) * 0.5f + 1.0f);

        const glm::vec3 worldCenter =
            position_ + (bounds.center() * meshScale);
        const glm::vec3 meshOrigin =
            worldCenter - (bounds.center() * meshScale);

        Transform transform{
            .position = meshOrigin,
            .scale = glm::vec3(meshScale),
            .rotation = orientation_
        };
        const glm::mat4 model = transform.matrix();
        shader.uniform("viewProj", vp);
        shader.uniform("model", model);
        shader.uniform(
            "normalMatrix",
            glm::transpose(glm::inverse(glm::mat3(model)))
        );
        mesh().draw(vbo);
    }

  protected:
    void onAssetsChanged(const ObstacleAssetSpec& /*assets*/) override {
        rebuildColliderFromObj();
    }

private:
    void rebuildColliderFromObj() {
        const ObjBounds& bounds = objBounds();
        const float maxExtent = std::max(bounds.maxExtent(), 1e-5f);
        const float meshScale = (2.0f * radius_) / maxExtent;
        const glm::vec3 worldCenter = position_ + orientation_ * (bounds.center() * meshScale);
        collider_ = std::make_shared<Sphere>(worldCenter, radius_, restitution_);
    }

    glm::vec3 position_;
    glm::quat orientation_;
    float radius_;
    float restitution_;
    int bounce_time = 0;
};

class BarrierBoxObstacle final : public Obstacle {
public:
    static inline const std::string kDefaultObjPath = "assets/cross_block.obj";
    static inline const std::string kDefaultPngPath = "assets/cross_block.png";

    BarrierBoxObstacle(
        const glm::vec3& groundPosition,
        const glm::vec3& desiredSize,
        const glm::quat& orientation,
        float restitution,
        std::string objPath = kDefaultObjPath,
        std::string pngPath = kDefaultPngPath
    )
        : Obstacle(
              nullptr,
              ObstacleAssetSpec{
                  .objPath = std::move(objPath),
                  .pngPath = std::move(pngPath),
                  .flipPngY = true,
              }
          ),
          groundPosition_(groundPosition), desiredSize_(desiredSize),
          orientation_(orientation), restitution_(restitution) {
        rebuildColliderFromObj();
    }

    void draw(
        ShaderProgram& shader,
        const glm::mat4& vp,
        VBO& vbo,
        Texture2D* overrideTexture = nullptr
    ) const override {
        Texture2D& tex = overrideTexture ? *overrideTexture : texture();
        tex.bind();

        const ObjBounds& bounds = objBounds();
        const glm::vec3 meshScale = computeMeshScale(bounds);
        const glm::vec3 meshOrigin = computeMeshOrigin(bounds, meshScale);

        Transform transform{
            .position = meshOrigin,
            .scale = meshScale,
            .rotation = orientation_,
        };
        const glm::mat4 model = transform.matrix();
        shader.uniform("viewProj", vp);
        shader.uniform("model", model);
        shader.uniform(
            "normalMatrix",
            glm::transpose(glm::inverse(glm::mat3(model)))
        );
        mesh().draw(vbo);
    }

  protected:
    void onAssetsChanged(const ObstacleAssetSpec& /*assets*/) override {
        rebuildColliderFromObj();
    }

private:
    glm::vec3 computeMeshScale(const ObjBounds& bounds) const {
        const glm::vec3 rawSize = bounds.size();
        return glm::vec3(
            desiredSize_.x > 1e-5f ? desiredSize_.x / rawSize.x : 1.0f,
            desiredSize_.y > 1e-5f ? desiredSize_.y / rawSize.y : 1.0f,
            desiredSize_.z > 1e-5f ? desiredSize_.z / rawSize.z : 1.0f
        );
    }

    glm::vec3 computeMeshOrigin(
        const ObjBounds& bounds,
        const glm::vec3& meshScale
    ) const {
        // Aligne le centre X/Z et la base Y (min.y) de la bounding box du .obj sur groundPosition_
        const glm::vec3 localBaseAnchor(
            bounds.center().x,
            bounds.min.y,
            bounds.center().z
        );
        return groundPosition_ - (orientation_ * (localBaseAnchor * meshScale));
    }

    void rebuildColliderFromObj() {
        const ObjBounds& bounds = objBounds();
        const glm::vec3 meshScale = computeMeshScale(bounds);
        const glm::vec3 meshOrigin = computeMeshOrigin(bounds, meshScale);

        // Dimensions et centre exacts de la bounding box transformée du .obj
        const glm::vec3 boxSize = bounds.size() * meshScale;
        const glm::vec3 worldBoxCenter =
            meshOrigin + (orientation_ * (bounds.center() * meshScale));

        collider_ = std::make_shared<Box>(
            worldBoxCenter,
            boxSize,
            orientation_,
            restitution_
        );
    }

    glm::vec3 groundPosition_;
    glm::vec3 desiredSize_;
    glm::quat orientation_;
    float restitution_;
};


class BoosterObstacle final : public Obstacle {
public:
    static inline const std::string kDefaultObjPath = "assets/booster.obj";
    static inline const std::string kDefaultPngPath = "assets/booster.png";

    BoosterObstacle(
        const glm::vec3& groundPosition,
        const glm::vec3& desiredSize,
        const glm::quat& orientation,
        float boostSpeed,
        float boostDuration = 0.65f,
        float accelRate = 14.0f,
        std::string objPath = kDefaultObjPath,
        std::string pngPath = kDefaultPngPath
    )
        : Obstacle(
              nullptr,
              ObstacleAssetSpec{
                  .objPath = std::move(objPath),
                  .pngPath = std::move(pngPath),
                  .flipPngY = true,
              }
          ),
          groundPosition_(groundPosition),
          desiredSize_(desiredSize),
          orientation_(orientation),
          boostSpeed_(boostSpeed),
          boostDuration_(std::max(0.05f, boostDuration)),
          accelRate_(std::max(0.1f, accelRate)) {
        rebuildColliderFromObj();
    }

    bool hasActiveBoost() const {
        return remainingTime_ > 0.0f;
    }

    float activeBoostStrength() const {
        return remainingTime_ > 0.0f ? boostSpeed_ : 0.0f;
    }

    glm::vec3 boostDirection() const {
        const glm::vec3 rawDir = orientation_ * glm::vec3(0.0f, 0.0f, -1.0f);
        const float rawLen2 = glm::dot(rawDir, rawDir);
        return rawLen2 > 1e-8f
                   ? (rawDir / std::sqrt(rawLen2))
                   : glm::vec3(0.0f, 0.0f, -1.0f);
    }

    void applyActiveBoost(glm::vec3& speed, float dt) {
        if (remainingTime_ <= 0.0f || dt <= 0.0f) {
            return;
        }

        remainingTime_ = std::max(0.0f, remainingTime_ - dt);

        const glm::vec3 boostDir = boostDirection();
        const float currentSpeed = glm::length(speed);
        const float targetSpeed = std::max(currentSpeed, boostTargetSpeed_);

        const float speedAlpha = 1.0f - std::exp(-accelRate_ * dt);
        const float nextSpeed = glm::mix(currentSpeed, targetSpeed, speedAlpha);

        const glm::vec3 currentDir =
            currentSpeed > 1e-4f ? (speed / currentSpeed) : boostDir;
        const float dirAlpha = std::min(1.0f, 8.0f * dt);
        glm::vec3 blendedDir = glm::mix(currentDir, boostDir, dirAlpha);
        const float blendLen2 = glm::dot(blendedDir, blendedDir);
        blendedDir =
            blendLen2 > 1e-8f ? (blendedDir / std::sqrt(blendLen2)) : boostDir;

        speed = blendedDir * nextSpeed;
    }

    void draw(
        ShaderProgram& shader,
        const glm::mat4& vp,
        VBO& vbo,
        Texture2D* overrideTexture = nullptr
    ) const override {
        Texture2D& tex = overrideTexture ? *overrideTexture : texture();
        tex.bind();

        const ObjBounds& bounds = objBounds();
        const glm::vec3 meshScale = computeMeshScale(bounds);
        const glm::vec3 meshOrigin = computeMeshOrigin(bounds, meshScale);

        Transform transform{
            .position = meshOrigin,
            .scale = meshScale,
            .rotation = orientation_,
        };
        const glm::mat4 model = transform.matrix();
        shader.uniform("viewProj", vp);
        shader.uniform("model", model);
        shader.uniform(
            "normalMatrix",
            glm::transpose(glm::inverse(glm::mat3(model)))
        );
        mesh().draw(vbo);
    }

    AudioBuffer const& get_sound(const AudioManagerBuffers& buffers) override {
        return buffers.boost;
    }

  protected:
    void onCollision(
        const Collision<3>& /*hit*/,
        CarCollisionContext& ctx
    ) override {
        const float currentSpeed = glm::length(ctx.speed);
        boostTargetSpeed_ = std::max(currentSpeed + boostSpeed_, boostSpeed_);
        remainingTime_ = boostDuration_;
    }

    void onAssetsChanged(const ObstacleAssetSpec& /*assets*/) override {
        rebuildColliderFromObj();
    }

private:
    glm::vec3 computeMeshScale(const ObjBounds& bounds) const {
        const glm::vec3 rawSize = bounds.size();
        return glm::vec3(
            desiredSize_.x > 1e-5f ? desiredSize_.x / rawSize.x : 1.0f,
            desiredSize_.y > 1e-5f ? desiredSize_.y / rawSize.y : 1.0f,
            desiredSize_.z > 1e-5f ? desiredSize_.z / rawSize.z : 1.0f
        );
    }

    glm::vec3 computeMeshOrigin(
        const ObjBounds& bounds,
        const glm::vec3& meshScale
    ) const {
        const glm::vec3 localBaseAnchor(
            bounds.center().x,
            bounds.min.y,
            bounds.center().z
        );
        return groundPosition_ - (orientation_ * (localBaseAnchor * meshScale));
    }

    void rebuildColliderFromObj() {
        const ObjBounds& bounds = objBounds();
        const glm::vec3 meshScale = computeMeshScale(bounds);
        const glm::vec3 meshOrigin = computeMeshOrigin(bounds, meshScale);

        glm::vec3 boxSize = bounds.size() * meshScale;
        boxSize.y = std::max(boxSize.y, 1.0f);

        const glm::vec3 worldBoxCenter =
            meshOrigin + (orientation_ * (bounds.center() * meshScale)) +
            (orientation_ * glm::vec3(0.0f, 0.5f * boxSize.y, 0.0f));

        collider_ = std::make_shared<Box>(
            worldBoxCenter,
            boxSize,
            orientation_,
            0.0f
        );
    }

    glm::vec3 groundPosition_;
    glm::vec3 desiredSize_;
    glm::quat orientation_;
    float boostSpeed_;
    float boostDuration_ = 0.65f;
    float accelRate_ = 14.0f;
    float remainingTime_ = 0.0f;
    float boostTargetSpeed_ = 0.0f;
};

struct ObstacleBlueprint {
    float weight = 1.0f;
    float heightOffset = 0.0f;
    int wallCount = 1;      // 1 = obstacle simple, >1 = mur orthogonal côte à côte
    float wallStep = 0.0f;   // espace supplémentaire entre deux éléments côte à côte
    float wallGap = 0.0f;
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
        float jitterRatio = 0.0f
    )
        : blueprints_(std::move(blueprints)),
          spacing_(std::max(0.1f, spacing)),
          halfWidth_(halfWidth),
          edgeMargin_(edgeMargin),
          gaussianSigmaRatio_(gaussianSigmaRatio),
          jitterRatio_(std::clamp(jitterRatio, 0.0f, 0.45f)) {}

    void setSpacing(float spacing) {
        spacing_ = std::max(0.1f, spacing);
    }

    float spacing() const {
        return spacing_;
    }

    std::vector<ObstacleBlueprint>& blueprints() {
        return blueprints_;
    }

    const std::vector<ObstacleBlueprint>& blueprints() const {
        return blueprints_;
    }

    void setTireWallCount(int count) {
        const int clamped = std::clamp(count, 1, 5);
        for (auto& bp : blueprints_) {
            if (bp.wallStep > 0.0f || bp.wallGap > 0.0f) {
                bp.wallCount = clamped;
                return;
            }
        }
        if (!blueprints_.empty()) {
            blueprints_.front().wallCount = clamped;
        }
    }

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

        const float maxLateral = std::max(0.1f, halfWidth_ - edgeMargin_) * 0.95f;

        while (nextGlobalDistance_ <= maxGlobal) {
            float candidateGlobal = nextGlobalDistance_ + (jitterRatio_ > 0.0f ? jitterDist(rng_) : 0.0f);
            candidateGlobal = std::clamp(candidateGlobal, segmentStartGlobal, segmentEndGlobal);

            const float localDist = candidateGlobal - segmentStartGlobal;
            const TrackNode sampledLocal = interpolateNodeAtDistance(nodes, localDist);
            const TrackNode worldNode = placedSegment.nodeToWorld(sampledLocal);

            const auto& bp = blueprints_[blueprintDist(rng_)];

            glm::vec3 fwd = glm::normalize(worldNode.forward);
            glm::vec3 up = worldNode.tiltedUp - fwd * glm::dot(worldNode.tiltedUp, fwd);
            if (glm::dot(up, up) < 1e-8f) {
                up = worldNode.baseUp - fwd * glm::dot(worldNode.baseUp, fwd);
            }
            up = glm::normalize(up);

            glm::vec3 right = glm::normalize(glm::cross(fwd, up));
            up = glm::normalize(glm::cross(right, fwd));

            const int count = std::clamp(bp.wallCount, 1, 5);
            const float lateralCenter = std::clamp(
                lateralGaussianDist(rng_),
                -maxLateral,
                maxLateral
            );

            // Espacement orthogonal entre éléments côte à côte (ex: diamètre ~1.0f + wallGap)
            const float elementStep = std::max(0.05f, bp.wallStep + bp.wallGap);
            const float totalWallWidth = static_cast<float>(count - 1) * elementStep;
            const float startLateral = lateralCenter - 0.5f * totalWallWidth;

            for (int k = 0; k < count; ++k) {
                float lateralOffset = startLateral + static_cast<float>(k) * elementStep;
                lateralOffset = std::clamp(lateralOffset, -maxLateral, maxLateral);

                const float profileHeight = sampleProfileY(profile, lateralOffset);
                glm::vec2 profileNormalLocal = sampleProfileNormal(profile, lateralOffset);

                glm::vec3 profileNormalWorld = glm::normalize(
                    right * profileNormalLocal.x +
                    up * profileNormalLocal.y
                );

                glm::vec3 spawnForward = glm::cross(profileNormalWorld, right);
                if (glm::dot(spawnForward, spawnForward) < 1e-8f) {
                    spawnForward = glm::cross(up, profileNormalWorld);
                }
                spawnForward = glm::normalize(spawnForward);
                const glm::vec3 spawnRight = glm::normalize(glm::cross(spawnForward, profileNormalWorld));

                const glm::mat3 rotMatrix(-spawnRight, profileNormalWorld, spawnForward);
                const glm::quat spawnRot = glm::quat_cast(rotMatrix);

                const glm::vec3 spawnPos = worldNode.position
                                        + right * lateralOffset
                                        + up * (profileHeight + bp.heightOffset);

                auto obstacle = bp.create(spawnPos, spawnRot);
                obstacle->setTrackDistance(candidateGlobal);
                outObstacles.push_back(obstacle);
            }

            nextGlobalDistance_ += spacing_;
        }
    }

    void reset() {
        nextGlobalDistance_ = 0.0f;
    }

private:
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
                result.tiltedUp = glm::normalize(result.tiltedUp - result.forward * glm::dot(result.tiltedUp, result.forward));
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

    static glm::vec2 sampleProfileNormal(const TrackProfile& profile, float x) {
        const auto& points = profile.getPoints();
        if (points.empty()) return glm::vec2(0, 1);

        for (size_t i = 0; i + 1 < points.size(); ++i) {
            const float x0 = points[i].position.x;
            const float x1 = points[i + 1].position.x;
            if ((x0 <= x && x <= x1) || (x1 <= x && x <= x0)) {
                const float dx = x1 - x0;
                const float t = (std::abs(dx) > 1e-6f) ? (x - x0) / dx : 0.0f;
                return glm::mix(points[i].normal, points[i + 1].normal, t);
            }
        }
        
        return points.front().normal;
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
