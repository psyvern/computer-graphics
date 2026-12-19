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
#include "glm_format.cpp"
#include "gui.hpp"
#include "objects.cpp"
#include "track.cpp"
#include "types.h"
#include "path_utils.hpp"
#include "car.hpp"
#include "camera.hpp"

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
            const aiMesh* mesh = scene->mMeshes[i];
            const uint32_t baseVertex = static_cast<uint32_t>(data.size() / 11);

            for (unsigned int j = 0; j < mesh->mNumVertices; j++) {
                const aiVector3D position = mesh->mVertices[j];
                const aiVector3D normal =
                    mesh->HasNormals() ? mesh->mNormals[j]
                                       : aiVector3D(0.0f, 1.0f, 0.0f);
                const aiVector3D texture =
                    mesh->HasTextureCoords(0) ? mesh->mTextureCoords[0][j]
                                              : aiVector3D(0.0f, 0.0f, 0.0f);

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

            for (unsigned int j = 0; j < mesh->mNumFaces; j++) {
                const aiFace face = mesh->mFaces[j];
                if (face.mNumIndices < 3) {
                    continue;
                }
                indices.push_back(baseVertex + face.mIndices[0]);
                indices.push_back(baseVertex + face.mIndices[1]);
                indices.push_back(baseVertex + face.mIndices[2]);
            }
        }

        return Mesh{
            std::move(data),
            std::move(indices),
        };
    }

    void draw(VBO& vbo) {
        vbo.data(data, GL_STATIC_DRAW);
        glDrawElements(
            GL_TRIANGLES,
            static_cast<GLsizei>(indices.size()),
            GL_UNSIGNED_INT,
            indices.data()
        );
    }
};

void framebuffer_size_callback(GLFWwindow* window, int width, int height);

u32 window_width = 800;
u32 window_height = 600;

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

#include "obstacles.h"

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

float difficultySpeedMultiplier(Difficulty d) {
    return baseSpeedMultiplier(d);
}

struct DynamicDifficultyParams {
    float speedMultiplier = 1.0f;
    float obstacleSpacing = 50.0f;
    int tireWallCount = 3;
};

DynamicDifficultyParams computeDynamicDifficulty(Difficulty d, float activePlayTime) {
    const float t = std::max(0.0f, activePlayTime);

    const float speedMultiplier = baseSpeedMultiplier(d) + t * 0.025f;

    constexpr float minSpacing = 16.0f;
    const float startSpacing = baseObstacleSpacing(d);
    const float obstacleSpacing = std::max(minSpacing, startSpacing - t * 0.45f);

    const int bonusWalls = static_cast<int>(t / 20.0f);
    const int tireWallCount =
        std::clamp(baseTireWallCount(d) + bonusWalls, 1, MAX_TIRE_WALL_COUNT);

    return DynamicDifficultyParams{
        .speedMultiplier = speedMultiplier,
        .obstacleSpacing = obstacleSpacing,
        .tireWallCount = tireWallCount,
    };
}

std::string formatChrono(float seconds) {
    const float clamped = std::max(0.0f, seconds);
    const int totalSeconds = static_cast<int>(clamped);
    const int minutes = totalSeconds / 60;
    const int secs = totalSeconds % 60;
    const int centiseconds = static_cast<int>((clamped - static_cast<float>(totalSeconds)) * 100.0f);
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

    Track track;
    FindVertexResult road{};
    std::vector<float> track_data;
    std::vector<u32> track_indices;

    std::vector<std::shared_ptr<Obstacle>> obstacles;
    SegmentObstacleSpawner obstacleSpawner{ {}, 0.0f, 1.0f };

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

void applyDifficultyToSpawner(GameState& state, const DynamicDifficultyParams& params) {
    state.obstacleSpawner.setSpacing(params.obstacleSpacing);
    state.obstacleSpawner.setTireWallCount(params.tireWallCount);
}

void resetRunWithSelectedDifficulty(GameState& state, const TrackProfile& profile) {
    state.gameplay_time = 0.0f;
    state.obstacles.clear();

    const auto initialParams = computeDynamicDifficulty(state.difficulty, 0.0f);
    applyDifficultyToSpawner(state, initialParams);
    state.obstacleSpawner.reset();

    state.track = Track(profile);
    state.track.append(state.gen.next());
    state.obstacleSpawner.spawnForSegment(
        state.track.getLastPlacedSegment(), state.track.getProfile(), state.obstacles
    );
    state.track.append(state.gen.next());
    state.obstacleSpawner.spawnForSegment(
        state.track.getLastPlacedSegment(), state.track.getProfile(), state.obstacles
    );

    auto result = state.track.mesh(car.getCursor());
    state.track_data = std::get<0>(result);
    state.track_indices = std::get<1>(result);

    const auto& first = state.track.getFirstNode();
    car.setPosition(first.position);
    car.setOrientation(glm::quatLookAt(first.forward, first.tiltedUp));
    car.setSpeed(vec3(0.0f));
    state.road = state.track.find_vertex(car.getPosition(), car.getCursor());
    camera.update(car, state.road);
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

    SegmentObstacleSpawner spawner(
        {
            ObstacleBlueprint{
                .weight = 1.0f,
                .heightOffset = 0.25f,
                .wallCount = initialTireWallCount,
                .wallStep = 1.0f,
                .create = [](const glm::vec3& pos, const glm::quat& rot) {
                    return std::make_shared<BouncySphereObstacle>(
                        pos, rot, 0.5f, 1.5f, 1.25f,
                        "assets/tires_stack.obj",
                        "assets/tires_stack.png"
                    );
                },
            },
            ObstacleBlueprint{
                .weight = 0.7f,
                .heightOffset = 0.0f,
                .wallCount = 1,
                .create = [](const glm::vec3& pos, const glm::quat& rot) {
                    return std::make_shared<BarrierBoxObstacle>(
                        pos, glm::vec3(2.0f, 1.5f, 1.0f), 
                        rot * glm::angleAxis(glm::radians(180.0f), glm::vec3(0, 1, 0)), 0.25f, 0.7f,
                        "assets/cross_block.obj",
                        "assets/cross_block.png"
                    );
                },
            },
        },
        obstacleSpacing,
        halfWidth,
        0.5f,
        0.20f
    );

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

    std::string vertexShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/vertex.glsl")
    );
    auto vertexShader = Shader::vertex(
        vertexShaderString.c_str(), vertexShaderString.size()
    );

    std::string vertexPbrShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/vertex_pbr.glsl")
    );
    auto vertexPbrShader = Shader::vertex(
        vertexPbrShaderString.c_str(), vertexPbrShaderString.size()
    );

    std::string fragmentShaderString = path_utils::loadTextFile(
        path_utils::assetPath("assets/fragment.glsl")
    );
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
        path_utils::assetPath("assets/car.png").string()
    );
    state.track_texture = Texture2D::read(
        path_utils::assetPath("assets/rainbow_road.png").string(), false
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

    const auto& first = state.track.getFirstNode();
    car.setPosition(first.position);
    car.setOrientation(glm::quatLookAt(first.forward, first.tiltedUp));
    state.road = state.track.find_vertex(car.getPosition(), car.getCursor());

    camera.loadParams(path_utils::assetPath("assets/config.yaml"));
    camera.update(car, state.road);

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
            state.count %= 512;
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

    const auto dynParams =
        computeDynamicDifficulty(state.difficulty, state.gameplay_time);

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
                        std::format("{:.3f}\n{:.3f}", state.road.t, state.road.s)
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
    auto projection = glm::perspective(
        glm::radians(70.0f), (float) window_width / window_height, 0.1f, 100.0f
    );

    auto view = camera.viewMatrix();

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
        vec3(0, 0, ((float) state->count) / 512.0f * 2.0f * static_cast<float>(pi)),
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
        car.getPosition(),
        car.getScale(),
        car.getOrientation(),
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
                0, -glm::radians(car.getWheelDirection() * is_front * 30.0f), 0
            ),
        };

        state->pbrShaderProgram.uniform(
            "MVP", projection * view * transform.matrix() * wheel.matrix()
        );
        state->wheel_mesh.draw(state->pbrVBO);
    }

    const glm::mat4 vp = projection * view;
    const float carDistance = state->track.distanceAt(car.getCursor());

    for (const auto& obstacle : state->obstacles) {
        if (std::abs(obstacle->getTrackDistance() - carDistance) > OBSTACLE_RENDER_RANGE) continue;

        Texture2D* collisionTex =
            obstacle->hasCollided() ? &state->rainbow_texture : nullptr;

        obstacle->draw(
            state->pbrShaderProgram,
            vp,
            state->pbrVBO,
            collisionTex
        );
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

    car.move(
        controls, state.track, dynParams.speedMultiplier
    );

    if (car.getCursor().segment != previousSegment &&
        state.track.updateTrack(
            previousSegment, car.getCursor().segment, state.gen.next()
        )) {
        auto result = state.track.mesh(car.getCursor());
        state.track_data = std::get<0>(result);
        state.track_indices = std::get<1>(result);

        state.obstacleSpawner.spawnForSegment(
            state.track.getLastPlacedSegment(),
            state.track.getProfile(),
            state.obstacles
        );
    }

    const float carDistance = state.track.distanceAt(car.getCursor());

    /* Delete obstacles tha are outside the rendering range (won't appear again when driving backwards) */
    std::erase_if(state.obstacles, [&](const std::shared_ptr<Obstacle>& obstacle) {
        return obstacle->getTrackDistance() < carDistance - OBSTACLE_RENDER_RANGE;
    });

    vec3 carPos = car.getPosition();
    vec3 carSpeed = car.getSpeed();

    for (auto& obstacle : state.obstacles) {
        /* Skip collision checks for obstacles that are too far away */
        if (std::abs(obstacle->getTrackDistance() - carDistance) > OBSTACLE_COLLISION_RANGE)
            continue;

        bool hit = false;
        CarCollisionContext ctx{
            .position = carPos,
            .speed = carSpeed,
            .orientation = car.getOrientation(),
            .radius = car.getScale().x * CAR_SIZE,
            .collided = hit,
        };
        obstacle->checkAndHandleCollision(ctx);
    }

    car.setPosition(carPos);
    car.setSpeed(carSpeed);

    if (glfwGetKey(window, GLFW_KEY_R)) {
        car.setOrientation(glm::quat());
        car.setPosition(glm::vec3(0, 0, -20));
    }

    state.road = state.track.find_vertex(car.getPosition(), car.getCursor());
    camera.update(car, state.road);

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