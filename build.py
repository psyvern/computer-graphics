import os
import sys
import tomllib
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path
from typing import Self


def mtime_with_subdirs(path: Path):
    return max(os.path.getmtime(x) for x, _, _ in os.walk(path))


def should_update(input: Path, output: Path) -> bool:
    return (not os.path.exists(output)) or mtime_with_subdirs(input) > os.path.getmtime(
        output
    )


def make_all(type: str, values: Iterable[str]) -> str:
    return f"""std::vector<const {type}*> all() const {{
        return {{{"".join(f"\n            &{x}," for x in values)}
        }};
    }}"""


def bool_to_str(value: bool) -> str:
    return "true" if value else "false"


def read_file(input: Path) -> bytes:
    with open(input, "rb") as input_file:
        return input_file.read()


def format_bytes(data: bytes) -> str:
    return f'bytes_literals::to_bytes("{data.hex()}")'


def format_array(name: str, path: Path) -> str:
    data = read_file(path)
    size = len(data)
    # size = os.path.getsize(path)

    return f"""static const std::array<u8, {size}> {name} = {format_bytes(data)};"""
    # return f"""static constexpr std::array<u8, {size}> {name} = {{
    #     #embed "{path}"
    # }};"""


def build_sounds(input: Path, output: Path, output2: Path):
    files = sorted(
        (x.removesuffix(".wav"), input / x)
        for x in os.listdir(input)
        if x.endswith(".wav")
    )

    config: dict[str, float] = {}
    with open(input / "config.toml", "rb") as f:
        config = tomllib.load(f)

    output_text = f"""#pragma once

#include "../src/sound.hpp"

namespace assets {{
struct Sounds {{
    {"\n    ".join(f"AudioBuffer {x};" for x, _ in files)}

    static Sounds create() {{ return {{}}; }}

  private:
    Sounds();
}};
}};
"""

    with open(output, "w") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets0.hpp"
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


def build_textures(input: Path, output: Path, output2: Path):
    files = sorted(
        (x.removesuffix(".png"), input / x)
        for x in os.listdir(input)
        if x.endswith(".png")
    )

    config: dict[str, bool] = {}
    with open(input / "config.toml", "rb") as f:
        config = tomllib.load(f)

    output_text = f"""#pragma once

#include "../src/texture.hpp"

namespace assets {{
struct Textures {{
    {"\n    ".join(f"Texture2D {x};" for x, _ in files)}

    static Textures create() {{ return {{}}; }}

  private:
    Textures();
}};
}};
"""

    with open(output, "w") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets1.hpp"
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

    output_text = f"""#pragma once

#include "../src/mesh.hpp"

namespace assets {{
struct Meshes {{
    {"\n    ".join(f"Mesh {x};" for x, _ in files)}

    static Meshes create() {{ return {{}}; }}

  private:
    Meshes();
}};
}};
"""

    with open(output, "w") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets2.hpp"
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

    output_text = f"""#pragma once

#include "../src/shader.hpp"

namespace assets {{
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
}};
"""

    with open(output, "w") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets3.hpp"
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


def build_segments(input: Path, output: Path, output2: Path):
    files = sorted((x.removesuffix(".txt"), input / x) for x in os.listdir(input))

    output_text = f"""#pragma once

#include "../src/track.h"

namespace assets {{
struct Segments {{
    {"\n    ".join(f"TrackSegment {x};" for x, _ in files)}

    static Segments create() {{ return {{}}; }};

    {make_all("TrackSegment", (x for x, _ in files))}

  private:
    Segments();
}};
}};
"""

    with open(output, "w") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets4.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace segment_data {{
    {"\n    ".join(format_array(name, path) for name, path in files)}
}};

assets::Segments::Segments():
    {",\n    ".join(f"{name}(TrackSegment::fromData(segment_data::{name}))" for name, _ in files)} {{}}
"""

    with open(output2, "w") as output_file:
        output_file.write(output_text)


def build_profiles(input: Path, output: Path, output2: Path):
    files = sorted((x.removesuffix(".txt"), input / x) for x in os.listdir(input))

    output_text = f"""#pragma once

#include "../src/track.h"

namespace assets {{
struct Profiles {{
    {"\n    ".join(f"TrackProfile {x};" for x, _ in files)}

    static Profiles create() {{ return {{}}; }};

    {make_all("TrackProfile", (x for x, _ in files))}

  private:
    Profiles();
}};
}};
"""

    with open(output, "w") as output_file:
        output_file.write(output_text)

    output_text = f"""#include "assets5.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace profile_data {{
    {"\n    ".join(format_array(name, path) for name, path in files)}
}};

assets::Profiles::Profiles():
    {",\n    ".join(f"{name}(TrackProfile::fromData(profile_data::{name}))" for name, _ in files)} {{}}
"""

    with open(output2, "w") as output_file:
        output_file.write(output_text)


def main(assets: Path, output: Path):
    update_0 = should_update(assets / "sounds", output / "out0.cpp")
    update_1 = should_update(assets / "textures", output / "out1.cpp")
    update_2 = should_update(assets / "meshes", output / "out2.cpp")
    update_3 = should_update(assets / "shaders", output / "out3.cpp")
    update_4 = should_update(assets / "segments", output / "out4.cpp")
    update_5 = should_update(assets / "profiles", output / "out5.cpp")

    assets_header = """#pragma once
#include "assets0.hpp"
#include "assets1.hpp"
#include "assets2.hpp"
#include "assets3.hpp"
#include "assets4.hpp"
#include "assets5.hpp"
"""
    assets_header_path = output / "assets.hpp"
    if (not assets_header_path.exists() or assets_header_path.read_text() != assets_header):
        with open(assets_header_path, "w") as output_file:
            output_file.write(assets_header)

    if update_0 or update_1 or update_2 or update_3 or update_4 or update_5:
        if update_0:
            build_sounds(
                assets / "sounds",
                output / "assets0.hpp",
                output / "out0.cpp",
            )
        if update_1:
            build_textures(
                assets / "textures",
                output / "assets1.hpp",
                output / "out1.cpp",
            )
        if update_2:
            build_meshes(
                assets / "meshes",
                output / "assets2.hpp",
                output / "out2.cpp",
            )
        if update_3:
            build_shaders(
                assets / "shaders",
                output / "assets3.hpp",
                output / "out3.cpp",
            )
        if update_4:
            build_segments(
                assets / "segments",
                output / "assets4.hpp",
                output / "out4.cpp",
            )
        if update_5:
            build_profiles(
                assets / "profiles",
                output / "assets5.hpp",
                output / "out5.cpp",
            )


main(Path(sys.argv[1]), Path(sys.argv[2]))
