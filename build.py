import os
import sys
import tomllib
from pathlib import Path

assets = Path(sys.argv[1])
sounds = sorted(
    x.removesuffix(".wav") for x in os.listdir(assets / "sounds") if x.endswith(".wav")
)

config = {}
with open(assets / "sounds" / "sounds.toml", "rb") as f:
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

with open(sys.argv[2], "w") as output:
    output.write(output_text)
