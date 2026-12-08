#include "constants.hpp"
#include <algorithm>
#include <cstdlib>
#include <glm/ext/scalar_constants.hpp>
#include <memory>
#include <numbers>
#define GLM_ENABLE_EXPERIMENTAL
#define STB_IMAGE_IMPLEMENTATION

#include "assets.h"
#include "bezier.cpp"
#include "collision.hpp"
#include "controls.hpp"
#include "font.cpp"
#include "glm_ext.hpp"
#include "gui.hpp"
#include "objects.cpp"
#include "path_utils.hpp"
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

    void draw(VBO& vbo) {
        vbo.data(data, GL_STATIC_DRAW);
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
    vec3 position;
    vec3 scale = vec3(1);
    quat rotation;

    glm::mat4 matrix() {
        auto t = glm::translate(mat4(1), position);
        auto r = glm::toMat4(rotation);
        auto s = glm::scale(mat4(1), scale);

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
    case Difficulty::Easy:
        return "DIFFICULTY: EASY";
    case Difficulty::Medium:
        return "DIFFICULTY: MEDIUM";
    case Difficulty::Hard:
        return "DIFFICULTY: HARD";
    }
    return "DIFFICULTY: MEDIUM";
}

float difficultySpeedMultiplier(Difficulty d) {
    switch (d) {
    case Difficulty::Easy:
        return 1.0f;
    case Difficulty::Medium:
        return 1.5f;
    case Difficulty::Hard:
        return 2.0f;
    }
    return 1.5f;
}

Difficulty nextDifficulty(Difficulty d) {
    switch (d) {
    case Difficulty::Easy:
        return Difficulty::Medium;
    case Difficulty::Medium:
        return Difficulty::Hard;
    case Difficulty::Hard:
        return Difficulty::Easy;
    }
    return Difficulty::Hard;
}

struct Obstacle {
    std::shared_ptr<Collider> collider;
    bool collision = false;
};

class Car {
  public:
    vec3 position = vec3(0, 0, -7.5);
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
        Controls controls,
        const Track& track,
        std::vector<Obstacle>& obstacles,
        float speed_multiplier = 1.5f
    ) {
        auto is_turning = controls.horizontal != 0.0f;

        // speed_multiplier defined by difficulty
        auto max_speed = (controls.boost ? MAX_BOOST_SPEED : MAX_SPEED) *
                         (is_turning ? TURN_SPEED_MULTIPLIER : 1) *
                         speed_multiplier;

        if (on_floor) {
            wheel_direction = controls.horizontal;
        } else {
            wheel_direction = 0;
        }

        float yaw = 0;
        float pitch = 0;
        float roll = 0;

        if (rotation_speed == vec2(0)) {
            if (on_floor) {
                yaw -= controls.horizontal * controls.vertical *
                       glm::radians(TURN_SPEED);
            } else {
                if (controls.boost) {
                    roll -=
                        controls.horizontal * glm::radians(AIR_ROTATION_SPEED);
                } else {
                    yaw -=
                        controls.horizontal * glm::radians(AIR_ROTATION_SPEED);
                }
                pitch -= controls.vertical * glm::radians(AIR_ROTATION_SPEED);
            }
        }

        if (on_floor) {
            auto front = this->orientation * vec3(0, 0, -1);
            auto acceleration =
                (controls.boost ? BOOST_ACCELERATION : ACCELERATION) *
                (is_turning ? TURN_SPEED_MULTIPLIER : 1);
            speed += controls.vertical * acceleration * front;

            auto speed_magnitude = glm::length(speed);
            if (speed_magnitude > 0.0f) {
                if (speed_magnitude < DRAG) {
                    speed = vec3(0);
                } else {
                    speed -= DRAG * glm::normalize(speed);
                }
            }

            // This is already horizontal, since we're on the floor
            speed = max_length(speed, max_speed);
        }

        auto front = this->front();

        if (controls.jump && !space_last_pressed) {
            if (on_floor) {
                speed += this->orientation * vec3(0, 1, 0) * JUMP_FORCE;
                on_floor = false;
            } else {
                auto right = glm::cross(front, { 0, 1, 0 });

                if (jump_state == 1) {
                    rotation_speed =
                        vec2(-controls.horizontal, -controls.vertical);
                    if (rotation_speed != vec2(0)) {
                        jump_state = -FLIP_TIME;
                        rotation_speed = glm::normalize(rotation_speed);
                        speed = FLIP_SPEED * (front * controls.vertical +
                                                 right * controls.horizontal);
                    } else {
                        auto up = orientation * vec3(0, 1, 0);
                        speed = up * JUMP_FORCE;
                    }
                }
            }
        }

        space_last_pressed = controls.jump;

        if (jump_state < 0) {
            roll += 2.0f * pi / FLIP_TIME * rotation_speed.x;
            pitch += 2.0f * pi / FLIP_TIME * rotation_speed.y;
            jump_state += 1;

            if (jump_state == 0)
                rotation_speed = glm::vec2(0);
        } else {
            if (!on_floor)
                speed -= surface_up * GRAVITY;
        }

        orientation = offsetOrientation(orientation, vec3(0, 1, 0), yaw);
        orientation = offsetOrientation(orientation, vec3(1, 0, 0), pitch);
        orientation = offsetOrientation(orientation, vec3(0, 0, 1), roll);

        position += speed;

        CollisionEntity target = {
            position,
            speed,
            orientation,
            scale.x * CAR_SIZE,
        };

        auto cumulative_position = vec3(0);
        auto cumulative_speed = vec3(0);

        for (auto& obstacle : obstacles) {
            auto collision = obstacle.collider->collide(target);

            obstacle.collision = collision.has_value();

            if (collision) {
                cumulative_position += collision->position - target.position;
                cumulative_speed += collision->speed - target.speed;
                // orientation =
                //     glm::rotation(vec3(0, 0, -1), collision->rotation);
            }
        }

        position += cumulative_position;
        speed += cumulative_speed;

        auto road = track.find_vertex(this->position, track_cursor);
        surface_up = road.up_original;

        on_floor = on_floor || road.distance < 1e-3f;
        track_t = road.t;
        track_s = road.s;

        if (on_floor) {
            auto forward = this->orientation * vec3(0, 0, -1);
            auto left = glm::cross(road.up, forward);
            forward = glm::cross(left, road.up);

            this->position = road.position;
            this->orientation = glm::quatLookAt(forward, road.up);
            // this->speed = vec3(0);
            rotation_speed = vec2(0);
            jump_state = 1;
        }
    }
};

auto camera = Camera();
auto car = Car();

class GameState {
  public:
    u32 count = 0;
    float fps = 0;
    bool in_title_menu = true;
    bool in_pause_menu = false;

    ShaderProgram pbrShaderProgram;
    ShaderProgram shaderProgramOrange;
    ShaderProgram shaderProgramYellow;

    Texture2D rainbow_texture = Texture2D::empty();
    Texture2D car_texture = Texture2D::empty();
    Texture2D track_texture = Texture2D::empty();

    GuiRenderer renderer;

    Mesh car_mesh;
    Mesh wheel_mesh;
    Mesh cube_mesh;
    Mesh sphere_mesh;
    Mesh cross_block_mesh;

    Track track;
    std::vector<float> track_data;
    std::vector<u32> track_indices;

    std::vector<Obstacle> obstacles;

    VAO VAOs[2] = { VAO::empty(), VAO::empty() };
    VAO pbrVAO = VAO::empty();

    VBO VBO0 = VBO::empty();
    VBO VBO1 = VBO::empty();
    VBO pbrVBO = VBO::empty();

    // The inputs of the last frame
    Controls controls;

    std::vector<Particle> particles;
    TrackGenerator gen;
    Difficulty difficulty = Difficulty::Medium;
};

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

    auto offset = camera_vertical == 0 ? glm::normalize(vec3(0, 0.5, 0) + front)
                  : camera_vertical > 0 ? vec3(0, 1, 0)
                                        : front;

    camera.position = car.position + vec3(0, 0.25, 0) + offset;

    offset = camera_vertical > 0 ? vec3(0, 0.5, 0) - front * 0.1f
                                 : vec3(0, 0.25, 0) - front * 0.5f;

    camera.target = car.position + offset;
}

void render(GameState* state);
void update(GLFWwindow* window, GameState& state);

float get_scale() {
    auto env = std::getenv("SCALE");
    if (env == nullptr)
        return 1;

    auto scale = std::stof(env, nullptr);
    if (scale == 0)
        return 1;

    return scale;
}

int main() {
    auto profile = TrackProfile::fromFile(
        path_utils::assetPath("assets/profile.txt").string(), 16
    );

    TrackGenerator gen = TrackGenerator::fromDirectory(
        path_utils::assetPath("assets/segments").string()
    );
    auto track = Track(profile);
    track.append(gen.segments[1]);
    track.append(gen.next());

#if defined(__linux__)
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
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

    std::string vertexShaderString =
        path_utils::loadTextFile(path_utils::assetPath("assets/vertex.glsl"));
    auto vertexShader =
        Shader::vertex(vertexShaderString.c_str(), vertexShaderString.size());

    std::string vertexPbrShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/vertex_pbr.glsl")
    );
    auto vertexPbrShader = Shader::vertex(
        vertexPbrShaderString.c_str(), vertexPbrShaderString.size()
    );

    std::string fragmentShaderString =
        path_utils::loadTextFile(path_utils::assetPath("assets/fragment.glsl"));
    auto fragmentShader = Shader::fragment(
        fragmentShaderString.c_str(), fragmentShaderString.size()
    );

    std::string fragment1ShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/fragment1.glsl")
    );
    auto fragment1Shader = Shader::fragment(
        fragment1ShaderString.c_str(), fragment1ShaderString.size()
    );

    std::string fragmentPbrShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/fragment_pbr.glsl")
    );
    auto fragmentPbrShader = Shader::fragment(
        fragmentPbrShaderString.c_str(), fragmentPbrShaderString.size()
    );

    std::string vertexGuiShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/vertex_gui.glsl")
    );
    auto vertexGuiShader = Shader::vertex(
        vertexGuiShaderString.c_str(), vertexGuiShaderString.size()
    );

    std::string fragmentGuiShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/fragment_gui.glsl")
    );
    auto fragmentGuiShader = Shader::fragment(
        fragmentGuiShaderString.c_str(), fragmentGuiShaderString.size()
    );

    GameState state = {
        .pbrShaderProgram =
            ShaderProgram::create({ &vertexPbrShader, &fragmentPbrShader }),
        .shaderProgramOrange =
            ShaderProgram::create({ &vertexShader, &fragmentShader }),
        .shaderProgramYellow =
            ShaderProgram::create({ &vertexShader, &fragment1Shader }),

        .renderer = {
            .monitor_scale = vec2(get_scale()),
            .shader = ShaderProgram::create(
                {
                    &vertexGuiShader,
                    &fragmentGuiShader,
                }
            ),
            .font_texture = fontTexture(),
            .window = window,
            .cursors = {
                glfwCreateStandardCursor(GLFW_HAND_CURSOR)
            },
        },
    };
    state.car_mesh =
        Mesh::read(path_utils::assetPath("assets/car.obj").string());
    state.wheel_mesh =
        Mesh::read(path_utils::assetPath("assets/wheel.obj").string());
    state.cube_mesh =
        Mesh::read(path_utils::assetPath("assets/cube.obj").string());
    state.sphere_mesh =
        Mesh::read(path_utils::assetPath("assets/sphere.obj").string());
    state.cross_block_mesh =
        Mesh::read(path_utils::assetPath("assets/cross_block_2.obj").string());

    state.rainbow_texture = Texture2D::from_fn(
        9,
        3,
        [](u32 x, u32 y) -> std::array<u8, 4> {
            u8 r = y * 127;
            u8 g = (x / 3) * 127;
            u8 b = (x % 3) * 127;
            return { r, g, b, 0xFF };
        },
        true
    );
    state.car_texture =
        Texture2D::read(path_utils::assetPath("assets/car.png").string());
    state.track_texture = Texture2D::read(
        path_utils::assetPath("assets/rainbow_road.png").string(), false
    );
    state.renderer.white_texture =
        Texture2D::create(1, 1, assets::texture::WHITE);

    state.shaderProgramOrange.uniform("MVP", glm::mat4(1));
    state.renderer.shader.uniform("color", glm::vec4(1));

    state.track = track;
    state.gen = gen;

    auto result = state.track.mesh(car.track_cursor);
    state.track_data = std::get<0>(result);
    state.track_indices = std::get<1>(result);

    const auto& first = state.track.getFirstNode();
    car.position = first.position;
    car.orientation = glm::quatLookAt(first.forward, first.tiltedUp);
    camera.yaw = car.yaw();
    updateCamera(0.0f, false);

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

    state.renderer.vao = VAO::gen();
    state.renderer.vao.enableAttributeArray(0);
    state.renderer.vao.enableAttributeArray(1);

    state.renderer.vbo = VBO::create(
        {
            { GL_FLOAT, 2 },
            { GL_FLOAT, 2 },
    }
    );

    // Create ring of bouncy spheres and a tall box
    {
        std::array positions = {
            vec3(0, 0, -5),
            vec3(0, 0, -10),
            vec3(2.5, 0, -7.5),
            vec3(-2.5, 0, -7.5),
        };
        auto center = vec3(0, 0, -20);
        auto radius = 2.5f;
        int amount = 24;

        for (auto i = 0; i < amount; i++) {
            auto angle = (f32) i / (f32) amount * glm::pi<f32>() * 2;
            auto position =
                vec3(glm::sin(angle), 0, glm::cos(angle)) * radius + center;
            // state.obstacles.push_back(
            //     { std::make_shared<Sphere>(
            //         Sphere(position, (i == 0) ? 0.5f : 0.5f, 1.5f)
            //     ) }
            // );
        }

        state.obstacles.push_back(
            { std::make_shared<Box2>(Box2(
                vec3(0, 0, -40),
                vec3(2, 2, 2),
                quat(vec3(0, glm::radians(45.0f), 0)),
                0.25f
            )) }
        );
    }

    const f32 FRAME_TIME = 1.0f / MAX_FPS;

    float last_time = glfwGetTime();
    float last_update_time = glfwGetTime();
    float accumulated_time = 0.0f;

    while (!glfwWindowShouldClose(window)) {
        float current_time = glfwGetTime();
        float dt = current_time - last_time;
        last_time = current_time;
        accumulated_time += dt;

        glfwPollEvents();

        if (accumulated_time >= FRAME_TIME) {
            float update_dt = current_time - last_update_time;
            last_update_time = current_time;
            accumulated_time = 0.0f;
            state.fps = 1.0f / update_dt;

            state.count += 1;
            state.count %= 512;
            update(window, state);

            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            render(&state);

            glfwSwapBuffers(window);
        }
    }

    glfwTerminate();

    return 0;
}

void game_gui(GameState& state, GuiRenderer& renderer, vec2 window_size) {
    auto transform = mat3(1);
    transform = glm::translate(transform, vec2(-1, +1));
    transform = glm::scale(transform, vec2(+1, -1));
    transform = glm::scale(transform, 2.0f * renderer.scale / window_size);

    auto previous_cursor = renderer.cursor;
    renderer.cursor = Cursor::Normal;

    GuiContext context = {
        renderer,
        window_size / renderer.scale,
        vec2(0),
        transform,
    };

    auto result = List::v(
        Container(
            List::v(
                Text("POS:").color(0xFFCFCFCF),
                List::h(
                    List::v(
                        Text("X").color(0xFFFF3F3F),
                        Text("Y").color(0xFF3FFF3F),
                        Text("Z").color(0xFF3F3FFF)
                    ),
                    Text(
                        std::format(
                            "{:+09.3f}\n{:+09.3f}\n{:+09.3f}",
                            car.position.x,
                            car.position.y,
                            car.position.z
                        )
                    )
                )
                    .spacing(4)
            )
        )
            .padding(1)
            .bg(0x3F000000),
        Container(
            List::v(
                Text("SPEED:").color(0xFFCFCFCF),
                List::h(
                    List::v(
                        Text("X").color(0xFF3FFFFF),
                        Text("Y").color(0xFFFF3FFF),
                        Text("Z").color(0xFFFFFF3F)
                    ),
                    Text(
                        std::format(
                            "{:+06.3f}\n{:+06.3f}\n{:+06.3f}\n{:+06.3f}",
                            car.speed.x,
                            car.speed.y,
                            car.speed.z,
                            glm::length(car.speed)
                        )
                    )
                )
                    .spacing(4)
            )
        )
            .padding(1)
            .bg(0x3F000000),
        Container(
            List::v(
                Text("ROT:").color(0xFFCFCFCF),
                List::h(
                    List::v(
                        Text("X").color(0xFF3FFFFF),
                        Text("Y").color(0xFFFF3FFF),
                        Text("Z").color(0xFFFFFF3F),
                        Text("W").color(0xFFBFBFBF)
                    ),
                    Text(
                        std::format(
                            "{:+06.3f}\n{:+06.3f}\n{:+06.3f}\n{:+06.3f}\n{:+}",
                            car.orientation.x,
                            car.orientation.y,
                            car.orientation.z,
                            car.orientation.w,
                            car.jump_state
                        )
                    )
                )
                    .spacing(4)
            )
        )
            .padding(1)
            .bg(0x3F000000),
        Container(
            List::v(
                Text("CURVEì:").color(0xFFCFCFCF),
                List::h(
                    List::v(Text("T\nS").color(0xFFFF3F3F)),
                    Text(
                        std::format("{:.3f}\n{:.3f}", car.track_t, car.track_s)
                    )
                )
                    .spacing(4)
            )
        )
            .padding(1)
            .bg(0x3F000000),

        Container(
            List::h(
                Text(std::format("{:.2f}", state.fps)),
                Text("FPS").color(0xFFCFCFCF)
            )
                .spacing(4)
        )
            .padding(1)
            .bg(0x3F000000)
    )
                      .spacing(4);

    glDepthMask(false);
    result.render(context);

    if (state.in_title_menu) {
        auto result = Container(
            List::h()
                .space()
                .child(
                    List::v()
                        .space()
                        .child(Text("OPEN GL RACER").scale(vec2(2)))
                        .space()
                        .child(Button(
                            Text("PLAY").bounded({ 72, 18 }),
                            [&] { state.in_title_menu = false; }
                        ).hover_bg(0xFF3A7BD5))
                        .child(Button(
                            Text(difficultyLabel(state.difficulty))
                                .bounded({ 152, 18 }),
                            [&] {
                                state.difficulty =
                                    nextDifficulty(state.difficulty);
                            }
                        ).hover_bg(0xFFD9822B))
                        .space()
                        .align(Alignment::Center)
                        .spacing(8)
                )
                .space()
        )
                          .bg(0xE010151C);

        result.render(context);
    }

    if (state.in_pause_menu) {
        auto result = Container(
            List::h()
                .space()
                .child(
                    List::v()
                        .space()
                        .child(Text("MENU"))
                        .space()
                        .child(Button(
                            Text("RESUME").bounded({ 76, 18 }),
                            [&] { state.in_pause_menu = false; }
                        ).hover_bg(0xFF3A7BD5))
                        .child(Button(
                            Text("QUIT GAME").bounded({ 96, 18 }),
                            [&] {
                                glfwSetWindowShouldClose(renderer.window, true);
                            }
                        ).hover_bg(0xFFB8333A))
                        .space()
                        .align(Alignment::Center)
                        .spacing(8)
                )
                .space()
        )
                          .bg(0xE010151C);

        result.render(context);
    }

    if (renderer.cursor != previous_cursor) {
        GLFWcursor* cursor;
        switch (renderer.cursor) {
        case Normal:
            cursor = NULL;
            break;
        case Hand:
            cursor = renderer.cursors[0];
            break;
        }

        glfwSetCursor(renderer.window, cursor);
    }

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
        vec3(
            0,
            0,
            ((float) state->count) / 512.0f * 2.0f * static_cast<float>(pi)
        ),
    };

    state->shaderProgramYellow.use();
    state->shaderProgramYellow.uniform(
        "MVP", projection * view * transform.matrix()
    );

    state->renderer.white_texture.bind();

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
    state->car_mesh.draw(state->pbrVBO);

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
        state->wheel_mesh.draw(state->pbrVBO);
    }

    for (auto& obstacle : state->obstacles) {
        (obstacle.collision ? state->rainbow_texture
                            : state->renderer.white_texture)
            .bind();

        if (auto collider =
                std::dynamic_pointer_cast<Sphere>(obstacle.collider)) {
            Transform transform = {
                collider->position,
                vec3(collider->radius),
            };

            state->pbrShaderProgram.uniform(
                "MVP", projection * view * transform.matrix()
            );
            state->sphere_mesh.draw(state->pbrVBO);
        }

        if (auto collider = std::dynamic_pointer_cast<Box>(obstacle.collider)) {
            Transform transform = {
                collider->position,
                collider->size / 2.0f,
                collider->orientation,
            };

            state->pbrShaderProgram.uniform(
                "MVP", projection * view * transform.matrix()
            );
            state->cross_block_mesh.draw(state->pbrVBO);
        }

        if (auto collider =
                std::dynamic_pointer_cast<Box2>(obstacle.collider)) {
            Transform transform = {
                collider->position,
                collider->size / 2.0f,
                collider->orientation,
            };

            state->pbrShaderProgram.uniform(
                "MVP", projection * view * transform.matrix()
            );
            state->cube_mesh.draw(state->pbrVBO);
        }
    }

    state->track_texture.bind();
    state->pbrShaderProgram.uniform("MVP", projection * view);
    state->pbrVBO.data(state->track_data, GL_STATIC_DRAW);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glDrawElements(
        GL_TRIANGLES,
        state->track_indices.size(),
        GL_UNSIGNED_INT,
        state->track_indices.data()
    );

    glDisable(GL_CULL_FACE);

    game_gui(*state, state->renderer, vec2(window_width, window_height));
}

void update(GLFWwindow* window, GameState& state) {
    auto controls = Controls::read(window);

    if (controls.exit) {
        glfwSetWindowShouldClose(window, true);
        return;
    }

    if (controls.scale_change != 0 &&
        controls.scale_change != state.controls.scale_change) {
        state.renderer.scale = std::clamp(
            state.renderer.scale + controls.scale_change, 1.0f, 8.0f
        );
    }

    if (controls.scale_reset) {
        state.renderer.scale = 3.0f;
    }

    {
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        state.renderer.mouse =
            vec2(x, y) * state.renderer.monitor_scale / state.renderer.scale;
    }

    state.renderer.press = controls.mouse_left && !state.controls.mouse_left;

    if (controls.pause && !state.controls.pause && !state.in_title_menu) {
        state.in_pause_menu = !state.in_pause_menu;
    }

    bool skip_frame = state.in_pause_menu &&
                      !(controls.next_frame && !state.controls.next_frame);

    state.controls = controls;

    if (skip_frame)
        return;

    unsigned int previousSegment = car.track_cursor.segment;

    car.move(
        controls,
        state.track,
        state.obstacles,
        difficultySpeedMultiplier(state.difficulty)
    );

    if (car.track_cursor.segment != previousSegment &&
        state.track.updateTrack(
            previousSegment, car.track_cursor.segment, state.gen.next()
        )) {
        auto result = state.track.mesh(car.track_cursor);
        state.track_data = std::get<0>(result);
        state.track_indices = std::get<1>(result);
    }

    if (glfwGetKey(window, GLFW_KEY_R)) {
        car.orientation = quat();
        car.position = vec3(0, 0, -20);
        car.speed = vec3(0);
    }

    updateCamera(controls.camera_vertical, true);

    for (auto& particle : state.particles) {
        particle.lifetime -= 1;
    }
    std::erase_if(state.particles, [](auto x) { return x.lifetime == 0; });
    state.particles.push_back({ car.position, vec3(0.1), 20 });
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
    window_width = width;
    window_height = height;
}
