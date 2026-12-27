#include "color.hpp"
#include "glm_ext.hpp"
#include "gui.hpp"
#include "objects.hpp"
#include "types.h"
#include <GLFW/glfw3.h>
#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <glm/gtx/matrix_transform_2d.hpp>
#include <memory>
#include <ranges>
#include <string>

using glm::vec2, glm::mat3;
using tree::Tree;

template <typename T> std::span<T, 1> span_single(T& t) {
    return std::span<T, 1>{ std::addressof(t), 1 };
}

template <std::size_t N> void draw_elements(std::array<Triangle, N> indices) {
    glDrawElements(GL_TRIANGLES, 3 * N, GL_UNSIGNED_INT, indices.data());
}

void draw_elements(std::vector<Triangle> indices) {
    glDrawElements(
        GL_TRIANGLES, 3 * indices.size(), GL_UNSIGNED_INT, indices.data()
    );
}

std::array<Vertex2D, 4> rect_vertices(vec2 from, vec2 to) {
    float x1 = from.x;
    float x2 = to.x;
    float y1 = from.y;
    float y2 = to.y;

    float u1 = 0.0f;
    float u2 = 1.0f;
    float v1 = 0.0f;
    float v2 = 1.0f;

    return {
        Vertex2D{ { x1, y1 }, { u1, v1 } },
        { { x1, y2 }, { u1, v2 } },
        { { x2, y2 }, { u2, v2 } },
        { { x2, y1 }, { u2, v1 } },
    };
}

static std::array<Triangle, 2> RECT_INDICES = {
    0,
    1,
    3,
    1,
    2,
    3,
};

tree::Tree tree::Tree::create(const Element& widget) {
    return {
        .tag = widget.tag(),
        .state = widget.state(),
        .offset = vec2(0),
        .size = vec2(0),
        .children = {},
    };
}

template <IsElement T, size_t N>
void tree::Tree::diff_children(std::span<T, N> new_children) {
    while (children.size() > new_children.size()) {
        children.pop_back();
    }

    for (auto [child, new_child] : std::views::zip(children, new_children)) {
        child.diff(new_child);
    }

    for (auto& new_child : new_children.subspan(children.size())) {
        auto child = Tree::create(new_child);

        child.diff(new_child);
        children.push_back(child);
    }
}

template <IsElement T> void tree::Tree::diff(T& new_tree) {
    if (tag != new_tree.tag()) {
        *this = std::move(Tree::create(new_tree));
    }

    new_tree.diff(*this);
}

Text::Text(std::string text) : text(text) {}

vec2 Text::measure_inner(vec2 parent, std::span<tree::Tree>) {
    auto max_x = 0;

    auto x = 0;
    auto y = 0;

    for (auto c : text) {
        if (c == '\n') {
            if (x > max_x)
                max_x = x;
            x = 0;
            y += 1;
            continue;
        }

        x += 1;
    }

    if (x > max_x)
        max_x = x;

    return vec2(max_x, y + 1) * 8.0f;
}

void Text::render(GuiContext context, tree::Tree& tree) {
    std::vector<Vertex2D> vertices;
    vertices.reserve(4 * text.length());

    std::vector<Triangle> indices;
    indices.reserve(2 * text.length());

    auto current_x = 0;
    auto current_y = 0;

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

        if ('!' <= c && c <= '`')
            c = c - '!' + 1;
        else {
            c = 0;
        }

        float x1 = (current_x + 0) * 8.0f;
        float x2 = (current_x + 1) * 8.0f;
        float y1 = (current_y + 0) * 8.0f;
        float y2 = (current_y + 1) * 8.0f;

        float u1 = 0.0f;
        float u2 = 1.0f;
        float v1 = c / 64.0f;
        float v2 = (c + 1) / 64.0f;

        vertices.push_back(
            {
                { x1, y1 },
                { u1, v1 },
        }
        );

        vertices.push_back(
            {
                { x1, y2 },
                { u1, v2 },
        }
        );

        vertices.push_back(
            {
                { x2, y2 },
                { u2, v2 },
        }
        );

        vertices.push_back(
            {
                { x2, y1 },
                { u2, v1 },
        }
        );

        current_x += 1;
    }

    for (u32 i = 0; i < text.length(); i++) {
        indices.push_back({ i * 4 + 0, i * 4 + 1, i * 4 + 3 });
        indices.push_back({ i * 4 + 1, i * 4 + 2, i * 4 + 3 });
    }

    context.renderer.font_texture.bind();
    context.shaders.gui.use();

    context.renderer.vbo.data(vertices, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();

    if (_shadow) {
        context.shaders.gui.uniform("color", { 0, 0, 0, 0.75 });
        context.shaders.gui.uniform(
            "MVP", glm::translate(context.transform, vec2(1))
        );
        draw_elements(indices);
    }

    context.shaders.gui.uniform("color", _color);
    context.shaders.gui.uniform("MVP", context.transform);

    draw_elements(indices);
}

Image::Image(Texture2D& texture) : texture(texture) {}

vec2 Image::measure_inner(vec2 parent, std::span<tree::Tree>) { return parent; }

void Image::render(GuiContext context, tree::Tree& tree) {
    texture.bind();
    context.shaders.gui.use();

    context.shaders.gui.uniform("MVP", context.transform);

    auto values = rect_vertices(vec2(0), tree.size);
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.shaders.gui.uniform("color", Color::White);
    draw_elements(RECT_INDICES);
}

vec2 Spacer::measure_inner(vec2 parent, std::span<tree::Tree>) {
    return {
        horizontal ? parent.x : 0,
        vertical ? parent.y : 0,
    };
}

vec2 min_measure(
    Alignment align,
    f32 spacing,
    bool horizontal,
    std::vector<Widget>& children,
    std::vector<u16> const& weights,
    u16 total_weight,
    vec2 parent,
    std::span<tree::Tree> subtrees
) {
    parent = {
        horizontal ? 0 : parent.x,
        horizontal ? parent.y : 0,
    };
    float main = spacing * (children.size() - 1);
    float cross = 0;

    for (auto [child, subtree] : std::views::zip(children, subtrees)) {
        auto size = child.measure(parent, subtree);
        auto new_main = horizontal ? size.x : size.y;
        auto new_cross = horizontal ? size.y : size.x;

        main += new_main;
        if (new_cross > cross)
            cross = new_cross;
    }

    return horizontal ? vec2(main, cross) : vec2(cross, main);
}

template <IsElement... Types>
List::List(bool horizontal, Types... args) : horizontal(horizontal) {
    (
        [&] {
            this->children.push_back(std::move(args).widget());
            this->weights.push_back(0);
        }(),
        ...);
}

template <IsElement T> List List::child(this List self, T child, u16 weight) {
    self.children.push_back(std::move(child).widget());
    self.weights.push_back(weight);
    self.total_weight += weight;
    return self;
}

List List::space(this List self, u16 weight) {
    self.children.push_back(Spacer(self.horizontal, !self.horizontal).widget());
    self.weights.push_back(weight);
    self.total_weight += weight;
    return self;
}

void List::diff(tree::Tree& tree) { tree.diff_children(std::span(children)); }

vec2 List::measure_inner(vec2 parent, std::span<tree::Tree> subtrees) {
    auto min = min_measure(
        _align,
        _spacing,
        horizontal,
        children,
        weights,
        total_weight,
        parent,
        subtrees
    );

    float offset = _align == Alignment::Start    ? 0
                   : _align == Alignment::Center ? 0.5
                                                 : 1;

    float rest =
        (horizontal ? parent.x - min.x : parent.y - min.y) / (f32) total_weight;

    float main = 0;
    float cross = horizontal ? min.y : min.x;

    for (auto [child, weight, subtree] :
        std::views::zip(children, weights, subtrees)) {
        float mul = (f32) weight * rest;
        auto new_parent =
            vec2(horizontal ? mul : parent.x, horizontal ? parent.y : mul);
        auto size = child.measure(new_parent, subtree);

        auto new_main = horizontal ? size.x : size.y;
        auto new_cross = horizontal ? size.y : size.x;

        subtree.offset = vec2(
            horizontal ? main : (cross - new_cross) * offset,
            horizontal ? (cross - new_cross) * offset : main
        );

        main += new_main;
        main += _spacing;
    }

    return {
        (horizontal && total_weight > 0) ? fmax(parent.x, min.x) : min.x,
        (!horizontal && total_weight > 0) ? fmax(parent.y, min.y) : min.y,
    };
}

void List::render(GuiContext context, tree::Tree& tree) {
    for (auto [child, subtree] : std::views::zip(children, tree.children)) {
        context.child(child, subtree);
    }
}

template <IsElement... Types> Stack::Stack(Types... args) {
    ([&] { this->children.push_back(std::move(args).widget()); }(), ...);
}

template <IsElement T> Stack Stack::child(this Stack&& self, T child) {
    self.children.push_back(std::move(child).widget());
    return self;
}

void Stack::diff(tree::Tree& tree) { tree.diff_children(std::span(children)); }

vec2 Stack::measure_inner(vec2 parent, std::span<tree::Tree> subtrees) {
    auto max = vec2(0);
    for (auto [child, subtree] : std::views::zip(children, subtrees)) {
        auto size = child.measure(parent, subtree);
        max = glm::max(max, size);
    }

    auto offset = vec2(
        _align == Alignment::Start    ? 0
        : _align == Alignment::Center ? 0.5
                                      : 1
    );

    for (auto child : subtrees) {
        child.offset = parent - child.size;
    }

    return max;
}

void Stack::render(GuiContext context, tree::Tree& tree) {
    for (auto [child, subtree] : std::views::zip(children, tree.children)) {
        context.child(child, subtree);
    }
}

template <IsElement T>
Button<T>::Button(T content, std::function<void()> on_press)
    : content(std::move(content)), on_press(on_press) {}

template <IsElement T> void Button<T>::diff(Tree& tree) {
    tree.diff_children(span_single(content));
}

template <IsElement T>
vec2 Button<T>::measure_inner(vec2 parent, std::span<tree::Tree> children) {
    auto padding = vec2(this->_padding + 1) * 2.0f;
    auto& child = children.front();
    child.offset = padding / 2.0f;
    return content.measure(parent - padding, child) + padding;
}

template <IsElement T>
void Button<T>::render(GuiContext context, tree::Tree& tree) {
    context.renderer.white_texture.bind();
    context.shaders.gui.use();

    context.shaders.gui.uniform("MVP", context.transform);

    auto size = tree.size;

    auto hovered = is_between(context.mouse, vec2(0), size);

    {
        std::array values = {
            rect_vertices(vec2(0), vec2(size.x, 1)),
            rect_vertices(vec2(0, 1), vec2(1, size.y - 1)),
            rect_vertices(vec2(0, size.y - 1), size),
            rect_vertices(vec2(size.x - 1, 1), vec2(size.x, size.y - 1)),
        };
        context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
        context.renderer.vao.bind();
        context.shaders.gui.uniform("color", _border);
        draw_elements(
            {
                {
                 0,  1,
                 3, },
                {
                 1,  2,
                 3, },
                {
                 4,  5,
                 7, },
                {
                 5,  6,
                 7, },
                {
                 8,  9,
                 11, },
                {
                 9, 10,
                 11, },
                {
                 12, 13,
                 15, },
                {
                 13, 14,
                 15, },
        }
        );
    }

    auto values = rect_vertices(vec2(1), size * vec2(1, 0.5) - vec2(1, 0));
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.shaders.gui.uniform("color", hovered ? _hover_bg.darker(0.1) : _bg);
    draw_elements(RECT_INDICES);

    values = rect_vertices(size * vec2(0, 0.5) + vec2(1, 0), size - vec2(1));
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.shaders.gui.uniform("color", hovered ? _hover_bg : _bg.darker(0.1));
    draw_elements(RECT_INDICES);

    context.child(content, tree.children.front());

    if (hovered) {
        context.renderer.cursor = Cursor::Hand;

        if (context.renderer.press) {
            on_press();
        }
    }
}

Slider::Slider(f32 value, std::function<void(f32)> on_change)
    : value(value), on_change(on_change) {}

vec2 Slider::measure_inner(vec2 parent, std::span<tree::Tree>) {
    auto padding = vec2(this->_padding + 1) * 2.0f;
    return vec2(80, 16) + padding;
}

void Slider::render(GuiContext context, Tree& tree) {
    auto dragging = std::any_cast<bool>(&tree.state);

    auto size = tree.size;

    auto hovered = is_between(context.mouse, vec2(0), size);

    if (hovered) {
        context.renderer.cursor = Cursor::Hand;
    }

    if (*dragging) {
        auto fraction =
            glm::clamp((context.mouse.x - 1) / (size.x - 2), 0.0f, 1.0f);

        on_change(fraction);
        context.renderer.cursor = Cursor::ResizeH;
    }

    *dragging =
        *dragging ? context.renderer.hold : context.renderer.press && hovered;

    auto colored = hovered || *dragging;

    context.renderer.white_texture.bind();
    context.shaders.gui.use();

    context.shaders.gui.uniform("MVP", context.transform);

    {
        std::array values = {
            rect_vertices(vec2(0), vec2(size.x, 1)),
            rect_vertices(vec2(0, 1), vec2(1, size.y - 1)),
            rect_vertices(vec2(0, size.y - 1), size),
            rect_vertices(vec2(size.x - 1, 1), vec2(size.x, size.y - 1)),
        };
        context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
        context.renderer.vao.bind();
        context.shaders.gui.uniform("color", _border);
        draw_elements(
            {
                {
                 0,  1,
                 3, },
                {
                 1,  2,
                 3, },
                {
                 4,  5,
                 7, },
                {
                 5,  6,
                 7, },
                {
                 8,  9,
                 11, },
                {
                 9, 10,
                 11, },
                {
                 12, 13,
                 15, },
                {
                 13, 14,
                 15, },
        }
        );
    }

    auto values = rect_vertices(
        vec2(1), (size - vec2(2, 0)) * vec2(value, 0.5) + vec2(1, 0)
    );
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.shaders.gui.uniform(
        "color", (colored ? _hover_bg : _bg).darker(*dragging ? 0.1 : 0)
    );
    draw_elements(RECT_INDICES);

    values = rect_vertices(
        size * vec2(0, 0.5) + vec2(1, 0),
        (size - vec2(2)) * vec2(value, 1) + vec2(1)
    );
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.shaders.gui.uniform(
        "color", (colored ? _hover_bg : _bg).darker(*dragging ? 0 : 0.1)
    );
    draw_elements(RECT_INDICES);

    // context.child(content, context.size - padding, padding / 2.0f);
}

template <IsElement T>
Bounded<T>::Bounded(vec2 size, T content)
    : size(size), content(std::move(content)) {}

template <IsElement T> void Bounded<T>::diff(Tree& tree) {
    tree.diff_children(span_single(content));
}

template <IsElement T>
vec2 Bounded<T>::measure_inner(vec2 parent, std::span<tree::Tree> children) {
    auto& child = children.front();
    child.offset = (size - content.measure(size, child)) / 2.0f;
    return size;
}

template <IsElement T>
void Bounded<T>::render(GuiContext context, tree::Tree& tree) {
    context.child(content, tree.children.front());
}

template <IsElement T>
Scale<T>::Scale(vec2 scale, T content)
    : scale(scale), content(std::move(content)) {}

template <IsElement T> void Scale<T>::diff(Tree& tree) {
    tree.diff_children(span_single(content));
}

template <IsElement T>
vec2 Scale<T>::measure_inner(vec2 parent, std::span<tree::Tree> children) {
    return content.measure(parent / 2.0f, children.front()) * 2.0f;
}

template <IsElement T>
void Scale<T>::render(GuiContext context, tree::Tree& tree) {
    GuiContext new_context = {
        context.renderer,
        context.shaders,
        context.mouse / scale,
        glm::scale(context.transform, scale),
    };

    content.render(new_context, tree.children.front());
}

template <IsElement T>
Container<T>::Container(T content) : content(std::move(content)) {}

template <IsElement T> void Container<T>::diff(Tree& tree) {
    tree.diff_children(span_single(content));
}

template <IsElement T>
vec2 Container<T>::measure_inner(vec2 parent, std::span<tree::Tree> children) {
    auto padding = vec2(this->_padding * 2);
    auto& child = children.front();
    child.offset = padding / 2.0f;
    return content.measure(parent - padding, child) + padding;
}

template <IsElement T>
void Container<T>::render(GuiContext context, tree::Tree& tree) {
    context.renderer.white_texture.bind();
    context.shaders.gui.use();

    context.shaders.gui.uniform("MVP", context.transform);

    auto values = rect_vertices(vec2(0), tree.size);
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.shaders.gui.uniform("color", _bg);
    draw_elements(RECT_INDICES);

    context.child(content, tree.children.front());
}

Empty::Empty(vec2 size) : size(size) {}

vec2 Empty::measure_inner(vec2 parent, std::span<tree::Tree>) {
    return this->size;
}

template <IsElement T> Bounded<T> Element::bounded(this T self, vec2 size) {
    return Bounded(size, std::move(self));
}

template <IsElement T> Scale<T> Element::scale(this T self, vec2 scale) {
    return Scale(scale, std::move(self));
}

template <IsElement T> Widget Element::widget(this T element) {
    return { std::make_unique<T>(std::move(element)) };
}

template <IsElement T> void GuiContext::child(T& child, Tree& tree) {
    GuiContext new_context = {
        renderer,
        shaders,
        mouse - tree.offset,
        glm::translate(transform, tree.offset),
    };

    child.render(new_context, tree);
}
