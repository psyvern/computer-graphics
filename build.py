import os
import sys
from pathlib import Path

assets = Path(sys.argv[1])
sounds = sorted(
    x.removesuffix(".wav") for x in os.listdir(assets / "sounds") if x.endswith(".wav")
)

output_text = f"""struct AudioManagerBuffers {{
    {"\n    ".join(f"AudioBuffer {x};" for x in sounds)}

    static AudioManagerBuffers create() {{ return {{}}; }}

  private:
    AudioManagerBuffers(): 
        {",\n        ".join(f'{x}(AudioBuffer::load("assets/sounds/{x}.wav"))' for x in sounds)} {{}}
}};
"""

with open(sys.argv[2], "w") as output:
    output.write(output_text)
