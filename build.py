import os
import sys
import tomllib
from abc import abstractmethod
from dataclasses import dataclass
from enum import Enum
from pathlib import Path
from typing import Any, Self, final, override


def snake_to_pascal(text: str) -> str:
    return "".join(word.capitalize() for word in text.split("_"))


@dataclass
class Asset:
    name: str
    path: Path

    @final
    def from_path(path: Path, config: dict[str, Any]) -> "Asset | None":
        base = path.name
        if "." not in base:
            return None

        name, extension = base.split(".", 1)
        if name[0].isnumeric():
            name = "_" + name

        cfg = config.get(name, None)

        match extension:
            case "wav":
                return Sound.from_config(name, path, cfg)
            case "png":
                return Texture.from_config(name, path, cfg)
            case "obj":
                return Mesh.from_config(name, path, cfg)
            case "glsl":
                return Shader.from_config(name, path, cfg)
            case "toml":
                if path.parent.name == "shaders":
                    return ShaderProgram.from_config(name, path, cfg)
            case "txt":
                match path.parent.name:
                    case "profiles":
                        return TrackProfile.from_config(name, path, cfg)
                    case "segments":
                        return TrackSegment.from_config(name, path, cfg)
                    case _:
                        return None
            case _:
                return None

    @classmethod
    def from_config(cls, name: str, path: Path, config) -> Self:
        return cls(name, path)

    def data_path(self) -> str:
        return f"data::{self.name}"

    @abstractmethod
    def type(self) -> str:
        """The corresponding C++ type"""

    @abstractmethod
    def header(self) -> str:
        """The location of the C++ type definition"""

    @abstractmethod
    def constructor(self) -> str:
        """The function that creates the C++ object"""

    @abstractmethod
    def additional(self) -> str | None:
        """Additional code to add to the parent's constructor"""
        return None

    def generate_data(self) -> bool:
        """Whether an array with the contents of the file should be generated"""
        return True


@dataclass
class Sound(Asset):
    volume: float | None

    @classmethod
    @override
    def from_config(cls, name: str, path: Path, config) -> Self:
        return cls(name, path, config)

    def type(self) -> str:
        return "AudioBuffer"

    def header(self) -> str:
        return "../src/sound.hpp"

    def constructor(self) -> str:
        return f"AudioBuffer::load({self.data_path()})"

    def additional(self) -> str | None:
        if self.volume is None:
            return None

        return f"{self.name}.volume = {self.volume}"


@dataclass
class Texture(Asset):
    nearest: bool | None

    @classmethod
    @override
    def from_config(cls, name: str, path: Path, config) -> Self:
        return cls(name, path, config)

    def type(self) -> str:
        return "Texture2D"

    def header(self) -> str:
        return "../src/texture.hpp"

    def constructor(self) -> str:
        if self.nearest is None:
            return f"Texture2D::read2({self.data_path()})"
        else:
            return f"Texture2D::read2({self.data_path()}, {bool_to_str(self.nearest)})"


@dataclass
class Mesh(Asset):
    def type(self) -> str:
        return "Mesh"

    def header(self) -> str:
        return "../src/mesh.hpp"

    def constructor(self) -> str:
        return f"Mesh::read({self.data_path()})"


class ShaderType(Enum):
    VERTEX = 0
    FRAGMENT = 1


@dataclass
class Shader(Asset):
    _type: ShaderType

    @classmethod
    @override
    def from_config(cls, name: str, path: Path, config) -> Self:
        return cls(
            name,
            path,
            ShaderType.VERTEX if path.parent.name == "vertex" else ShaderType.FRAGMENT,
        )

    def type(self) -> str:
        return "Shader"

    def header(self) -> str:
        return "../src/shader.hpp"

    def constructor(self) -> str:
        match self._type:
            case ShaderType.VERTEX:
                return f"Shader::vertex({self.data_path()})"
            case ShaderType.FRAGMENT:
                return f"Shader::fragment({self.data_path()})"


@dataclass
class ShaderProgram(Asset):
    vertex: str
    fragment: str

    @classmethod
    @override
    def from_config(cls, name: str, path: Path, config) -> Self:
        with path.open("rb") as f:
            config = tomllib.load(f)
            return cls(name, path, config["vertex"], config["fragment"])

    def type(self) -> str:
        return "ShaderProgram"

    def header(self) -> str:
        return "../src/shader.hpp"

    def constructor(self) -> str:
        return f"ShaderProgram::create({{ &vertex.{self.vertex}, &fragment.{self.fragment} }})"


@dataclass
class TrackProfile(Asset):
    def type(self) -> str:
        return "TrackProfile"

    def header(self) -> str:
        return "../src/track.h"

    def constructor(self) -> str:
        return f"TrackProfile::fromData({self.data_path()})"


@dataclass
class TrackSegment(Asset):
    def type(self) -> str:
        return "TrackSegment"

    def header(self) -> str:
        return "../src/track.h"

    def constructor(self) -> str:
        return f"TrackSegment::fromData({self.data_path()})"


def mtime_with_subdirs(path: Path):
    return max(os.path.getmtime(x) for x, _, _ in os.walk(path))


def should_update(input: Path, output: Path) -> bool:
    return (not os.path.exists(output)) or mtime_with_subdirs(input) > os.path.getmtime(
        output
    )


def bool_to_str(value: bool) -> str:
    return "true" if value else "false"


def format_bytes(data: bytes) -> str:
    return f'bytes_literals::to_bytes("{data.hex()}")'


def format_array(name: str, path: Path) -> str:
    data = path.read_bytes()
    size = len(data)
    # size = os.path.getsize(path)

    return f"""static const std::array<u8, {size}> {name} = {format_bytes(data)};"""
    # return f"""static constexpr std::array<u8, {size}> {name} = {{
    #     #embed "{path}"
    # }};"""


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
            with path.open("rb") as f:
                config = tomllib.load(f)
                return cls(config["vertex"], config["fragment"])

    programs = sorted(
        (x.removesuffix(".toml"), ShaderProgram.read(input / x))
        for x in os.listdir(input)
        if x.endswith(".toml")
    )

    text = f"""#pragma once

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

    output.write_text(text)

    text = f"""#include "assets3.hpp"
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

    output2.write_text(text)


def build_subdir(input: Path, output: Path, index: int):
    struct_name = snake_to_pascal(input.name)

    config: dict[str, Any] = {}
    if os.path.exists(input / "config.toml"):
        with (input / "config.toml").open("rb") as f:
            config = tomllib.load(f)

    assets = sorted(
        filter(
            None,
            (Asset.from_path(input / path, config) for path in os.listdir(input)),
        ),
        key=lambda x: x.name,
    )

    value_types = {asset.type() for asset in assets}
    value_type = value_types.pop() if len(value_types) == 1 else None

    text = f"""#pragma once
{"".join(f'\n#include "{x}"' for x in {asset.header() for asset in assets})}

namespace assets {{
struct {struct_name} {{
    {"\n    ".join(f"{asset.type()} {asset.name};" for asset in assets)}

    static {struct_name} create();
    {"" if value_type is None else f"\n    std::vector<const {value_type}*> all();"}

  private:
    {struct_name}();
}};
}};
"""

    (output / f"assets{index}.hpp").write_text(text)

    text = f"""#include "assets{index}.hpp"
#include "../bytes_literal.hpp"
#include <cstdint>
#include <experimental/array>

namespace data {{
    {"\n    ".join(format_array(asset.name, asset.path) for asset in assets)}
}};

assets::{struct_name}::{struct_name}():
    {",\n    ".join(f"{asset.name}({asset.constructor()})" for asset in assets)}
{{
{
        "\n".join(
            f"    {x};"
            for x in filter(
                None,
                (asset.additional() for asset in assets),
            )
        )
    }
}}

assets::{struct_name} assets::{struct_name}::create() {{ return {{}}; }}
{
        ""
        if value_type is None
        else f'''\nstd::vector<const {value_type}*> assets::{struct_name}::all() {{
    return {{{"".join(f"\n        &{x.name}," for x in assets)}
    }};
}}
'''
    }
"""

    (output / f"out{index}.cpp").write_text(text)


def main(assets: Path, output: Path):
    update_0 = should_update(assets / "sounds", output / "out0.cpp")
    update_1 = should_update(assets / "textures", output / "out1.cpp")
    update_2 = should_update(assets / "meshes", output / "out2.cpp")
    update_3 = should_update(assets / "shaders", output / "out3.cpp")
    update_4 = should_update(assets / "segments", output / "out4.cpp")
    update_5 = should_update(assets / "profiles", output / "out5.cpp")

    assets_header = (
        f"#pragma once\n{''.join(f'\n#include "assets{i}.hpp"' for i in range(6))}"
    )
    assets_header_path = output / "assets.hpp"
    if (
        not assets_header_path.exists()
        or assets_header_path.read_text() != assets_header
    ):
        assets_header_path.write_text(assets_header)

    if update_0 or update_1 or update_2 or update_3 or update_4 or update_5:
        if update_0:
            build_subdir(assets / "sounds", output, 0)
        if update_1:
            build_subdir(assets / "textures", output, 1)
        if update_2:
            build_subdir(assets / "meshes", output, 2)
        if update_3:
            build_shaders(
                assets / "shaders", output / "assets3.hpp", output / "out3.cpp"
            )
        if update_4:
            build_subdir(assets / "segments", output, 4)
        if update_5:
            build_subdir(assets / "profiles", output, 5)


main(Path(sys.argv[1]), Path(sys.argv[2]))
