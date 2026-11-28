#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0+
"""Compile representative stereo TFX variants without a GPU (requires glslangValidator)."""
from itertools import product
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
WRAPPERS = """
#define gpu_bitwise_and(a, b) ((a) & (b))
#define gpu_matrix_element(value, column, row) ((value)[(column)][(row)])
"""


def variants(stage, vulkan):
    if stage == "vert":
        return [dict(VS_EXPAND=e, VS_TME=t, VS_FST=f, VS_IIP=i)
                for e, t, f, i in product(range(6), range(2), range(2), range(2))]
    return [dict(PS_TFX=t, PS_DEPTH_FMT=d, PS_FST=f, PS_IIP=1,
                 PS_SCANMSK=s, PS_DITHER=m)
            for t, d, f, s, m in product([0, 4], [0, 1, 2], [0, 1], [0, 1], [0, 1, 2])]


def check_backend(work, vulkan):
    backend = "vulkan" if vulkan else "opengl"
    device = "Vulkan/GSDeviceVK.cpp" if vulkan else "OpenGL/GSDeviceOGL.cpp"
    cpp = (ROOT / "pcsx2/GS/Renderers" / device).read_text()
    count = 0
    for stage in ("vert", "frag"):
        filename = "tfx.glsl" if vulkan else ("tfx_vgs.glsl" if stage == "vert" else "tfx_fs.glsl")
        source = (ROOT / "bin/resources/shaders" / backend / filename).read_text()
        if vulkan:
            macros = set(re.findall(r'AddMacro\(ss, "([A-Z0-9_]+)"', cpp))
        else:
            macros = set(re.findall(r"\b(?:VS|PS)_[A-Z0-9_]+", source))
            macros -= set(re.findall(r"^\s*#define\s+(\w+)", source, re.M))
        for variant in variants(stage, vulkan):
            defines = dict.fromkeys(sorted(macros), 0)
            defines.update(variant)
            defines["DISABLE_TEXTURE_BARRIER"] = 1
            header = "#version 460 core\n" if vulkan else "#version 450 core\n"
            if vulkan:
                header += "#extension GL_EXT_samplerless_texture_functions : require\n"
            header += "#define " + ("VERTEX_SHADER" if stage == "vert" else "FRAGMENT_SHADER") + " 1\n"
            if not vulkan:
                header += "#define " + ("vs_main" if stage == "vert" else "ps_main") + " main\n"
            header += "".join(f"#define {key} {value}\n" for key, value in defines.items())
            path = work / f"{backend}.{stage}"
            path.write_text(header + WRAPPERS + source)
            command = ["glslangValidator", "-S", stage, str(path)]
            if vulkan:
                command += ["-V", "--target-env", "vulkan1.1", "-o", str(work / "tfx.spv")]
            result = subprocess.run(command, capture_output=True, text=True)
            if result.returncode:
                raise SystemExit(f"{backend} {stage} {variant}\n{result.stdout}{result.stderr}")
            count += 1
    print(f"Compiled {count} {backend} TFX shader variants", flush=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="armsx2-stereo-shaders-") as directory:
        for vulkan in (True, False):
            check_backend(Path(directory), vulkan)
