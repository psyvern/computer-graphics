#include "audio.hpp"
#include "constants.hpp"
#include "mesh.hpp"
#include "track.h"
#include "transform.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <glm/ext/scalar_constants.hpp>
#include <memory>
#include <numbers>

#include "assets.h"
#include "bezier.cpp"
#include "camera.hpp"
#include "car.hpp"
#include "collision.hpp"
#include "controls.hpp"
#include "font.cpp"

#include "gui.hpp"
#include "lighting.hpp"
#include "objects.hpp"
#include "obstacles.h"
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

void framebuffer_size_callback(GLFWwindow* window, int width, int height);

u32 window_width = 800;
u32 window_height = 600;

constexpr int MAX_TIRE_WALL_COUNT = 5;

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

int baseTireWallCount(Difficulty d) {
    switch (d) {
    case Difficulty::Easy:
        return 2;
    case Difficulty::Medium:
        return 3;
    case Difficulty::Hard:
        return 4;
    }
    return 3;
}

float baseObstacleSpacing(Difficulty d) {
    switch (d) {
    case Difficulty::Easy:
        return 60.0f;
    case Difficulty::Medium:
        return 50.0f;
    case Difficulty::Hard:
        return 38.0f;
    }
    return 50.0f;
}

float baseSpeedMultiplier(Difficulty d) {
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

float difficultySpeedMultiplier(Difficulty d) { return baseSpeedMultiplier(d); }

struct DynamicDifficultyParams {
    float speedMultiplier = 1.0f;
    float obstacleSpacing = 50.0f;
    int tireWallCount = 3;
};

DynamicDifficultyParams computeDynamicDifficulty(
    Difficulty d,
    float activePlayTime
) {
    const float t = std::max(0.0f, activePlayTime);

    constexpr float minSpacing = 16.0f;
    const float startSpacing = baseObstacleSpacing(d);
    const float obstacleSpacing =
        std::max(minSpacing, startSpacing - t * 0.45f);

    const int bonusWalls = static_cast<int>(t / 20.0f);
    const int tireWallCount =
        std::clamp(baseTireWallCount(d) + bonusWalls, 1, MAX_TIRE_WALL_COUNT);

    return DynamicDifficultyParams{
        .speedMultiplier = baseSpeedMultiplier(d),
        .obstacleSpacing = obstacleSpacing,
        .tireWallCount = tireWallCount,
    };
}

std::string formatChrono(float seconds) {
    const float clamped = std::max(0.0f, seconds);
    const int totalSeconds = static_cast<int>(clamped);
    const int minutes = totalSeconds / 60;
    const int secs = totalSeconds % 60;
    const int centiseconds =
        static_cast<int>((clamped - static_cast<float>(totalSeconds)) * 100.0f);
    return std::format("{:02d}:{:02d}.{:02d}", minutes, secs, centiseconds);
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

auto camera = Camera();
auto car = Car();

class GameState {
  public:
    u32 count = 0;
    float fps = 0;
    float gameplay_time = 0.0f;
    bool in_title_menu = true;
    bool in_pause_menu = false;
    bool track_dirty = true;

    ShaderProgram shaderProgramOrange;
    ShaderProgram shaderProgramYellow;

    Texture2D rainbow_texture = Texture2D::empty();
    Texture2D car_texture = Texture2D::empty();
    Texture2D track_texture = Texture2D::empty();
    Texture2D tire_texture = Texture2D::empty();

    GuiRenderer renderer;

    Mesh car_mesh;
    Mesh wheel_mesh;
    Mesh cube_mesh;
    Mesh sphere_mesh;

    Track track;
    std::vector<float> track_data;
    std::vector<u32> track_indices;

    std::vector<std::shared_ptr<Obstacle>> obstacles;
    SegmentObstacleSpawner obstacleSpawner{ {}, 0.0f, 1.0f };

    VAO VAOs[2] = { VAO::empty(), VAO::empty() };
    VAO meshVAO = VAO::empty();
    VAO trackVAO = VAO::empty();

    VBO VBO0 = VBO::empty();
    VBO VBO1 = VBO::empty();
    VBO meshVBO = VBO::empty();
    VBO trackVBO = VBO::empty();

    // The inputs of the last frame
    Controls controls;

    std::vector<Particle> particles;
    TrackGenerator gen;
    Difficulty difficulty = Difficulty::Medium;

    ShaderProgram litShaderProgram = ShaderProgram::empty();
    Lighting lighting = Lighting();

    AudioManager audio;
};

void applyDifficultyToSpawner(
    GameState& state,
    const DynamicDifficultyParams& params
) {
    state.obstacleSpawner.setSpacing(params.obstacleSpacing);
    state.obstacleSpawner.setTireWallCount(params.tireWallCount);
}

void resetRunWithSelectedDifficulty(
    GameState& state,
    const TrackProfile& profile
) {
    state.gameplay_time = 0.0f;
    state.obstacles.clear();

    const auto initialParams = computeDynamicDifficulty(state.difficulty, 0.0f);
    applyDifficultyToSpawner(state, initialParams);
    state.obstacleSpawner.reset();

    state.track = Track(profile);
    state.track.append(state.gen.next());
    state.obstacleSpawner.spawnForSegment(
        state.track.getLastPlacedSegment(),
        state.track.getProfile(),
        state.obstacles
    );
    state.track.append(state.gen.next());
    state.obstacleSpawner.spawnForSegment(
        state.track.getLastPlacedSegment(),
        state.track.getProfile(),
        state.obstacles
    );

    auto result = state.track.mesh(car.getCursor());
    state.track_data = std::get<0>(result);
    state.track_indices = std::get<1>(result);
    state.track_dirty = true;

    const auto& first = state.track.getFirstNode();
    car.setPosition(first.position);
    car.setOrientation(glm::quatLookAt(first.forward, first.tiltedUp));
    car.setSpeed(vec3(0.0f));
    // state.road = state.track.find_vertex(car.getPosition(), car.getCursor());
    camera.update(car);
}

void render(GameState* state);
void update(GLFWwindow* window, GameState& state, float dt);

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

    float halfWidth = 0.0f;
    for (const ProfilePoint& point : profile.getPoints()) {
        halfWidth = std::max(halfWidth, std::abs(point.position.x));
    }
    const float obstacleSpacing = baseObstacleSpacing(Difficulty::Medium);
    const int initialTireWallCount = baseTireWallCount(Difficulty::Medium);

    SegmentObstacleSpawner spawner = {
        {
         {
                .weight = 1.0f,
                .heightOffset = 0.25f,
                .wallCount = initialTireWallCount,
                .wallStep = 1.0f,
                .create =
                    [](auto pos, auto rot) {
                        return std::make_shared<BouncySphereObstacle>(
                            pos,
                            rot,
                            0.5f,
                            1.5f,
                            "assets/tires_stack.obj",
                            "assets/tires_stack.png"
                        );
                    },
            }, {
                .weight = 0.7f,
                .heightOffset = 0.0f,
                .wallCount = 1,
                .create =
                    [](auto pos, auto rot) {
                        return std::make_shared<BarrierBoxObstacle>(
                            pos,
                            glm::vec3(2.0f, 1.5f, 1.0f),
                            rot * glm::angleAxis(
                                      glm::radians(180.0f), glm::vec3(0, 1, 0)
                                  ),
                            0.25f,
                            "assets/cross_block.obj",
                            "assets/cross_block.png"
                        );
                    },
            },
            {
                .weight = 0.6f,
                .heightOffset = 0.02f,
                .wallCount = 1,
                .create =
                    [](auto pos, auto rot) {
                        return std::make_shared<BoosterObstacle>(
                            pos,
                            glm::vec3(2.4f, 0.15f, 4.4f),
                            rot * glm::angleAxis(
                                      glm::radians(180.0f), glm::vec3(0, 1, 0)
                                  ),
                            45.0f, // boostSpeed
                            0.65f, // boostDuration
                            20.0f, // accelRate
                            "assets/booster.obj",
                            "assets/booster.png"
                        );
                    },
            }
        },
        obstacleSpacing,
        halfWidth,
        0.5f,
        0.20f
    };

    std::vector<std::shared_ptr<Obstacle>> initialObstacles;

    auto track = Track(profile);
    track.append(gen.next());
    spawner.spawnForSegment(
        track.getLastPlacedSegment(), track.getProfile(), initialObstacles
    );
    track.append(gen.next());
    spawner.spawnForSegment(
        track.getLastPlacedSegment(), track.getProfile(), initialObstacles
    );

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

    std::string vertexLitShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/vertex_lit.glsl")
    );
    auto vertexLitShader = Shader::vertex(
        vertexLitShaderString.c_str(), vertexLitShaderString.size()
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

    std::string fragmentLitShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/fragment_lit.glsl")
    );
    auto fragmentLitShader = Shader::vertex(
        fragmentLitShaderString.c_str(), fragmentLitShaderString.size()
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

    state.litShaderProgram = ShaderProgram::loadProgram("assets/vertex_lit.glsl", "assets/fragment_lit.glsl");

    state.car_mesh =
        Mesh::read(path_utils::assetPath("assets/dominus.obj").string());
    state.wheel_mesh =
        Mesh::read(path_utils::assetPath("assets/simple_tire.obj").string());
    state.cube_mesh =
        Mesh::read(path_utils::assetPath("assets/cube.obj").string());
    state.sphere_mesh =
        Mesh::read(path_utils::assetPath("assets/sphere.obj").string());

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
    state.car_texture = Texture2D::read(
        path_utils::assetPath("assets/dominus.png").string()
    );
    state.track_texture = Texture2D::read(
        path_utils::assetPath("assets/rainbow_road.png").string(), false
    );
    state.tire_texture = Texture2D::read(
        path_utils::assetPath("assets/simple_tire.png").string()
    );
    state.renderer.white_texture =
        Texture2D::create(1, 1, assets::texture::WHITE);

    state.shaderProgramOrange.uniform("MVP", glm::mat4(1));
    state.renderer.shader.uniform("color", glm::vec4(1));

    state.track = track;
    state.gen = gen;
    state.obstacleSpawner = spawner;
    state.obstacles = std::move(initialObstacles);

    auto result = state.track.mesh(car.getCursor());
    state.track_data = std::get<0>(result);
    state.track_indices = std::get<1>(result);
    state.track_dirty = true;

    const auto& first = state.track.getFirstNode();
    car.loadParams(path_utils::assetPath("assets/config.yaml").string());
    car.setPosition(first.position);
    car.setOrientation(glm::quatLookAt(first.forward, first.tiltedUp));
    // state.road = state.track.find_vertex(car.getPosition(), car.getCursor());

    camera.loadParams(path_utils::assetPath("assets/config.yaml").string());
    camera.update(car);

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

    state.meshVAO = VAO::gen();
    state.meshVAO.bind();
    state.meshVAO.enableAttributeArray(0);
    state.meshVAO.enableAttributeArray(1);
    state.meshVAO.enableAttributeArray(2);
    state.meshVAO.enableAttributeArray(3);
    state.meshVBO = VBO::create(
        {
            { GL_FLOAT, 3 },
            { GL_FLOAT, 3 },
            { GL_FLOAT, 2 },
            { GL_FLOAT, 3 },
    }
    );

    state.trackVAO = VAO::gen();
    state.trackVAO.bind();
    state.trackVAO.enableAttributeArray(0);
    state.trackVAO.enableAttributeArray(1);
    state.trackVAO.enableAttributeArray(2);
    state.trackVAO.enableAttributeArray(3);
    state.trackVBO = VBO::create(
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
            state.fps = 1.0f / update_dt;

            state.count += 1;
            update(window, state, update_dt);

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
                Text("TIME:").color(0xFFCFCFCF),
                Text(formatChrono(state.gameplay_time)).color(0xFFFFE066)
            )
        )
            .padding(1)
            .bg(0x3F000000),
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
                            car.getPosition().x,
                            car.getPosition().y,
                            car.getPosition().z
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
                            car.getSpeed().x,
                            car.getSpeed().y,
                            car.getSpeed().z,
                            glm::length(car.getSpeed())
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
                            car.getOrientation().x,
                            car.getOrientation().y,
                            car.getOrientation().z,
                            car.getOrientation().w,
                            car.getJumpState()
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
                Text("CURVE:").color(0xFFCFCFCF),
                List::h(
                    List::v(Text("T\nS").color(0xFFFF3F3F)),
                    Text(
                        std::format(
                            "{:.3f}\n{:.3f}",
                            car.track_contact.t(),
                            car.track_contact.s() /
                                state.track.getProfile().getWidth()
                        )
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
                            [&] {
                                state.in_title_menu = false;
                                resetRunWithSelectedDifficulty(
                                    state, state.track.getProfile()
                                );
                            }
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
    const mat4 projection = glm::perspective(
        glm::radians(70.0f),
        static_cast<float>(window_width) / static_cast<float>(window_height),
        0.1f,
        100.0f
    );
    const mat4 view = camera.viewMatrix();
    const mat4 vp = projection * view;

    Transform transform = { glm::vec3(0, 1, -1) };
    state->shaderProgramOrange.use();
    state->shaderProgramOrange.uniform("MVP", vp * transform.matrix());
    state->VAOs[0].bind();
    glDrawArrays(GL_TRIANGLES, 0, 3);

    transform = Transform{
        .position = car.getPosition(),
        .scale = car.getScale(),
        .rotation = car.getOrientation(),
    };

    auto& lit = state->litShaderProgram;
    state->lighting.update(car);

    lit.use();

    lit.uniform("diffuse_texture", 0);
    lit.uniform("viewProj", projection * view);
    lit.uniform("viewPosition", camera.getPosition());
    lit.uniform("emissive", vec3(0.0f));

    state->lighting.upload(lit);

    state->car_texture.bind();
    state->meshVAO.bind();

    const glm::mat4 carModel = transform.matrix();

    state->lighting.uploadMaterial(state->litShaderProgram, materials::CAR);
    state->lighting.setModel(state->litShaderProgram, carModel);
    state->car_mesh.draw(state->meshVBO);

    static constexpr std::array<vec2, 4> wheel_positions = {
        vec2(-1, -1),
        vec2(1, -1),
        vec2(1, 1),
        vec2(-1, 1),
    };

    state->tire_texture.bind();
    const float steer_base = glm::radians(car.getWheelDirection() * 30.0f);

    for (int i = 0; i < 4; ++i) {
        const bool is_front = i < 2;
        const vec2 pos = wheel_positions[i];
        Transform wheel = {
            .position = vec3(
                (1.25f + (is_front ? 0.1f : 0.0f)) * pos.x,
                0.0f,
                1.7f * pos.y + 0.4f
            ),
            .rotation = vec3(
                0.0f,
                is_front ? -steer_base : 0.0f,
                0.0f
            ),
            .parent = &transform,
        };

        state->lighting.uploadMaterial(state->litShaderProgram, materials::CAR);
        state->lighting.setModel(state->litShaderProgram, wheel.matrix());
        state->wheel_mesh.draw(state->meshVBO);
    }

    // Obstacles dans la portée d'affichage
    const float carDistance = state->track.distanceAt(car.getCursor());

    state->meshVAO.bind();
    for (const auto& obstacle : state->obstacles) {
        if (std::abs(obstacle->getTrackDistance() - carDistance) >
            OBSTACLE_RENDER_RANGE) {
            continue;
        }

        Texture2D* collisionTex =
            obstacle->hasCollided() ? &state->rainbow_texture : nullptr;

        obstacle->draw(
            state->litShaderProgram,
            vp,
            state->meshVBO,
            collisionTex
        );
    }

    state->track_texture.bind();
    state->lighting.uploadMaterial(state->litShaderProgram, materials::ROAD);
    state->lighting.setModel(state->litShaderProgram, glm::mat4(1.0f));
    state->trackVAO.bind();
    if (state->track_dirty) {
        state->trackVBO.data(state->track_data, GL_STATIC_DRAW);
        state->track_dirty = false;
    }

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

void update(GLFWwindow* window, GameState& state, float dt) {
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

    const bool is_playing = !state.in_title_menu && !state.in_pause_menu;
    if (is_playing) {
        state.gameplay_time += dt;
    }

    const auto dynParams =
        computeDynamicDifficulty(state.difficulty, state.gameplay_time);
    applyDifficultyToSpawner(state, dynParams);

    unsigned int previousSegment = car.getCursor().segment;


    float activeBoostMultiplier = 1.0f;
    glm::vec3 speed = car.getSpeed();
    bool hasBoost = false;

    for (const auto& obstacle : state.obstacles) {
        if (auto* booster = dynamic_cast<BoosterObstacle*>(obstacle.get())) {
            if (booster->hasActiveBoost()) {
                booster->applyActiveBoost(speed, dt);
                activeBoostMultiplier = std::max(activeBoostMultiplier, 1.7f);
                hasBoost = true;
            }
        }
    }

    if (hasBoost) {
        car.setSpeed(speed);
    }

    car.move(
        controls,
        state.track,
        state.obstacles,
        state.audio,
        dynParams.speedMultiplier * activeBoostMultiplier
    );


    if (controls.reset) {
        car.respawn(state.track);
    }

    if (is_playing) {
        glm::vec3 speed = car.getSpeed();
        bool boosted = false;
        for (const auto& obstacle : state.obstacles) {
            if (auto* booster = dynamic_cast<BoosterObstacle*>(obstacle.get())) {
                if (booster->hasActiveBoost()) {
                    booster->applyActiveBoost(speed, dt);
                    boosted = true;
                }
            }
        }
        if (boosted) {
            car.setSpeed(speed);
        }
    }

    if (car.getCursor().segment != previousSegment &&
        state.track.updateTrack(
            previousSegment, car.getCursor().segment, state.gen.next()
        )) {
        auto result = state.track.mesh(car.getCursor());
        state.track_data = std::get<0>(result);
        state.track_indices = std::get<1>(result);
        state.track_dirty = true;

        state.obstacleSpawner.spawnForSegment(
            state.track.getLastPlacedSegment(),
            state.track.getProfile(),
            state.obstacles
        );
    }

    const float carDistance = state.track.distanceAt(car.getCursor());

    // Delete obstacles that are outside the rendering range (won't appear again
    // when driving backwards)
    std::erase_if(state.obstacles, [&](const auto& obstacle) {
        return obstacle->getTrackDistance() <
               carDistance - OBSTACLE_RENDER_RANGE;
    });

    // state.road = state.track.locate(car.getPosition(), car.getCursor());
    camera.update(car);

    for (auto& particle : state.particles) {
        particle.lifetime -= 1;
    }
    std::erase_if(state.particles, [](auto x) { return x.lifetime == 0; });
    state.particles.push_back({ car.getPosition(), vec3(0.1), 20 });
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
    window_width = width;
    window_height = height;
}
