#pragma once

#include "track.h"
#include "car.hpp"

constexpr int NR_DIR_LIGHTS = 1;
constexpr int NR_POINT_LIGHTS = 2;
constexpr int NR_SPOT_LIGHTS = 2;

struct Attenuation {
    float constant;
    float linear;
    float quadratic;
};

struct DirectionalLight {
    glm::vec3 direction;
    glm::vec3 ambient;
    glm::vec3 diffuse;
    glm::vec3 specular;
};

struct PointLight {
    glm::vec3 position;
    glm::vec3 ambient;
    glm::vec3 diffuse;
    glm::vec3 specular;
    Attenuation attenuation;
};

struct SpotLight {
    glm::vec3 position;
    glm::vec3 direction;
    glm::vec3 ambient;
    glm::vec3 diffuse;
    glm::vec3 specular;
    Attenuation attenuation;
    float cutOffCosine;
    float outerCutOffCosine;
};

struct Material {
    glm::vec3 ambient;
    glm::vec3 diffuse;
    glm::vec3 specular;
    float shininess;
};

struct LightSet {
    DirectionalLight directional[NR_DIR_LIGHTS];
    SpotLight spot[NR_SPOT_LIGHTS];
    PointLight point[NR_POINT_LIGHTS];
};

namespace materials {
    inline const Material CAR { glm::vec3(0.6f), glm::vec3(1.0f), glm::vec3(0.6f), 32.0f };
    inline const Material ROAD { glm::vec3(1.0f), glm::vec3(1.0f), glm::vec3(0.15f), 8.0f };
};

class Lighting {

private:
    glm::vec3 sunUp = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 headlightOffset = glm::vec3(0.6f, 1.0f, -1.6f);
    glm::vec3 tailLightOffset = glm::vec3(0.9f, 1.4f, 3.2f);

    LightSet lights{};

    static void uploadAttenuation(ShaderProgram& shader, const std::string& prefix, const Attenuation& att);

    void clearLights();
    void updateSunUp(const TrackContact& road);

    glm::vec3 trackFrameDirection(
        const TrackContact& road,
        const glm::vec3& local
    ) const;

    DirectionalLight buildSun(const TrackContact& road) const;
    SpotLight buildHeadlight(const Car& car, const glm::vec3& offset) const;
    PointLight buildTailLights(const Car& car, const glm::vec3& offset) const;

public:

    Lighting() { clearLights(); }

    static DirectionalLight offDirectional();
    static PointLight offPoint();
    static SpotLight offSpot();

    void reset(const TrackContact& road);
    void update(const Car& car);
    void upload(ShaderProgram& shader);

    static void uploadMaterial(ShaderProgram& shader, const Material& material);
    static void setModel(ShaderProgram& shader, const glm::mat4& model);
};