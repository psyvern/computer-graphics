#version 330 core

layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;

uniform mat3 MVP;

out vec2 texture_coord;

void main() {
    texture_coord = aTexCoord;

    vec3 pos = MVP * vec3(aPos, 1.0);
    gl_Position = vec4(pos.xy, -1.0, 1.0);
}

