import os
import sys
import tomllib
from dataclasses import dataclass
from pathlib import Path
from typing import Self


def bool_to_str(value: bool) -> str:
    return "true" if value else "false"


def read_file(input: Path) -> bytes:
    with open(input, "rb") as input_file:
        return input_file.read()


def format_bytes(data: bytes) -> str:
    return f'bytes_literals::to_bytes("{data.hex()}")'


def format_array(name: str, path: Path) -> str:
    # size = os.path.getsize(path)
    data = read_file(path)

    return f"""const auto {name} = {format_bytes(data)};"""
    # return f"""static constexpr std::array<u8, {size}> {name} = {{
    #     #embed "{path}"
    # }};"""


def build_sounds_real(input: Path, output: Path, output2: Path):
    files = sorted(
        (x.removesuffix(".wav"), input / x)
        for x in os.listdir(input)
        if x.endswith(".wav")
    )

    config: dict[str, float] = {}
    with open(input / "config.toml", "rb") as f:
        config = tomllib.load(f)

    output_text = f"""
struct Sounds {{
    {"\n    ".join(f"AudioBuffer {x};" for x, _ in files)}

    static Sounds create() {{ return {{}}; }}

  private:
    Sounds();
}};
"""

    with open(output, "a") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace sound_data {{
    {"\n    ".join(format_array(name, path) for name, path in files)}
}};

assets::Sounds::Sounds():
    {",\n    ".join(f"{x}(AudioBuffer::load(sound_data::{x}))" for x, _ in files)}
{{
    {"\n    ".join(f"{x}.volume = {config[x]};" for x in config if (x in config))}
}}
"""

    with open(output2, "w") as output_file:
        output_file.write(output_text)


def build_sounds(input: Path, output: Path):
    sounds = sorted(
        x.removesuffix(".wav") for x in os.listdir(input) if x.endswith(".wav")
    )

    config = {}
    with open(input / "sounds.toml", "rb") as f:
        config = tomllib.load(f)

    output_text = f"""struct AudioManagerBuffers {{
        {"\n    ".join(f"AudioBuffer {x};" for x in sounds)}

        static AudioManagerBuffers create() {{ return {{}}; }}

    private:
        AudioManagerBuffers():
            {",\n        ".join(f'{x}(AudioBuffer::load(path_utils::assetPath("assets/sounds/{x}.wav")))' for x in sounds)}
        {{
            {"\n        ".join(f"{x}.volume = {config[x]};" for x in config if (x in config))}
        }}
    }};
    """

    with open(output, "w") as output_file:
        output_file.write(output_text)


def build_textures(input: Path, output: Path, output2: Path):
    files = sorted(
        (x.removesuffix(".png"), input / x)
        for x in os.listdir(input)
        if x.endswith(".png")
    )

    config: dict[str, bool] = {}
    with open(input / "config.toml", "rb") as f:
        config = tomllib.load(f)

    output_text = f"""
struct Textures {{
    {"\n    ".join(f"Texture2D {x};" for x, _ in files)}

    static Textures create() {{ return {{}}; }}

  private:
    Textures();
}};
"""

    with open(output, "a") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace texture_data {{
    {"\n    ".join(format_array(name, path) for name, path in files)}
}};

assets::Textures::Textures():
    {",\n    ".join(f"{x}(Texture2D::read2(texture_data::{x}, {bool_to_str(config.get(x, True))}))" for x, _ in files)} {{}}
"""

    with open(output2, "w") as output_file:
        output_file.write(output_text)


def build_meshes(input: Path, output: Path, output2: Path):
    files = sorted(
        (x.removesuffix(".obj"), input / x)
        for x in os.listdir(input)
        if x.endswith(".obj")
    )

    # config: dict[str, bool] = {}
    # with open(input / "config.toml", "rb") as f:
    #     config = tomllib.load(f)

    output_text = f"""
struct Meshes {{
    {"\n    ".join(f"Mesh {x};" for x, _ in files)}

    static Meshes create() {{ return {{}}; }}

  private:
    Meshes();
}};
"""

    with open(output, "a") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace mesh_data {{
    {"\n    ".join(format_array(name, path) for name, path in files)}
}};

assets::Meshes::Meshes():
    {",\n    ".join(f"{x}(Mesh::read(mesh_data::{x}))" for x, _ in files)} {{}}
"""

    with open(output2, "w") as output_file:
        output_file.write(output_text)


def build_shaders(input: Path, output: Path, output2: Path):
    vertex = sorted(
        (x.removesuffix(".glsl"), input / "vertex" / x)
        for x in os.listdir(input / "vertex")
        if x.endswith(".glsl")
    )

    fragment = sorted(
        (x.removesuffix(".glsl"), input / "fragment" / x)
        for x in os.listdir(input / "fragment")
        if x.endswith(".glsl")
    )

    @dataclass
    class ShaderProgram:
        vertex: str
        fragment: str

        @classmethod
        def read(cls, path: Path) -> Self:
            with open(path, "rb") as f:
                config = tomllib.load(f)
                return cls(config["vertex"], config["fragment"])

    programs = sorted(
        (x.removesuffix(".toml"), ShaderProgram.read(input / x))
        for x in os.listdir(input)
        if x.endswith(".toml")
    )

    output_text = f"""
struct VertexShaders {{
    {"\n    ".join(f"Shader {x};" for x, _ in vertex)}

    static VertexShaders create() {{ return {{}}; }};

  private:
    VertexShaders();
}};

struct FragmentShaders {{
    {"\n    ".join(f"Shader {x};" for x, _ in fragment)}

    static FragmentShaders create() {{ return {{}}; }};

  private:
    FragmentShaders();
}};

struct Shaders {{
    VertexShaders vertex;
    FragmentShaders fragment;

    {"\n    ".join(f"ShaderProgram {x};" for x, _ in programs)}

    static Shaders create() {{ return {{}}; }};

  private:
    Shaders();
}};
"""

    with open(output, "a") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace shader_data {{
    {"\n    ".join(format_array(f"vertex_{name}", path) for name, path in vertex)}
    {"\n    ".join(format_array(f"fragment_{name}", path) for name, path in fragment)}
}};

assets::VertexShaders::VertexShaders():
    {",\n        ".join(f"{x}(Shader::vertex(shader_data::vertex_{x}))" for x, _ in vertex)} {{}}

assets::FragmentShaders::FragmentShaders():
    {",\n        ".join(f"{x}(Shader::fragment(shader_data::fragment_{x}))" for x, _ in fragment)} {{}}

assets::Shaders::Shaders():
    vertex(assets::VertexShaders::create()),
    fragment(assets::FragmentShaders::create()),
    {",\n    ".join(f"{x}(ShaderProgram::create({{ &vertex.{program.vertex}, &fragment.{program.fragment} }}))" for x, program in programs)} {{}}
"""

    with open(output2, "w") as output_file:
        output_file.write(output_text)


assets = Path(sys.argv[1])
output = Path(sys.argv[2])

# build_sounds(assets / "sounds", output)

main_output = output / "assets.hpp"
with open(main_output, "w") as output_file:
    output_file.write("""#pragma once

#include "../src/sound.hpp"
#include "../src/texture.hpp"
#include "../src/mesh.hpp"
#include "../src/shader.hpp"

namespace assets {""")

build_sounds_real(assets / "sounds", main_output, output / "out0.cpp")
build_textures(assets / "textures", main_output, output / "out1.cpp")
build_meshes(assets / "meshes", main_output, output / "out2.cpp")
build_shaders(assets / "shaders", main_output, output / "out3.cpp")

with open(main_output, "a") as output_file:
    output_file.write("};")
