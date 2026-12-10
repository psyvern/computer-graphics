#define GLM_ENABLE_EXPERIMENTAL

#include "color.hpp"
#include "gui.hpp"
#include "objects.cpp"
#include "types.h"
#include <GLFW/glfw3.h>
#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <glm/gtx/matrix_transform_2d.hpp>
#include <string>

using glm::vec2, glm::mat3;

bool inside_box(vec2 pos, vec2 top_left, vec2 bottom_right) {
    return top_left.x <= pos.x && pos.x <= bottom_right.x &&
           top_left.y <= pos.y && pos.y <= bottom_right.y;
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

Text::Text(std::string text) : text(text) {}

vec2 Text::measure(vec2 parent) {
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

void Text::render(GuiContext context) {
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
    context.renderer.shader.use();

    context.renderer.vbo.data(vertices, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();

    if (_shadow) {
        context.renderer.shader.uniform("color", { 0, 0, 0, 0.75 });
        context.renderer.shader.uniform(
            "MVP", glm::translate(context.transform, vec2(1))
        );
        draw_elements(indices);
    }

    context.renderer.shader.uniform("color", _color);
    context.renderer.shader.uniform("MVP", context.transform);

    draw_elements(indices);
}

Image::Image(Texture2D& texture) : texture(texture) {}

vec2 Image::measure(vec2 parent) { return parent; }

void Image::render(GuiContext context) {
    texture.bind();
    context.renderer.shader.use();

    context.renderer.shader.uniform("MVP", context.transform);

    auto size = this->measure(context.size);

    auto values = rect_vertices(vec2(0), size);
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.renderer.shader.uniform("color", Color::White);
    draw_elements(RECT_INDICES);
}

vec2 Spacer::measure(vec2 parent) {
    return {
        horizontal ? parent.x : 0,
        vertical ? parent.y : 0,
    };
}

vec2 List::min_measure(vec2 parent) {
    parent = {
        horizontal ? 0 : parent.x,
        horizontal ? parent.y : 0,
    };
    float main = _spacing * (children.size() - 1);
    float cross = 0;

    for (auto& [child, weight] : children) {
        auto size = child.measure(parent);
        auto new_main = horizontal ? size.x : size.y;
        auto new_cross = horizontal ? size.y : size.x;

        main += new_main;
        if (new_cross > cross)
            cross = new_cross;
    }

    return horizontal ? vec2(main, cross) : vec2(cross, main);
}

template <typename... Types>
List::List(bool horizontal, Types... args) : horizontal(horizontal) {
    ([&] { this->children.push_back({ std::move(args).widget(), 0 }); }(), ...);
}

template <typename T> List List::child(this List self, T child, u16 weight) {
    self.children.push_back({ std::move(child).widget(), weight });
    self.total_weight += weight;
    return self;
}

List List::space(this List self, u16 weight) {
    self.children.push_back(
        { Spacer(self.horizontal, !self.horizontal).widget(), weight }
    );
    self.total_weight += weight;
    return self;
}

vec2 List::measure(vec2 parent) {
    auto min = min_measure(parent);
    return {
        (horizontal && total_weight > 0) ? fmax(parent.x, min.x) : min.x,
        (!horizontal && total_weight > 0) ? fmax(parent.y, min.y) : min.y,
    };
}

void List::render(GuiContext context) {
    auto size = this->min_measure(context.size);

    float rest =
        (horizontal ? context.size.x - size.x : context.size.y - size.y) /
        (float) total_weight;

    float main = 0;
    float cross = horizontal ? size.y : size.x;

    for (auto& [child, weight] : children) {
        float mul = (float) weight * rest;
        auto new_parent = vec2(
            horizontal ? mul : context.size.x, horizontal ? context.size.y : mul
        );
        auto size = child.measure(new_parent);
        auto new_main = horizontal ? size.x : size.y;
        auto new_cross = horizontal ? size.y : size.x;

        float offset = _align == Alignment::Start    ? 0
                       : _align == Alignment::Center ? 0.5
                                                     : 1;

        context.child(
            child,
            new_parent,
            vec2(
                horizontal ? main : (cross - new_cross) * offset,
                horizontal ? (cross - new_cross) * offset : main
            )
        );

        main += new_main;
        main += _spacing;
    }
}

template <typename T>
Button<T>::Button(T content, std::function<void()> on_press)
    : content(std::move(content)), on_press(on_press) {}

template <typename T> vec2 Button<T>::measure(vec2 parent) {
    auto padding = vec2(this->_padding + 1) * 2.0f;
    return content.measure(parent - padding) + padding;
}

template <typename T> void Button<T>::render(GuiContext context) {
    context.renderer.white_texture.bind();
    context.renderer.shader.use();

    context.renderer.shader.uniform("MVP", context.transform);

    auto padding = vec2(this->_padding + 1) * 2.0f;
    auto size = this->measure(context.size - padding);

    auto hovered = inside_box(
        context.renderer.mouse, context.offset, context.offset + size
    );

    {
        std::array values = {
            rect_vertices(vec2(0), vec2(size.x, 1)),
            rect_vertices(vec2(0, 1), vec2(1, size.y - 1)),
            rect_vertices(vec2(0, size.y - 1), size),
            rect_vertices(vec2(size.x - 1, 1), vec2(size.x, size.y - 1)),
        };
        context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
        context.renderer.vao.bind();
        context.renderer.shader.uniform("color", _border);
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
    context.renderer.shader.uniform(
        "color", hovered ? _hover_bg.darker(0.1) : _bg
    );
    draw_elements(RECT_INDICES);

    values = rect_vertices(size * vec2(0, 0.5) + vec2(1, 0), size - vec2(1));
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.renderer.shader.uniform(
        "color", hovered ? _hover_bg : _bg.darker(0.1)
    );
    draw_elements(RECT_INDICES);

    context.child(content, context.size - padding, padding / 2.0f);

    if (hovered) {
        context.renderer.cursor = Cursor::Hand;

        if (context.renderer.press) {
            on_press();
        }
    }
}

template <typename T>
Bounded<T>::Bounded(vec2 size, T content)
    : size(size), content(std::move(content)) {}

template <typename T> vec2 Bounded<T>::measure(vec2 parent) {
    return this->size;
}

template <typename T> void Bounded<T>::render(GuiContext context) {
    auto content_size = content.measure(size);
    context.child(content, content_size, (size - content_size) / 2.0f);
}

template <typename T>
Scale<T>::Scale(vec2 scale, T content)
    : scale(scale), content(std::move(content)) {}

template <typename T> vec2 Scale<T>::measure(vec2 parent) {
    return content.measure(parent / 2.0f) * 2.0f;
}

template <typename T> void Scale<T>::render(GuiContext context) {
    auto content_size = content.measure(context.size / 2.0f) * 2.0f;
    context.child(content, content_size, vec2(0), glm::scale(mat3(1), scale));
}

template <typename T>
Container<T>::Container(T content) : content(std::move(content)) {}

template <typename T> vec2 Container<T>::measure(vec2 parent) {
    auto padding = vec2(this->_padding * 2);
    return content.measure(parent - padding) + padding;
}

template <typename T> void Container<T>::render(GuiContext context) {
    context.renderer.white_texture.bind();
    context.renderer.shader.use();

    context.renderer.shader.uniform("MVP", context.transform);

    auto padding = vec2(this->_padding * 2);
    auto content_size = content.measure(context.size - padding);
    auto values = rect_vertices(vec2(0), content_size + padding);
    context.renderer.vbo.data(values, GL_DYNAMIC_DRAW);
    context.renderer.vao.bind();
    context.renderer.shader.uniform("color", _bg);
    draw_elements(RECT_INDICES);

    context.child(content, content_size, vec2(padding) / 2.0f);
}

Empty::Empty(vec2 size) : size(size) {}

vec2 Empty::measure(vec2 parent) { return this->size; }

template <typename T> Bounded<T> Element::bounded(this T self, vec2 size) {
    return Bounded(size, std::move(self));
}

template <typename T> Scale<T> Element::scale(this T self, vec2 scale) {
    return Scale(scale, std::move(self));
}

template <typename T> Widget Element::widget(this T element) {
    return { std::make_unique<T>(std::move(element)) };
}

template <typename T>
void GuiContext::child(T&& child, vec2 size, vec2 offset, mat3 transform) {
    GuiContext new_context = {
        renderer,
        size,
        this->offset + offset,
        this->transform * glm::translate(transform, offset),
    };

    child.render(new_context);
}
