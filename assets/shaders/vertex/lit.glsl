#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec2 aUV;
layout (location = 3) in vec3 aNormal;
layout (location = 4) in vec2 aTrackCoords;

uniform mat4 model;
uniform mat4 viewProj;
uniform mat3 normalMatrix;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec3 vColor;
out vec2 vTrackCoords;

void main() {
    vec4 world = model * vec4(aPos, 1.0);

    vWorldPos = world.xyz;
    vNormal = normalMatrix * aNormal;
    vUV = aUV;
    vColor = aColor;
    vTrackCoords = aTrackCoords;

    gl_Position = viewProj * world;
}