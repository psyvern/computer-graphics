#pragma once
#include <functional>
#define GLM_ENABLE_EXPERIMENTAL

#include "color.hpp"
#include "objects.cpp"
#include "types.h"
#include <GLFW/glfw3.h>
#include <array>
#include <glm/glm.hpp>
#include <memory>

using glm::vec2, glm::mat3;

// Helper to add customizable properties to an `Element`.
// Adds a private field and a public setter.
#define PROPERTY_HELPER(Self, Type, name, initial)                             \
  private:                                                                     \
    Type _##name = initial;                                                    \
                                                                               \
  public:                                                                      \
    Self name(this Self self, Type name) {                                     \
        self._##name = name;                                                   \
        return self;                                                           \
    }

struct Vertex2D {
    vec2 pos;
    vec2 text;
};

using Triangle = std::array<u32, 3>;

std::array<Vertex2D, 4> rect_vertices(vec2 from, vec2 to);

enum Alignment {
    Start,
    Center,
    End,
};

using Padding = f32;

enum Cursor { Normal, Hand };

class GuiRenderer {
  public:
    f32 scale = 3.0f;
    vec2 monitor_scale;

    ShaderProgram shader;

    Texture2D white_texture = Texture2D::empty();
    Texture2D font_texture;

    VAO vao = VAO::empty();
    VBO vbo = VBO::empty();

    GLFWwindow* window;
    std::array<GLFWcursor*, 1> cursors;
    Cursor cursor = Cursor::Normal;

    vec2 mouse;
    bool press = false;
};

class GuiContext {
  public:
    GuiRenderer& renderer;
    vec2 size;
    vec2 offset;
    mat3 transform;

    template <typename T>
    void child(T&& child, vec2 size, vec2 offset, mat3 transform = mat3(1));
};

class Element;
template <typename T> class Bounded;
template <typename T> class Scale;

class Widget;

class Element {
  public:
    virtual vec2 measure(vec2 parent) = 0;
    virtual void render(GuiContext context) {};

    virtual ~Element() {};

    // Forces the element to have the specified size (the element is centered if
    // too small)
    template <typename T> Bounded<T> bounded(this T self, vec2 size);

    // Scales the element
    template <typename T> Scale<T> scale(this T self, vec2 scale);

    template <typename T> Widget widget(this T self);
};

class Widget : public Element {
  private:
    std::unique_ptr<Element> inner;

  public:
    Widget(std::unique_ptr<Element> inner) : inner(std::move(inner)) {}

    vec2 measure(vec2 parent) override { return inner->measure(parent); }
    void render(GuiContext context) override { inner->render(context); }
};

class Text : public Element {
    PROPERTY_HELPER(Text, Color, color, Color::White);
    PROPERTY_HELPER(Text, bool, shadow, true);

  private:
    std::string text;

  public:
    Text(std::string text);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

class Image : public Element {
  private:
    Texture2D& texture;

  public:
    Image(Texture2D& texture);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

class Spacer : public Element {
  private:
    bool horizontal;
    bool vertical;

  public:
    Spacer(bool horizontal, bool vertical)
        : horizontal(horizontal), vertical(vertical) {}

    static Spacer h() { return { true, false }; }
    static Spacer v() { return { false, true }; }
    static Spacer both() { return { true, true }; }

    vec2 measure(vec2 parent) override;
};

template <typename T> class Button : public Element {
    PROPERTY_HELPER(Button<T>, Color, bg, 0xFF222222);
    PROPERTY_HELPER(Button<T>, Color, hover_bg, Color::Black);
    PROPERTY_HELPER(Button<T>, Color, border, Color::White);
    PROPERTY_HELPER(Button<T>, Padding, padding, 0);

  private:
    T content;
    std::function<void()> on_press;

  public:
    Button(T content, std::function<void()> on_press);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

class List : public Element {
    PROPERTY_HELPER(List, Alignment, align, Alignment::Start);
    PROPERTY_HELPER(List, f32, spacing, 0);

  private:
    bool horizontal;
    std::vector<std::pair<Widget, u16>> children;
    u16 total_weight = 0;

    vec2 min_measure(vec2 parent);

  public:
    template <typename... Types> List(bool horizontal, Types... args);
    // Initializes a row
    template <typename... Types> static List h(Types... args) {
        return List(true, std::move(args)...);
    }
    // Initializes a column
    template <typename... Types> static List v(Types... args) {
        return List(false, std::move(args)...);
    }

    // Appends a child to the list, with the specified weight
    template <typename T> List child(this List self, T child, u16 weight = 0);
    // Appends a spacer to the list, with the specified weight
    List space(this List self, u16 weight = 1);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

class Empty : public Element {
  private:
    vec2 size;

  public:
    Empty(vec2 size = { 0, 0 });

    vec2 measure(vec2 parent) override;
};

// Forces its content to have the specified size (the element is centered if too
// small)
template <typename T> class Bounded : public Element {
  private:
    vec2 size;
    T content;

  public:
    Bounded(vec2 size, T content);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

// Scales its content
template <typename T> class Scale : public Element {
  private:
    vec2 scale;
    T content;

  public:
    Scale(vec2 scale, T content);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

// Adds padding and a background color to its content
template <typename T> class Container : public Element {
    PROPERTY_HELPER(Container<T>, Padding, padding, 0);
    PROPERTY_HELPER(Container<T>, Color, bg, Color::Transparent);

  private:
    T content;

  public:
    Container(T content);

    vec2 measure(vec2 parent) override;
    void render(GuiContext context) override;
};

#undef PROPERTY_HELPER

// The .cpp file is implemented here because of templates
#include "gui.cpp"
