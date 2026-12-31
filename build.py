import os
import sys
import tomllib
from abc import abstractmethod
from collections.abc import Iterable
from dataclasses import dataclass
from enum import Enum
from pathlib import Path
from typing import Any, Self, final, override

IS_WINDOWS = sys.platform == "win32"


def snake_to_pascal(text: str) -> str:
    return "".join(word.capitalize() for word in text.split("_"))


def indent(text: str) -> str:
    return "\n    ".join(text.splitlines())


def extension(path: Path) -> str:
    return path.name.rsplit(".", 1)[1]


def mtime_with_subdirs(path: Path):
    return max(os.path.getmtime(x) for x, _, _ in os.walk(path))


def should_update(input: Path, output: Path) -> bool:
    return (not os.path.exists(output)) or mtime_with_subdirs(input) > os.path.getmtime(
        output
    )


def bool_to_str(value: bool) -> str:
    return "true" if value else "false"


@dataclass
class Asset:
    path: list[str]

    def data_path(self) -> str:
        return "data::" + "::".join(self.path)

    def name(self) -> str:
        return self.path[-1]

    @abstractmethod
    def type(self) -> str:
        """The corresponding C++ type"""

    @abstractmethod
    def constructor(self) -> str:
        """The function to call in a constructor parameter"""

    @abstractmethod
    def headers(self) -> set[str]:
        """The list of headers to include"""

    @abstractmethod
    def data_text(self, base: Path) -> str:
        """
        The text to generate in the `data` namespace

        :param base: the root of the asset directory
        """
        ...

    @abstractmethod
    def header_text(self) -> str:
        return ""

    @abstractmethod
    def impl_text(self) -> str:
        return ""

    @final
    def read(base: Path, path: list[str], config: dict[str, Any]) -> "Asset | None":
        if path[-1].startswith("."):
            return None

        input = base / "/".join(path)
        if input.is_dir():
            config: dict[str, Any] = {}
            if os.path.exists(input / "config.toml"):
                with (input / "config.toml").open("rb") as f:
                    config = tomllib.load(f)

            children = sorted(
                filter(
                    None,
                    (
                        DataAsset.read(base, path + [x], config)
                        for x in os.listdir(input)
                    ),
                ),
                key=lambda x: (isinstance(x, DataAsset), x.name()),
            )

            return AssetDir(path, children)

        basename = path.pop()
        if "." not in basename:
            return None

        name, extension = basename.split(".", 1)
        if name[0].isnumeric():
            name = "_" + name

        cfg = config.get(name, None)

        path = path + [name]

        match extension:
            case "wav":
                return Sound.from_config(path, input, cfg)
            case "png":
                return Texture.from_config(path, input, cfg)
            case "obj":
                return Mesh.from_config(path, input, cfg)
            case "glsl":
                return Shader.from_config(path, input, cfg)
            case "toml":
                if input.parent.name == "shaders":
                    return ShaderProgram.from_config(path, input, cfg)
            case "txt":
                match input.parent.name:
                    case "profiles":
                        return TrackProfile.from_config(path, input, cfg)
                    case "segments":
                        return TrackSegment.from_config(path, input, cfg)
                    case _:
                        return None
            case _:
                return None


@dataclass
class DataAsset(Asset):
    extension: str

    @override
    @final
    def data_text(self, base: Path) -> str:
        path = base / ("/".join(self.path) + "." + self.extension)

        if IS_WINDOWS:
            data = path.read_bytes()
            size = len(data)
            return f"""static constexpr std::array<u8, {size}> {self.name()} = {{ {", ".join(map(str, data))} }};"""
        else:
            size = os.path.getsize(path)
            return f"""static constexpr std::array<u8, {size}> {self.name()} = {{\n    #embed "{path}"\n}};"""

    @classmethod
    def from_config(cls, path: list[str], input: Path, config) -> Self:
        return cls(path, extension(input))

    @abstractmethod
    def header(self) -> str:
        """The location of the C++ type definition"""

    @override
    @final
    def headers(self) -> set[str]:
        return {self.header()}

    @abstractmethod
    def additional(self) -> str | None:
        """Additional code to add to the parent's constructor"""
        return None

    def generate_data(self) -> bool:
        """Whether an array with the contents of the file should be generated"""
        return True


@dataclass
class Sound(DataAsset):
    volume: float | None

    @classmethod
    @override
    def from_config(cls, path: list[str], input: Path, config) -> Self:
        return cls(path, extension(input), config)

    def type(self) -> str:
        return "AudioBuffer"

    def header(self) -> str:
        return "../src/sound.hpp"

    def constructor(self) -> str:
        return f"AudioBuffer::load({self.data_path()})"

    def additional(self) -> str | None:
        if self.volume is None:
            return None

        return f"{self.name()}.volume = {self.volume}"


@dataclass
class Texture(DataAsset):
    nearest: bool | None

    @classmethod
    @override
    def from_config(cls, path: list[str], input: Path, config) -> Self:
        return cls(path, extension(input), config)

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
class Mesh(DataAsset):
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
class Shader(DataAsset):
    _type: ShaderType

    @classmethod
    @override
    def from_config(cls, path: list[str], input: Path, config) -> Self:
        return cls(
            path,
            extension(input),
            ShaderType.VERTEX if input.parent.name == "vertex" else ShaderType.FRAGMENT,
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
class ShaderProgram(DataAsset):
    vertex: str
    fragment: str

    @classmethod
    @override
    def from_config(cls, path: list[str], input: Path, config) -> Self:
        with input.open("rb") as f:
            config = tomllib.load(f)
            return cls(path, extension(input), config["vertex"], config["fragment"])

    def type(self) -> str:
        return "ShaderProgram"

    def header(self) -> str:
        return "../src/shader.hpp"

    def constructor(self) -> str:
        return f"ShaderProgram::create({{ &vertex.{self.vertex}, &fragment.{self.fragment} }})"


@dataclass
class TrackProfile(DataAsset):
    def type(self) -> str:
        return "TrackProfile"

    def header(self) -> str:
        return "../src/track.h"

    def constructor(self) -> str:
        return f"TrackProfile::fromData({self.data_path()})"


@dataclass
class TrackSegment(DataAsset):
    def type(self) -> str:
        return "TrackSegment"

    def header(self) -> str:
        return "../src/track.h"

    def constructor(self) -> str:
        return f"TrackSegment::fromData({self.data_path()})"


@final
@dataclass
class AssetDir(Asset):
    children: list[Asset]

    def type(self) -> str:
        return snake_to_pascal(self.name())

    def type_path(self) -> str:
        return "assets::" + "::".join(snake_to_pascal(x) for x in self.path)

    def common_type(self) -> str | None:
        types = {
            child.type() for child in self.children if isinstance(child, DataAsset)
        }
        return types.pop() if len(types) == 1 else None

    def constructor(self) -> str:
        return f"{self.type_path()}::create()"

    def headers(self) -> set[str]:
        result = set()
        for x in self.children:
            result = result.union(x.headers())

        return result

    def header_text(self) -> str:
        struct_name = self.type()
        common_type = self.common_type()

        return f"""struct {struct_name} {{
{"".join(f"    {indent(child.header_text())}{child.type()} {child.name()};\n" for child in self.children)}
    static {struct_name} create();
{"" if common_type is None else f"    std::vector<const {common_type}*> all();"}

  private:
    {struct_name}();
}};

"""

    def data_text(self, base: Path) -> str:
        return f"""namespace {self.name()} {{
    {indent("\n".join(x.data_text(base) for x in self.children))}
}};
"""

    def impl_text(self) -> str:
        struct_name = self.type()
        common_type = self.common_type()
        type_path = self.type_path()

        def additional_calls(assets: Iterable[DataAsset]) -> str:
            return "\n    ".join(
                f"{x};" for x in filter(None, (asset.additional() for asset in assets))
            )

        return f"""
{type_path}::{struct_name}():
    {",\n    ".join(f"{x.name()}({x.constructor()})" for x in self.children)}
{{
    {additional_calls(x for x in self.children if isinstance(x, DataAsset))}
}}

{type_path} {type_path}::{struct_name}::create() {{ return {{}}; }}
{
            ""
            if common_type is None
            else f'''\nstd::vector<const {common_type}*> {type_path}::all() {{
    return {{{"".join(f"\n        &{x.name()}," for x in self.children if isinstance(x, DataAsset))}
    }};
}}
'''
        }{"".join(x.impl_text() for x in self.children)}"""


def build_subdir(input: Path, subdir: str, output: Path, index: int):
    asset = Asset.read(input, [subdir], {})
    if asset is None:
        return

    text = f"""#pragma once
{"".join(f'\n#include "{x}"' for x in asset.headers())}

namespace assets {{
{asset.header_text()}}};
"""

    (output / f"assets{index}.hpp").write_text(text)

    text = f"""#include "assets{index}.hpp"
#include <array>
#include <cstdint>

namespace data {{
{asset.data_text(input)}
}};

{asset.impl_text()}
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
            build_subdir(assets, "sounds", output, 0)
        if update_1:
            build_subdir(assets, "textures", output, 1)
        if update_2:
            build_subdir(assets, "meshes", output, 2)
        if update_3:
            build_subdir(assets, "shaders", output, 3)
        if update_4:
            build_subdir(assets, "segments", output, 4)
        if update_5:
            build_subdir(assets, "profiles", output, 5)


main(Path(sys.argv[1]), Path(sys.argv[2]))
