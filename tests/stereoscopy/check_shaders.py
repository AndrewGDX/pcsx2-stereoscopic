#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0+
"""Compile representative stereo TFX variants without a GPU (requires glslangValidator)."""
from itertools import product
from pathlib import Path
import re
import struct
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


def check_backend(work, vulkan, gles=0):
    shader_backend = "vulkan" if vulkan else "opengl"
    backend = f"gles{gles}" if gles else shader_backend
    device = "Vulkan/GSDeviceVK.cpp" if vulkan else "OpenGL/GSDeviceOGL.cpp"
    cpp = (ROOT / "pcsx2/GS/Renderers" / device).read_text()
    count = 0
    linked = 0
    vertex_sources = {}
    for stage in ("vert", "frag"):
        filename = "tfx.glsl" if vulkan else ("tfx_vgs.glsl" if stage == "vert" else "tfx_fs.glsl")
        source = (ROOT / "bin/resources/shaders" / shader_backend / filename).read_text()
        if vulkan:
            macros = set(re.findall(r'AddMacro\(ss, "([A-Z0-9_]+)"', cpp))
        else:
            macros = set(re.findall(r"\b(?:VS|PS|HAS|GPU_PROFILE)_[A-Z0-9_]+", source))
            macros.add("DEPTH_FEEDBACK_SUPPORT")
            macros -= set(re.findall(r"^\s*#define\s+(\w+)", source, re.M))
            # Some runtime inputs also have conditional overrides in the shader.
            # They still need their initial header values on strict ES compilers.
            macros.update(re.findall(r'#define ((?:VS|PS|HAS|GPU_PROFILE)_[A-Z0-9_]+)', cpp))
        for variant in variants(stage, vulkan):
            defines = dict.fromkeys(sorted(macros), 0)
            defines.update(variant)
            defines["DISABLE_TEXTURE_BARRIER"] = 1
            header = "#version 460 core\n" if vulkan else "#version 450 core\n"
            if gles:
                # Match the Android ES header, including the optional ES 3.1 IO
                # block extension. A desktop GLSL compile cannot validate ES.
                header = f"#version {gles} es\n"
                if gles == 310:
                    header += "#extension GL_EXT_shader_io_blocks : require\n"
                header += "precision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
                defines["DISABLE_DUAL_SOURCE"] = 1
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
            if stage == "vert" and variant["VS_TME"] == 1 and variant["VS_FST"] == 1:
                vertex_sources[(variant["VS_EXPAND"], variant["VS_IIP"])] = path.read_text()
            if vulkan:
                check_uniform_offsets(work / "tfx.spv", stage)
            count += 1
    # A shader can compile separately and still disagree with its paired stage.
    # Link both flat and interpolated color interfaces for every expansion path.
    fragment = path.read_text()
    for (expand, iip), vertex in vertex_sources.items():
        vert = work / f"{backend}-link.vert"
        frag = work / f"{backend}-link.frag"
        vert.write_text(vertex)
        frag.write_text(re.sub(r"#define PS_IIP \d+", f"#define PS_IIP {iip}", fragment))
        command = ["glslangValidator", "-l", str(vert), str(frag)]
        if vulkan:
            command += ["-V", "--target-env", "vulkan1.1", "-o", str(work / "linked.spv")]
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode:
            raise SystemExit(f"{backend} link expand={expand} iip={iip}\n{result.stdout}{result.stderr}")
        linked += 1
    print(f"Compiled {count} {backend} TFX shader variants", flush=True)
    print(f"Linked {linked} {backend} vertex/fragment interfaces", flush=True)


def check_uniform_offsets(path, stage):
    """Reflect std140 offsets from real SPIR-V, paired with GSDevice.h assertions."""
    words = struct.unpack(f"<{path.stat().st_size // 4}I", path.read_bytes())
    names, offsets = {}, {}
    index = 5  # SPIR-V header
    while index < len(words):
        size, opcode = words[index] >> 16, words[index] & 0xffff
        args = words[index + 1:index + size]
        if opcode == 6:  # OpMemberName
            name = struct.pack(f"<{len(args) - 2}I", *args[2:]).split(b"\0", 1)[0].decode()
            names[(args[0], args[1])] = name
        elif opcode == 72 and args[2] == 35:  # OpMemberDecorate Offset
            offsets[(args[0], args[1])] = args[3]
        index += size
    actual = {names[key]: value for key, value in offsets.items() if key in names}
    expected = {"StereoParams": 48, "StereoDepth": 64} if stage == "vert" else {
        "StereoRemap": 304, "StereoClipParams": 320, "StereoScissorLeft": 336,
        "StereoScissorRight": 352, "StereoDrawLeft": 368, "StereoDrawRight": 384,
        "StereoSource": 400, "StereoTarget": 416}
    for name, offset in expected.items():
        if actual.get(name) != offset:
            raise SystemExit(f"{stage} {name}: SPIR-V offset {actual.get(name)}, CPU offset {offset}")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="armsx2-stereo-shaders-") as directory:
        for vulkan in (True, False):
            check_backend(Path(directory), vulkan)
        for gles in (310, 320):
            check_backend(Path(directory), False, gles)
