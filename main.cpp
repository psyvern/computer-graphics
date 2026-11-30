#include <algorithm>
#include <cstdlib>
#include <numbers>
#define GLM_ENABLE_EXPERIMENTAL
#define STB_IMAGE_IMPLEMENTATION

#include "assets.h"
#include "bezier.cpp"
#include "font.cpp"
#include "glm_format.cpp"
#include "objects.cpp"
#include "track.cpp"
#include "types.h"
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <cmath>
#include <cstddef>
#include <format>
#include <glm/common.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <math.h>
#include <print>
#include <string>
#include <time.h>
#include <vector>

using glm::vec2, glm::vec3, glm::vec4, glm::quat, glm::mat4;
using std::numbers::pi;

class Particle {
  public:
    vec3 position;
    vec3 scale;
    u32 lifetime;
};

class Mesh {
  public:
    std::vector<float> data;
    std::vector<u32> indices;

    static Mesh read(std::string path) {
        Assimp::Importer importer;
        const aiScene* scene = importer.ReadFile(
            path,
            aiProcess_Triangulate | aiProcess_FlipUVs |
                aiProcess_JoinIdenticalVertices
        );

        std::vector<float> data;
        std::vector<u32> indices;
        for (int i = 0; i < scene->mNumMeshes; i++) {
            auto mesh = scene->mMeshes[i];

            for (int j = 0; j < mesh->mNumVertices; j++) {
                auto position = mesh->mVertices[j];
                auto normal = mesh->mNormals[j];
                auto texture = mesh->mTextureCoords[0][j];
                data.push_back(position.x);
                data.push_back(position.y);
                data.push_back(position.z);
                data.push_back(1.0f);
                data.push_back(1.0f);
                data.push_back(1.0f);
                data.push_back(texture.x);
                data.push_back(texture.y);
                data.push_back(normal.x);
                data.push_back(normal.y);
                data.push_back(normal.z);
            }

            for (int j = 0; j < mesh->mNumFaces; j++) {
                auto face = mesh->mFaces[j];
                indices.push_back(face.mIndices[0]);
                indices.push_back(face.mIndices[1]);
                indices.push_back(face.mIndices[2]);
            }
        }

        return Mesh{
            data,
            indices,
        };
    }

    void draw(VBO* vbo) {
        vbo->data(&data, GL_STATIC_DRAW);
        glDrawElements(
            GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, indices.data()
        );
    }
};

void framebuffer_size_callback(GLFWwindow* window, int width, int height);

u32 window_width = 800;
u32 window_height = 600;

class Camera {
  public:
    float speed = 0.05f;
    vec3 up = vec3(0.0f, 1.0f, 0.0f);

    f32 pitch = 0.0f;
    float yaw = 0.0f;

    vec3 position = vec3(0);
    vec3 target = vec3(0);
    vec3 front = vec3(1);

    mat4 viewMatrix() { return glm::lookAt(position, position + front, up); }

    void move(
        bool forward,
        bool backward,
        bool left,
        bool right,
        bool up,
        bool down
    ) {
        auto displacement = glm::vec3(0);
        if (right)
            displacement += glm::normalize(glm::cross(front, this->up));
        if (left)
            displacement -= glm::normalize(glm::cross(front, this->up));
        if (forward)
            displacement += glm::normalize(front * glm::vec3(1, 0, 1));
        if (backward)
            displacement -= glm::normalize(front * glm::vec3(1, 0, 1));

        if (displacement != glm::vec3(0)) {
            displacement = glm::normalize(displacement);
        }

        if (up)
            displacement.y += 1;
        if (down)
            displacement.y -= 1;

        position += displacement * speed;
    }
};

class Transform {
  public:
    glm::vec3 position;
    glm::vec3 scale = glm::vec3(1);
    glm::quat rotation;

    glm::mat4 matrix() {
        auto t = glm::translate(glm::mat4(1), position);
        auto r = glm::toMat4(rotation);
        auto s = glm::scale(glm::mat4(1), scale);

        return t * r * s;
    }
};

glm::quat offsetOrientation(
    glm::quat orientation,
    glm::vec3 axis,
    float angle,
    bool relative = true
) {
    axis = glm::normalize(axis) * sin(angle / 2);

    auto offset = glm::quat(cos(angle / 2), axis);

    if (relative) {
        orientation = orientation * offset;
    } else {
        orientation = offset * orientation;
    }

    return glm::normalize(orientation);
}

enum class Difficulty {
    Easy,
    Medium,
    Hard,
};

const char* difficultyLabel(Difficulty d) {
    switch (d) {
        case Difficulty::Easy:   return "DIFFICULTY: EASY";
        case Difficulty::Medium: return "DIFFICULTY: MEDIUM";
        case Difficulty::Hard:   return "DIFFICULTY: HARD";
    }
    return "DIFFICULTY: MEDIUM";
}

float difficultySpeedMultiplier(Difficulty d) {
    switch (d) {
        case Difficulty::Easy:   return 1.0f;
        case Difficulty::Medium: return 1.5f;
        case Difficulty::Hard:   return 2.0f;
    }
    return 1.5f;
}

Difficulty nextDifficulty(Difficulty d) {
    switch (d) {
        case Difficulty::Easy:   return Difficulty::Medium;
        case Difficulty::Medium: return Difficulty::Hard;
        case Difficulty::Hard:   return Difficulty::Easy;
    }
    return Difficulty::Hard;
}

class Car {
  public:
    vec3 position = vec3(0, 0, 0);
    vec3 scale = vec3(0.1);

    quat orientation = quat();

    vec3 speed = vec3(0);
    vec2 rotation_speed = vec2(0);

    bool space_last_pressed = false;
    i32 jump_state = 1;
    float wheel_direction = 0;

    bool on_floor = true;
    float track_t;
    float track_s;
    TrackCursor track_cursor;
    vec3 surface_up = vec3(0, 1, 0);

    vec3 front() {
        auto front = orientation * vec3(0, 0, -1);
        front.y = 0;
        return glm::normalize(front);
    }

    float yaw() {
        auto front = this->front();
        auto forward = vec3(0, 0, -1);
        auto up = vec3(0, 1, 0);

        return atan2(
            glm::dot(glm::cross(forward, front), up), glm::dot(forward, front)
        );
    }

    void move(
        float vertical,
        float horizontal,
        bool space,
        bool fast,
        const Track& track,
        float speed_multiplier = 1.5f
    ) {
        // speed_multiplier defined by difficulty
        auto max_speed = (float) (fast * 3 + 1) * speed_multiplier;

        if (on_floor) {
            wheel_direction = horizontal;
        } else {
            wheel_direction = 0;
        }

        float yaw = 0;
        float pitch = 0;
        float roll = 0;

        const float FLIP_TIME = 30.0f;

        if (rotation_speed == vec2(0)) {
            if (on_floor)
                yaw -= glm::radians(horizontal * 3.0f * vertical);
            else {
                if (fast) {
                    roll -= 3 * glm::radians(horizontal);
                } else {
                    yaw -= 3 * glm::radians(horizontal);
                }
                pitch -= 3 * glm::radians(vertical);
            }
        }

        if (on_floor) {
            auto front = this->orientation * vec3(0, 0, -1);
            speed += max_speed * vertical * 0.1f * front;
            auto speed_horizontal = vec2(speed.x, speed.z);
            if (glm::length(speed_horizontal) > max_speed) {
                speed_horizontal = glm::normalize(speed_horizontal) * max_speed;
                speed.x = speed_horizontal.x;
                speed.z = speed_horizontal.y;
            }
        }

        auto front = this->front();

        if (space) {
            if (on_floor && !space_last_pressed) {
                speed += this->orientation * vec3(0, 1, 0) * 0.25f;
                on_floor = false;
            } else {
                auto right = glm::cross(front, { 0, 1, 0 });

                if (jump_state == 1 && !space_last_pressed) {
                    rotation_speed = vec2(-horizontal, -vertical);
                    if (rotation_speed != vec2(0)) {
                        jump_state = -FLIP_TIME;
                        rotation_speed = glm::normalize(rotation_speed);
                        speed = front * (vertical * 0.3f) +
                                right * (horizontal * 0.3f);
                    } else {
                        auto up = orientation * vec3(0, 1, 0);
                        speed = up * 0.25f;
                    }
                }
            }
        }

        space_last_pressed = space;

        if (jump_state < 0) {
            roll += 2.0f * pi / FLIP_TIME * rotation_speed.x;
            pitch += 2.0f * pi / FLIP_TIME * rotation_speed.y;
            jump_state += 1;

            if (jump_state == 0)
                rotation_speed = glm::vec2(0);
        } else {
            if (!on_floor)
                speed -= surface_up * 0.01f;
        }

        orientation = offsetOrientation(orientation, vec3(0, 1, 0), yaw);
        orientation = offsetOrientation(orientation, vec3(1, 0, 0), pitch);
        orientation = offsetOrientation(orientation, vec3(0, 0, 1), roll);

        position += speed;

        auto road = track.find_vertex(this->position, track_cursor);
        surface_up = road.up;

        on_floor = on_floor || road.distance < 1e-3f;
        track_t = road.t;
        track_s = road.s;

        if (on_floor) {
            auto forward = this->orientation * vec3(0, 0, -1);
            auto left = glm::cross(road.up, forward);
            forward = glm::cross(left, road.up);

            this->position = road.position;
            this->orientation = glm::quatLookAt(forward, road.up);
            this->speed = vec3(0);
            rotation_speed = vec2(0);
            jump_state = 1;
        }
    }
};

class Color {
  public:
    glm::vec4 inner;

    Color(glm::vec4 rgba) { inner = rgba; }
    Color(u32 argb) {
        inner = { ((argb >> 16) & 0xFF) / 256.0f,
            ((argb >> 8) & 0xFF) / 256.0f,
            ((argb >> 0) & 0xFF) / 256.0f,
            ((argb >> 24) & 0xFF) / 256.0f };
    }
};

struct UiButton {
    std::string label;
    float x1, y1, x2, y2;
    u32 hover_bg;
    u32 normal_bg = 0xFF222222;
    u32 border_color = 0xFFAAAAAA;
    bool hovered = false;
};

auto camera = Camera();
auto car = Car();

class GameState {
  public:
    u32 count = 0;
    bool in_title_menu = true;
    bool in_pause_menu = false;

    bool start_prev_pressed = false;
    bool pause_prev_pressed = false;
    bool next_prev_pressed = false;
    bool mouse_prev_pressed = false;

    std::vector<UiButton> title_buttons;
    std::vector<UiButton> pause_buttons;

    Mesh car_mesh;
    Mesh wheel_mesh;
    Mesh cube_2_mesh;

    Texture2D rainbow_texture = Texture2D::empty();
    Texture2D white_texture = Texture2D::empty();
    Texture2D car_texture = Texture2D::empty();

    ShaderProgram pbrShaderProgram;
    ShaderProgram shaderProgramOrange;
    ShaderProgram shaderProgramYellow;
    ShaderProgram guiShader;

    Track track;
    std::vector<float> track_data;
    std::vector<u32> track_indices;

    VAO VAOs[2] = { VAO::empty(), VAO::empty() };
    VAO gui_vao = VAO::empty();
    VAO pbrVAO = VAO::empty();

    VBO VBO0 = VBO::empty();
    VBO VBO1 = VBO::empty();
    VBO gui_vbo = VBO::empty();
    VBO pbrVBO = VBO::empty();

    std::vector<Particle> particles;

    Texture2D font_texture;

    Difficulty difficulty = Difficulty::Medium;

    void drawString(
        std::string text,
        float x,
        float y,
        Color color = 0xFFFFFFFF,
        bool shadow = true,
        int x_align = -1,
        int y_align = -1
    ) {
        std::vector<float> values;
        values.reserve(4 * 4 * text.length());

        std::vector<u32> indices;
        indices.reserve(6 * text.length());

        auto current_x = 0;
        auto current_y = 0;

        const f32 PIXEL_SIZE = 6.0f;

        for (auto c : text) {
            if (c == '\n') {
                current_x = 0;
                current_y += 1;
                continue;
            }

            if (c == ' ') {
                current_x += 1;
                continue;
            }

            c = c - '!';

            float x1 = (current_x + 0) * 8.0f;
            float x2 = (current_x + 1) * 8.0f;
            float y1 = (current_y + 0) * 8.0f;
            float y2 = (current_y + 1) * 8.0f;

            float u1 = 0.0f;
            float u2 = 1.0f;
            float v1 = c / 64.0f;
            float v2 = (c + 1) / 64.0f;

            values.push_back(x1);
            values.push_back(y1);
            values.push_back(u1);
            values.push_back(v1);

            values.push_back(x1);
            values.push_back(y2);
            values.push_back(u1);
            values.push_back(v2);

            values.push_back(x2);
            values.push_back(y2);
            values.push_back(u2);
            values.push_back(v2);

            values.push_back(x2);
            values.push_back(y1);
            values.push_back(u2);
            values.push_back(v1);

            current_x += 1;
        }

        for (auto i = 0; i < text.length(); i++) {
            indices.push_back(i * 4 + 0);
            indices.push_back(i * 4 + 1);
            indices.push_back(i * 4 + 3);
            indices.push_back(i * 4 + 1);
            indices.push_back(i * 4 + 2);
            indices.push_back(i * 4 + 3);
        }

        this->font_texture.bind();
        this->guiShader.use();
        auto transform = glm::mat4(1);
        transform = glm::translate(
            transform,
            glm::vec3(x_align == 0 ? 0 : -1, y_align == 0 ? 0 : +1, 0)
        );
        transform = glm::scale(
            transform,
            glm::vec3(PIXEL_SIZE / window_width, -PIXEL_SIZE / window_height, 1)
        );

        if (x_align == 0) {
            x -= text.length() * 8 / 2.0f;
        }

        if (y_align == 0) {
            y -= current_y * 8 / 2.0f;
        }

        this->gui_vbo.data(&values, GL_DYNAMIC_DRAW);
        this->gui_vao.bind();

        glDepthMask(false);

        if (shadow) {
            this->guiShader.uniform("color", { 0, 0, 0, 0.75 });
            this->guiShader.uniform(
                "MVP", glm::translate(transform, glm::vec3(x + 1, y + 1, -1))
            );
            glDrawElements(
                GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, indices.data()
            );
        }

        this->guiShader.uniform("color", color.inner);
        this->guiShader.uniform(
            "MVP", glm::translate(transform, glm::vec3(x, y, -1))
        );

        glDrawElements(
            GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, indices.data()
        );

        glDepthMask(true);
    }
};

void drawRect(
    GameState* state,
    float x1,
    float y1,
    float x2,
    float y2,
    Color color = 0xFFFFFFFF
);

void updateButton(UiButton& btn, float gx, float gy) {
    btn.hovered = (gx >= btn.x1 && gx <= btn.x2 && gy >= btn.y1 && gy <= btn.y2);
}

void drawButton(GameState* state, const UiButton& btn) {
    u32 border = btn.hovered ? 0xFFFFFFFF : btn.border_color;
    u32 bg = btn.hovered ? btn.hover_bg : btn.normal_bg;

    drawRect(state, btn.x1 - 1.0f, btn.y1 - 1.0f, btn.x2 + 1.0f, btn.y2 + 1.0f, border);
    drawRect(state, btn.x1, btn.y1, btn.x2, btn.y2, bg);
    state->drawString(btn.label, 0, btn.y1 + 5.0f, 0xFFFFFFFF, true, 0, -1);
}

std::vector<UiButton> makeTitleMenuButtons(Difficulty difficulty) {
    float cx = (window_width / 3.0f) * 0.5f;
    float cy = (window_height / 3.0f) * 0.5f;

    return {
        { "PLAY", cx - 36.0f, cy - 6.0f, cx + 36.0f, cy + 12.0f, 0xFF3A7BD5 },
        { difficultyLabel(difficulty), cx - 76.0f, cy + 20.0f, cx + 76.0f, cy + 38.0f, 0xFFD9822B },
    };
}

std::vector<UiButton> makePauseMenuButtons() {
    float cx = (window_width / 3.0f) * 0.5f;
    float cy = (window_height / 3.0f) * 0.5f;

    return {
        { "RESUME",                  cx - 38.0f, cy - 4.0f,  cx + 38.0f, cy + 14.0f, 0xFF3A7BD5 },
        { "QUIT GAME",               cx - 48.0f, cy + 44.0f, cx + 48.0f, cy + 62.0f, 0xFFB8333A },
    };
}

bool readMouseGui(GLFWwindow* window, GameState* state, float& gx, float& gy) {
    double mx, my;
    glfwGetCursorPos(window, &mx, &my);
    gx = static_cast<float>(mx) / 3.0f;
    gy = static_cast<float>(my) / 3.0f;

    bool mouse_pressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    bool just_clicked = mouse_pressed && !state->mouse_prev_pressed;
    state->mouse_prev_pressed = mouse_pressed;
    return just_clicked;
}

void updateCamera(float camera_vertical, bool align_with_car) {
    if (align_with_car && car.on_floor) {
        auto yaw = car.yaw();
        auto diff = yaw - camera.yaw;
        while (diff > pi)
            diff -= 2.0f * pi;
        while (diff < -pi)
            diff += 2.0f * pi;
        camera.yaw += diff * 0.125f;
    }

    while (camera.yaw > pi)
        camera.yaw -= 2.0f * pi;
    while (camera.yaw < -pi)
        camera.yaw += 2.0f * pi;

    vec3 front = {
        sin(camera.yaw),
        0,
        cos(camera.yaw),
    };

    auto offset = camera_vertical == 0
                      ? glm::normalize(vec3(0, 0.5, 0) + front)
                  : camera_vertical > 0 ? vec3(0, 1, 0)
                                        : front;

    camera.position = car.position + vec3(0, 0.25, 0) + offset;

    offset = camera_vertical > 0 ? vec3(0, 0.5, 0) - front * 0.1f
                                 : vec3(0, 0.25, 0) - front * 0.5f;

    camera.target = car.position + offset;
}

void render(GameState* state);
void update(GLFWwindow* window, GameState* state);

int main() {
    auto profile = TrackProfile::fromFile("profile.txt", 16);
    auto segment = TrackSegment::fromFile("segment.txt", 32);
    auto track = Track(segment, profile);

    u8 TEXTURE[27 * 4] = { 0 };
    u32 i = 0;
    for (u32 r = 0; r < 3; r++) {
        for (u32 g = 0; g < 3; g++) {
            for (u32 b = 0; b < 3; b++) {
                TEXTURE[i * 4 + 0] = r * 127;
                TEXTURE[i * 4 + 1] = g * 127;
                TEXTURE[i * 4 + 2] = b * 127;
                TEXTURE[i * 4 + 3] = (0xFF * (27) / 27);
                i += 1;
            }
        }
    }

    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
    if (!glfwInit()) {
        std::println(stderr, "Failed to initialize GLFW");
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        window_width, window_height, "LearnOpenGL", NULL, NULL
    );
    if (window == NULL) {
        std::println("Failed to create GLFW window");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        std::println(stderr, "GLEW error: {}", (char*) glewGetErrorString(err));
        return -1;
    }

    glfwSwapInterval(0);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.2f, 0.3f, 0.3f, 1.0f);

    std::println();
    std::println("OpenGL Vendor: {}", (char*) glGetString(GL_VENDOR));
    std::println("OpenGL Renderer: {}", (char*) glGetString(GL_RENDERER));
    std::println("OpenGL Version: {}", (char*) glGetString(GL_VERSION));
    std::println(
        "OpenGL Shading Language Version: {}",
        (char*) glGetString(GL_SHADING_LANGUAGE_VERSION)
    );
    std::println();

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    auto vertexShader =
        Shader::vertex(assets::shader::VERTEX, sizeof(assets::shader::VERTEX));
    auto vertexPbrShader = Shader::vertex(
        assets::shader::VERTEX_PBR, sizeof(assets::shader::VERTEX_PBR)
    );
    auto fragmentShader = Shader::fragment(
        assets::shader::FRAGMENT, sizeof(assets::shader::FRAGMENT)
    );
    auto fragment1Shader = Shader::fragment(
        assets::shader::FRAGMENT_1, sizeof(assets::shader::FRAGMENT_1)
    );
    auto fragmentPbrShader = Shader::fragment(
        assets::shader::FRAGMENT_PBR, sizeof(assets::shader::FRAGMENT_PBR)
    );
    auto vertexGuiShader = Shader::vertex(
        assets::shader::VERTEX_GUI, sizeof(assets::shader::VERTEX_GUI)
    );
    auto fragmentGuiShader = Shader::fragment(
        assets::shader::FRAGMENT_GUI, sizeof(assets::shader::FRAGMENT_GUI)
    );

    GameState state = {
        .pbrShaderProgram =
            ShaderProgram::create({ &vertexPbrShader, &fragmentPbrShader }),
        .shaderProgramOrange =
            ShaderProgram::create({ &vertexShader, &fragmentShader }),
        .shaderProgramYellow =
            ShaderProgram::create({ &vertexShader, &fragment1Shader }),
        .guiShader = ShaderProgram::create(
            {
                &vertexGuiShader,
                &fragmentGuiShader,
            }
        ),
        .font_texture = fontTexture(),
    };
    state.car_mesh = Mesh::read("./car.obj");
    state.wheel_mesh = Mesh::read("./wheel.obj");
    state.cube_2_mesh = Mesh::read("./cube_2.obj");

    state.rainbow_texture = Texture2D::create(9, 3, TEXTURE, true);
    state.white_texture = Texture2D::create(1, 1, assets::texture::WHITE);
    state.car_texture = Texture2D::read("./car.png");

    state.shaderProgramOrange.uniform("MVP", glm::mat4(1));
    state.guiShader.uniform("color", glm::vec4(1));

    state.track = track;
    auto result = state.track.mesh();
    state.track_data = std::get<0>(result);
    state.track_indices = std::get<1>(result);

    const auto& first = state.track.getNodes().front();
    car.position = first.position;
    car.orientation = glm::quatLookAt(first.forward, first.tiltedUp);
    camera.yaw = car.yaw();
    updateCamera(0.0f, false);

    state.title_buttons = makeTitleMenuButtons(state.difficulty);
    state.pause_buttons = makePauseMenuButtons();

    state.VAOs[0] = VAO::gen();
    state.VAOs[0].enableAttributeArray(0);
    state.VAOs[0].enableAttributeArray(1);

    state.VAOs[1] = VAO::gen();
    state.VAOs[1].enableAttributeArray(0);
    state.VAOs[1].enableAttributeArray(1);
    state.VAOs[1].enableAttributeArray(2);

    state.VAOs[0].bind();
    state.VBO0 = VBO::create(
        {
            { .type = GL_FLOAT, .amount = 3, .normalized = false },
            { .type = GL_FLOAT, .amount = 3, .normalized = false },
    }
    );
    state.VBO0.data(
        sizeof(assets::mesh::TRIANGLE), assets::mesh::TRIANGLE, GL_STATIC_DRAW
    );

    state.VAOs[1].bind();
    state.VBO1 = VBO::create(
        {
            { GL_FLOAT, 3 },
            { GL_FLOAT, 3 },
            { GL_FLOAT, 2 },
    }
    );

    state.pbrVAO = VAO::gen();
    state.pbrVAO.bind();
    state.pbrVAO.enableAttributeArray(0);
    state.pbrVAO.enableAttributeArray(1);
    state.pbrVAO.enableAttributeArray(2);
    state.pbrVAO.enableAttributeArray(3);
    state.pbrVBO = VBO::create(
        {
            { GL_FLOAT, 3 },
            { GL_FLOAT, 3 },
            { GL_FLOAT, 2 },
            { GL_FLOAT, 3 },
    }
    );

    state.gui_vao = VAO::gen();
    state.gui_vao.enableAttributeArray(0);
    state.gui_vao.enableAttributeArray(1);

    state.gui_vbo = VBO::create(
        {
            { GL_FLOAT, 2 },
            { GL_FLOAT, 2 },
    }
    );

    constexpr float MAX_FPS = 60.0f;
    constexpr float FRAME_TIME = 1.f / MAX_FPS;

    float last_time = glfwGetTime();
    float last_update_time = glfwGetTime();
    float accumulated_time = 0.f;

    while (!glfwWindowShouldClose(window)) {
        float current_time = glfwGetTime();
        float dt = current_time - last_time;
        last_time = current_time;
        accumulated_time += dt;

        glfwPollEvents();

        if (accumulated_time >= FRAME_TIME) {
            float update_dt = current_time - last_update_time;
            last_update_time = current_time;
            accumulated_time = 0.f;

            state.count += 1;
            state.count %= 512;
            update(window, &state);

            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            render(&state);
            state.drawString(
                std::format("{:.2f} FPS", 1.0f / update_dt),
                2,
                2,
                0xFFFFFFFF,
                true,
                -1,
                0
            );

            glfwSwapBuffers(window);
        }
    }

    glfwTerminate();

    return 0;
}

void drawRect(
    GameState* state,
    float x1,
    float y1,
    float x2,
    float y2,
    Color color
) {
    std::vector<float> values;
    values.reserve(4 * 4);

    std::vector<u32> indices;
    indices.reserve(6);

    const f32 PIXEL_SIZE = 6.0f;

    float u1 = 0.0f;
    float u2 = 1.0f;
    float v1 = 0.0f;
    float v2 = 1.0f;

    values.push_back(x1);
    values.push_back(y1);
    values.push_back(u1);
    values.push_back(v1);

    values.push_back(x1);
    values.push_back(y2);
    values.push_back(u1);
    values.push_back(v2);

    values.push_back(x2);
    values.push_back(y2);
    values.push_back(u2);
    values.push_back(v2);

    values.push_back(x2);
    values.push_back(y1);
    values.push_back(u2);
    values.push_back(v1);

    indices.push_back(0);
    indices.push_back(1);
    indices.push_back(3);
    indices.push_back(1);
    indices.push_back(2);
    indices.push_back(3);

    state->white_texture.bind();
    state->guiShader.use();
    auto transform = glm::mat4(1);
    transform = glm::translate(transform, glm::vec3(-1, +1, 0));
    transform = glm::scale(
        transform,
        glm::vec3(
            1.0f / window_width * PIXEL_SIZE,
            -1.0f / window_height * PIXEL_SIZE,
            1
        )
    );

    state->gui_vbo.data(&values, GL_DYNAMIC_DRAW);
    state->gui_vao.bind();

    glDepthMask(false);

    state->guiShader.uniform("color", color.inner);
    state->guiShader.uniform(
        "MVP", glm::translate(transform, glm::vec3(0, 0, -1))
    );

    glDrawElements(
        GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, indices.data()
    );

    glDepthMask(true);
}

void render(GameState* state) {
    auto projection = glm::perspective(
        glm::radians(70.0f), (float) window_width / window_height, 0.1f, 100.0f
    );

    auto view = glm::lookAt(camera.position, camera.target, camera.up);

    Transform transform = {
        glm::vec3(0, 1, -1),
    };

    state->shaderProgramOrange.use();
    state->shaderProgramOrange.uniform(
        "MVP", projection * view * transform.matrix()
    );

    state->VAOs[0].bind();
    glDrawArrays(GL_TRIANGLES, 0, 3);

    transform = {
        vec3(1, 1, 0),
        vec3(0.25),
        vec3(0, 0, ((float) state->count) / 512.0f * 2.0f * M_PIf),
    };

    state->shaderProgramYellow.use();
    state->shaderProgramYellow.uniform(
        "MVP", projection * view * transform.matrix()
    );

    state->white_texture.bind();

    state->VBO1.data(
        sizeof(assets::mesh::CUBE), assets::mesh::CUBE, GL_STATIC_DRAW
    );
    state->VAOs[1].bind();

    transform = {
        vec3(0),
        vec3(50),
        vec3(glm::radians(90.0f), 0, 0),
    };

    state->shaderProgramYellow.uniform(
        "MVP", projection * view * transform.matrix()
    );

    state->rainbow_texture.bind();

    transform = {
        car.position,
        car.scale,
        car.orientation,
    };

    state->car_texture.bind();

    state->pbrShaderProgram.use();
    state->pbrShaderProgram.uniform(
        "MVP", projection * view * transform.matrix()
    );

    state->pbrVAO.bind();
    state->car_mesh.draw(&state->pbrVBO);

    std::vector<vec2> wheel_positions = {
        vec2(-1, -1),
        vec2(1, -1),
        vec2(1, 1),
        vec2(-1, 1),
    };

    for (auto i = 0; i < 4; i++) {
        auto is_front = i < 2;
        auto pos = wheel_positions[i];
        auto wheel = Transform{
            .position = vec3((0.9 + is_front * 0.1) * pos.x, 0, 1.2 * pos.y),
            .rotation = vec3(
                0, -glm::radians(car.wheel_direction * is_front * 30.0f), 0
            ),
        };

        state->pbrShaderProgram.uniform(
            "MVP", projection * view * transform.matrix() * wheel.matrix()
        );
        state->wheel_mesh.draw(&state->pbrVBO);
    }

    state->white_texture.bind();
    state->pbrShaderProgram.uniform("MVP", projection * view);
    state->pbrVBO.data(&state->track_data, GL_STATIC_DRAW);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glDrawElements(
        GL_TRIANGLES, state->track_indices.size(), GL_UNSIGNED_INT, state->track_indices.data()
    );

    glDisable(GL_CULL_FACE);

    float gui_w = window_width / 3.0f;
    float gui_h = window_height / 3.0f;
    float cy = gui_h * 0.5f;

    if (state->in_title_menu) {
        drawRect(state, 0, 0, gui_w, gui_h, 0xE010151C);
        state->drawString("OPEN GL RACER", 0, cy - 32.0f, 0xFFFFFFFF, true, 0, -1);

        for (const auto& btn : state->title_buttons) {
            drawButton(state, btn);
        }
        return;
    }

    drawRect(state, 1, 1, 2 + 12 + 9 * 8 + 1, 2 + 3 * 8 + 1, 0x5F000000);

    state->drawString("X", 2, 2, 0xFFFF3F3F);
    state->drawString("Y", 2, 2 + 8, 0xFF3FFF3F);
    state->drawString("Z", 2, 2 + 16, 0xFF3F3FFF);
    state->drawString(
        std::format(
            "{:+09.3f}\n{:+09.3f}\n{:+09.3f}",
            car.position.x,
            car.position.y,
            car.position.z
        ),
        2 + 12,
        2
    );

    drawRect(state, 1, 4 + 24, 2 + 12 + 6 * 8 + 1, 5 + 7 * 8 + 1, 0x5F000000);

    state->drawString("X", 2, 5 + 24, 0xFF3FFFFF);
    state->drawString("Y", 2, 5 + 32, 0xFFFF3FFF);
    state->drawString("Z", 2, 5 + 40, 0xFFFFFF3F);
    state->drawString("W", 2, 5 + 48, 0xFFBFBFBF);
    state->drawString(
        std::format(
            "{:+06.3f}\n{:+06.3f}\n{:+06.3f}\n{:+06.3f}\n{:+}",
            car.orientation.x,
            car.orientation.y,
            car.orientation.z,
            car.orientation.w,
            car.jump_state
        ),
        2 + 12,
        5 + 24
    );

    state->drawString("T", 2, 96, 0xFFFF3F3F);
    state->drawString("S", 2, 96 + 8, 0xFFFF3F3F);

    state->drawString(
        std::format("{:.3f}\n{:.3f}", car.track_t, car.track_s),
        2 + 12,
        96,
        0xFFFFFFFF
    );

    if (state->in_pause_menu) {
        drawRect(state, 0, 0, gui_w, gui_h, 0xA0000000);
        state->drawString("MENU", 0, cy - 18.0f, 0xFFFFFFFF, true, 0, -1);

        for (const auto& btn : state->pause_buttons) {
            drawButton(state, btn);
        }
    }
}

class Controls {
  public:
    bool start;
    bool pause;
    bool next_frame;

    float horizontal;
    float vertical;

    float camera_horizontal;
    float camera_vertical;

    bool boost;
    bool jump;

    bool exit;

    static Controls read(GLFWwindow* window) {
        Controls result;

        result.start = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS) ||
                 (glfwGetKey(window, GLFW_KEY_KP_ENTER) == GLFW_PRESS);
        result.pause = glfwGetKey(window, GLFW_KEY_P);
        result.next_frame = glfwGetKey(window, GLFW_KEY_L);

        result.horizontal =
            glfwGetKey(window, GLFW_KEY_D) - glfwGetKey(window, GLFW_KEY_A);
        result.vertical =
            glfwGetKey(window, GLFW_KEY_W) - glfwGetKey(window, GLFW_KEY_S);

        result.camera_horizontal = glfwGetKey(window, GLFW_KEY_LEFT) -
                                   glfwGetKey(window, GLFW_KEY_RIGHT);
        result.camera_vertical =
            glfwGetKey(window, GLFW_KEY_UP) - glfwGetKey(window, GLFW_KEY_DOWN);

        result.boost = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT);
        result.jump = glfwGetKey(window, GLFW_KEY_SPACE);

        result.exit = glfwGetKey(window, GLFW_KEY_ESCAPE);

        for (int i = 0; i <= GLFW_JOYSTICK_LAST; i++) {
            auto present = glfwJoystickPresent(i);
            if (present) {
                int count;

                auto buttons = glfwGetJoystickButtons(i, &count);
                for (int j = 0; j < count; j++) {
                    std::println("button {} = {}", j, buttons[j]);
                }

                auto axes = glfwGetJoystickAxes(i, &count);
                for (int j = 0; j < count; j++) {
                    std::println("axis {} = {}", j, axes[j]);
                }

                result.jump = buttons[0];
                result.boost = buttons[1];

                result.horizontal = std::clamp(axes[0] * 2.0f, -1.0f, 1.0f);
                result.vertical = std::clamp(-axes[1] * 2.0f, -1.0f, 1.0f);
            }
        }

        return result;
    }
};

void update(GLFWwindow* window, GameState* state) {
    auto controls = Controls::read(window);

    if (controls.exit) {
        glfwSetWindowShouldClose(window, true);
        return;
    }

    float gx, gy;
    bool just_clicked = readMouseGui(window, state, gx, gy);

    bool start_just_pressed = controls.start && !state->start_prev_pressed;
    state->start_prev_pressed = controls.start;

    if (state->in_title_menu) {
        state->title_buttons = makeTitleMenuButtons(state->difficulty);
        for (auto& btn : state->title_buttons) {
            updateButton(btn, gx, gy);
        }

        if (start_just_pressed) {
            state->in_title_menu = false;
        } else if (just_clicked) {
            if (state->title_buttons[0].hovered) {
                state->in_title_menu = false;
            } else if (state->title_buttons[1].hovered) {
                state->difficulty = nextDifficulty(state->difficulty);
                state->title_buttons = makeTitleMenuButtons(state->difficulty);
                for (auto& btn : state->title_buttons) {
                    updateButton(btn, gx, gy);
                }
            }
        }
        return;
    }

    if (controls.pause) {
        if (!state->pause_prev_pressed) {
            state->in_pause_menu = !state->in_pause_menu;
        }
    }
    state->pause_prev_pressed = controls.pause;

    if (state->in_pause_menu) {
    state->pause_buttons = makePauseMenuButtons();
    for (auto& btn : state->pause_buttons) {
        updateButton(btn, gx, gy);
    }
    if (just_clicked) {
        if (state->pause_buttons[0].hovered) {
            state->in_pause_menu = false;
        } else if (state->pause_buttons[1].hovered) {
            glfwSetWindowShouldClose(window, true);
        }
    }
    return;
}

    bool skip_frame =
        state->in_pause_menu && !(controls.next_frame && !state->next_prev_pressed);
    state->next_prev_pressed = controls.next_frame;

    if (skip_frame)
        return;

    car.move(
        controls.vertical,
        controls.horizontal,
        controls.jump,
        controls.boost,
        state->track,
        difficultySpeedMultiplier(state->difficulty)
    );

    if (glfwGetKey(window, GLFW_KEY_R)) {
        car.orientation = quat();
    }

    updateCamera(controls.camera_vertical, true);

    for (auto& particle : state->particles) {
        particle.lifetime -= 1;
    }
    std::erase_if(state->particles, [](auto x) { return x.lifetime == 0; });
    state->particles.push_back({ car.position, vec3(0.1), 20 });
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
    window_width = width;
    window_height = height;
}