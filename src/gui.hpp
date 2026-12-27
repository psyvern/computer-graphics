#pragma once

#include "assets.hpp"
#include "color.hpp"
#include "objects.hpp"
#include "shader.hpp"
#include "texture.hpp"
#include "types.h"
#include <GLFW/glfw3.h>
#include <any>
#include <array>
#include <functional>
#include <glm/glm.hpp>
#include <span>
#include <typeindex>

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

enum Cursor { Normal, Hand, ResizeH };

class Element;

template <class T>
concept IsElement = std::derived_from<T, Element>;

namespace tree {
    using Tag = std::type_info const&;

    /// A persistent state widget tree.
    /// Normally associated with a specific widget in the widget tree.
    struct Tree {
        /// The tag of the [`Tree`].
        std::type_index tag = typeid(void);
        /// The [`State`] of the [`Tree`].
        std::any state;
        /// The translation of the widget, relative to its parent.
        vec2 offset;
        /// The size of the widget.
        vec2 size;
        /// The children of the widget.
        std::vector<Tree> children;

        /// Creates a new [`Tree`] for the provided [`Widget`].
        static Tree create(Element const& widget);

        template <IsElement T> void diff(T& new_tree);

        template <IsElement T, size_t N>
        void diff_children(std::span<T, N> new_children);
    };
};

class GuiRenderer {
  public:
    f32 scale = 3.0f;
    vec2 monitor_scale;

    Texture2D white_texture = Texture2D::empty();
    Texture2D font_texture;

    VAO vao = VAO::empty();
    VBO vbo = VBO::empty();

    GLFWwindow* window;
    std::array<GLFWcursor*, 2> cursors;
    Cursor cursor = Cursor::Normal;

    tree::Tree tree;

    vec2 mouse;
    bool press = false;
    bool hold = false;
};

class GuiContext {
  public:
    GuiRenderer& renderer;
    assets::Shaders& shaders;
    vec2 mouse;
    mat3 transform;

    template <IsElement T> void child(T& child, tree::Tree& tree);
};

template <IsElement T> class Bounded;
template <IsElement T> class Scale;

class Widget;

class Element {
  public:
    virtual vec2 measure(vec2 parent, tree::Tree& tree) final {
        auto size = measure_inner(parent, tree.children);
        tree.size = size;
        return size;
    }
    virtual vec2 measure_inner(vec2 parent, std::span<tree::Tree> children) = 0;

    virtual void render(GuiContext context, tree::Tree& tree) {}

    virtual tree::Tag tag() const { return typeid(void); }

    virtual std::any state() const { return {}; }

    virtual void diff(tree::Tree& tree) { tree.children.clear(); }

    virtual ~Element() {};

    // Forces the element to have the specified size (the element is centered if
    // too small)
    template <IsElement T> Bounded<T> bounded(this T self, vec2 size);

    // Scales the element
    template <IsElement T> Scale<T> scale(this T self, vec2 scale);

    template <IsElement T> Widget widget(this T self);
};

class Widget : public Element {
  private:
    std::unique_ptr<Element> inner;

  public:
    Widget(std::unique_ptr<Element> inner) : inner(std::move(inner)) {}

    tree::Tag tag() const override { return inner->tag(); }
    std::any state() const override { return inner->state(); }
    void diff(tree::Tree& tree) override { inner->diff(tree); }
    vec2 measure_inner(vec2 parent, std::span<tree::Tree> children) override {
        return inner->measure_inner(parent, children);
    }
    void render(GuiContext context, tree::Tree& tree) override {
        inner->render(context, tree);
    }
};

class Text : public Element {
    PROPERTY_HELPER(Text, Color, color, Color::White);
    PROPERTY_HELPER(Text, bool, shadow, true);

  private:
    std::string text;

  public:
    Text(std::string text);

    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

class Image : public Element {
  private:
    Texture2D& texture;

  public:
    Image(Texture2D& texture);

    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
    void render(GuiContext context, tree::Tree& tree) override;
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

    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
};

template <IsElement T> class Button : public Element {
    PROPERTY_HELPER(Button<T>, Color, bg, 0xFF222222);
    PROPERTY_HELPER(Button<T>, Color, hover_bg, Color::Black);
    PROPERTY_HELPER(Button<T>, Color, border, Color::White);
    PROPERTY_HELPER(Button<T>, Padding, padding, 0);

  private:
    T content;
    std::function<void()> on_press;

  public:
    Button(T content, std::function<void()> on_press);

    void diff(tree::Tree& tree) override;
    vec2 measure_inner(vec2 parent, std::span<tree::Tree> children) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

class Slider : public Element {
    PROPERTY_HELPER(Slider, Color, bg, 0xFF222222);
    PROPERTY_HELPER(Slider, Color, hover_bg, Color::Black);
    PROPERTY_HELPER(Slider, Color, border, Color::White);
    PROPERTY_HELPER(Slider, Padding, padding, 0);

  private:
    f32 value;
    std::function<void(f32)> on_change;

  public:
    Slider(f32 value, std::function<void(f32)> on_change);

    tree::Tag tag() const override { return typeid(bool); }
    std::any state() const override { return false; }
    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

class List : public Element {
    PROPERTY_HELPER(List, Alignment, align, Alignment::Start);
    PROPERTY_HELPER(List, f32, spacing, 0);

  private:
    bool horizontal;
    std::vector<Widget> children;
    std::vector<u16> weights;
    u16 total_weight = 0;

  public:
    template <IsElement... Types> List(bool horizontal, Types... args);
    // Initializes a row
    template <IsElement... Types> static List h(Types... args) {
        return List(true, std::move(args)...);
    }
    // Initializes a column
    template <IsElement... Types> static List v(Types... args) {
        return List(false, std::move(args)...);
    }

    // Appends a child to the list, with the specified weight
    template <IsElement T> List child(this List self, T child, u16 weight = 0);
    // Appends a spacer to the list, with the specified weight
    List space(this List self, u16 weight = 1);

    void diff(tree::Tree& tree) override;
    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

class Stack : public Element {
    PROPERTY_HELPER(Stack, Alignment, align, Alignment::Center);

  private:
    std::vector<Widget> children;

  public:
    template <IsElement... Types> Stack(Types... args);

    // Adds a child in front of the stack
    template <IsElement T> Stack child(this Stack&& self, T child);

    void diff(tree::Tree& tree) override;
    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

class Empty : public Element {
  private:
    vec2 size;

  public:
    Empty(vec2 size = { 0, 0 });

    vec2 measure_inner(vec2 parent, std::span<tree::Tree>) override;
};

// Forces its content to have the specified size (the element is centered if too
// small)
template <IsElement T> class Bounded : public Element {
  private:
    vec2 size;
    T content;

  public:
    Bounded(vec2 size, T content);

    void diff(tree::Tree& tree) override;
    vec2 measure_inner(vec2 parent, std::span<tree::Tree> children) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

// Scales its content
template <IsElement T> class Scale : public Element {
  private:
    vec2 scale;
    T content;

  public:
    Scale(vec2 scale, T content);

    void diff(tree::Tree& tree) override;
    vec2 measure_inner(vec2 parent, std::span<tree::Tree> children) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

// Adds padding and a background color to its content
template <IsElement T> class Container : public Element {
    PROPERTY_HELPER(Container<T>, Padding, padding, 0);
    PROPERTY_HELPER(Container<T>, Color, bg, Color::Transparent);

  private:
    T content;

  public:
    Container(T content);

    void diff(tree::Tree& tree) override;
    vec2 measure_inner(vec2 parent, std::span<tree::Tree> children) override;
    void render(GuiContext context, tree::Tree& tree) override;
};

#undef PROPERTY_HELPER

// The .cpp file is implemented here because of templates
#include "gui.cpp"
