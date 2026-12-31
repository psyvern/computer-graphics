#include "lighting.hpp"

#include <glm/common.hpp>

DirectionalLight Lighting::offDirectional() {
    glm::vec3 dir = glm::vec3(0.0f, -1.0, 0.0f);
    glm::vec3 col = glm::vec3(0.0f, 0.0f, 0.0f);

    DirectionalLight d{};

    d.direction = dir;
    d.diffuse = col;

    return d;
}

PointLight Lighting::offPoint() {
    glm::vec3 col = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 att = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 pos = glm::vec3(0.0f, 0.0f, 0.0f);

    PointLight p{};

    p.diffuse = col;
    p.attenuation = {
        .constant = att.x,
        .linear = att.y,
        .quadratic = att.z
    };
    p.position = pos;

    return p;
}

SpotLight Lighting::offSpot() {
    glm::vec3 col = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 att = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 dir = glm::vec3(0.0f, 0.0f, -1.0f);

    float cutOff = glm::cos(glm::radians(12.5f));
    float outerCutOff = glm::cos(glm::radians(17.5f));

    SpotLight s{};

    s.diffuse = col;
    s.attenuation = {
        .constant = att.x,
        .linear = att.y,
        .quadratic = att.z
    };
    s.direction = dir;

    s.cutOffCosine = cutOff;
    s.outerCutOffCosine = outerCutOff;

    return s;
}

void Lighting::uploadAttenuation(ShaderProgram& shader, const std::string& prefix, const Attenuation& att) {
    shader.uniform((prefix + "constant").c_str(), att.constant);
    shader.uniform((prefix + "linear").c_str(), att.linear);
    shader.uniform((prefix + "quadratic").c_str(), att.quadratic);
}

void Lighting::upload(ShaderProgram& shader) {
    for (int i = 0; i < NR_DIR_LIGHTS; i++) {
        std::string prefix = "dirLights[" + std::to_string(i) + "].";

        shader.uniform((prefix + "direction").c_str(), lights.directional[i].direction);
        shader.uniform((prefix + "ambient").c_str(), lights.directional[i].ambient);
        shader.uniform((prefix + "diffuse").c_str(), lights.directional[i].diffuse);
        shader.uniform((prefix + "specular").c_str(), lights.directional[i].specular);
    }

    for (int i = 0; i < 2; i++) {
        std::string prefix = "pointLights[" + std::to_string(i) + "].";

        shader.uniform((prefix + "position").c_str(), lights.point[i].position);
        shader.uniform((prefix + "ambient").c_str(), lights.point[i].ambient);
        shader.uniform((prefix + "diffuse").c_str(), lights.point[i].diffuse);
        shader.uniform((prefix + "specular").c_str(), lights.point[i].specular);

        uploadAttenuation(shader, prefix, lights.point[i].attenuation);
    }

    for (int i = 0; i < 2; i++) {
        std::string prefix = "spotLights[" + std::to_string(i) + "].";

        shader.uniform((prefix + "position").c_str(), lights.spot[i].position);
        shader.uniform((prefix + "direction").c_str(), lights.spot[i].direction);
        shader.uniform((prefix + "ambient").c_str(), lights.spot[i].ambient);
        shader.uniform((prefix + "diffuse").c_str(), lights.spot[i].diffuse);
        shader.uniform((prefix + "specular").c_str(), lights.spot[i].specular);

        uploadAttenuation(shader, prefix, lights.spot[i].attenuation);

        shader.uniform((prefix + "cutOff").c_str(), lights.spot[i].cutOffCosine);
        shader.uniform((prefix + "outerCutOff").c_str(), lights.spot[i].outerCutOffCosine);
    }
}

void Lighting::uploadMaterial(ShaderProgram& shader, const Material& material) {
    shader.uniform("material.ambient", material.ambient);
    shader.uniform("material.diffuse", material.diffuse);
    shader.uniform("material.specular", material.specular);
    shader.uniform("material.shininess", material.shininess);
}

void Lighting::setModel(ShaderProgram& shader, const glm::mat4& model) {
    shader.uniform("model", model);
    shader.uniform("normalMatrix", glm::transpose(glm::inverse(glm::mat3(model))));
}

void Lighting::clearLights() {
    for (auto& d : lights.directional) d = offDirectional();
    for (auto& p : lights.point) p = offPoint();
    for (auto& s : lights.spot) s = offSpot();
}

void Lighting::reset(const TrackContact& road) {
    sunUp = road.up();
    clearLights();
}

void Lighting::updateSunUp(const TrackContact& road) {
    glm::vec3 mixed = glm::mix(sunUp, road.up(), 0.05f);
    sunUp =
        (glm::dot(mixed, mixed) > 1e-6f) ? glm::normalize(mixed) : road.up();
}

glm::vec3 Lighting::trackFrameDirection(
    const TrackContact& road,
    const glm::vec3& local
) const {
    const glm::vec3 forward = glm::normalize(
        road.forward() - sunUp * glm::dot(road.forward(), sunUp)
    );
    const glm::vec3 right = glm::cross(forward, sunUp);

    return glm::normalize(local.x * right + local.y * sunUp + local.z * forward);
}

DirectionalLight Lighting::buildSun(const TrackContact& road) const {
    DirectionalLight sun{};

    sun.direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f));
    sun.ambient = glm::vec3(0.35f, 0.3f, 0.3f);
    sun.diffuse = glm::vec3(0.8f, 0.7f, 0.65f);
    sun.specular = glm::vec3(0.0f);

    return sun;
}

SpotLight Lighting::buildHeadlight(const Car& car, const glm::vec3& offset) const {
    const glm::quat& orientation = car.getOrientation();

    SpotLight s{};

    s.position = car.getPosition() + orientation * (offset * car.getScale());

    glm::vec3 forward = orientation * glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up = orientation * glm::vec3(0.0f, 1.0f, 0.0f);
    s.direction = glm::normalize(forward - 0.1f * up);

    s.ambient = glm::vec3(0.0f);
    s.diffuse = glm::vec3(10.0f, 10.0f, 10.0f);
    s.specular = glm::vec3(1.0f, 1.0f, 1.0f);

    s.attenuation = { 
        .constant = 1.0f,
        .linear = 0.14f,
        .quadratic = 0.07f
    };

    s.cutOffCosine = glm::cos(glm::radians(12.5f));
    s.outerCutOffCosine = glm::cos(glm::radians(17.5f));

    return s;
}

PointLight Lighting::buildTailLights(const Car& car, const glm::vec3& offset) const {
    const glm::quat& orientation = car.getOrientation();

    PointLight p{};

    p.position = car.getPosition() + orientation * (offset * car.getScale());

    p.ambient = glm::vec3(0.15f, 0.0f, 0.0f);
    p.diffuse = glm::vec3(0.8f, 0.0f, 0.0f);
    p.specular = glm::vec3(0.2f, 0.0f, 0.0f);

    p.attenuation = { 
        .constant = 1.0f,
        .linear = 1.5f,
        .quadratic = 3.0f
    };

    return p;
}

void Lighting::update(const Car& car) {
    updateSunUp(car.track_contact);
    clearLights();

    lights.directional[0] = buildSun(car.track_contact);

    lights.spot[0] = buildHeadlight(car, glm::vec3(-headlightOffset.x, headlightOffset.y, headlightOffset.z));
    lights.spot[1] = buildHeadlight(car, headlightOffset);

    lights.point[0] = buildTailLights(car, glm::vec3(-tailLightOffset.x, tailLightOffset.y, tailLightOffset.z));
    lights.point[1] = buildTailLights(car, tailLightOffset);
}