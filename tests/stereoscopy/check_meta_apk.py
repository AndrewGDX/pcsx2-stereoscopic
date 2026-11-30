"""Check universal-APK Meta packaging without running Android or using a device."""
import argparse
from pathlib import Path
import struct
import zipfile


def dex_classes(data):
    if data[:4] != b"dex\n":
        raise ValueError("Expected a standard DEX file")
    string_count, strings_offset, type_count, types_offset = struct.unpack_from("<4I", data, 0x38)
    class_count, classes_offset = struct.unpack_from("<2I", data, 0x60)
    for index in range(class_count):
        type_index = struct.unpack_from("<I", data, classes_offset + index * 32)[0]
        assert type_index < type_count
        string_index = struct.unpack_from("<I", data, types_offset + type_index * 4)[0]
        assert string_index < string_count
        offset = struct.unpack_from("<I", data, strings_offset + string_index * 4)[0]
        while data[offset] & 0x80:  # Skip the ULEB128 UTF-16 length.
            offset += 1
        offset += 1
        end = data.index(b"\0", offset)
        yield data[offset:end].decode("utf-8")


def check_classes(classes):
    stubs = sorted(name for name in classes if name.startswith("Lmetavr/"))
    assert not stubs, f"OS JSDK stubs must never ship in the APK: {stubs}"
    for name in ("MetaStereoApi", "MetaStereoSupport"):
        assert f"Lcom/armsx2/runtime/{name};" in classes, f"Missing or renamed Meta boundary: {name}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("artifact", type=Path, help="APK, DEX, or directory containing minified DEX files")
    args = parser.parse_args()
    classes = set()
    if args.artifact.suffix == ".apk":
        with zipfile.ZipFile(args.artifact) as apk:
            for name in apk.namelist():
                if name.startswith("classes") and name.endswith(".dex"):
                    classes.update(dex_classes(apk.read(name)))
            native = apk.read("lib/arm64-v8a/libemucore.so")
            for method in ("Environment", "DesiredStereo", "Reason", "BeginTransition", "Quiesced",
                           "CommitTransition", "Committed", "DestroySurface", "BufferSize"):
                symbol = f"Java_com_armsx2_runtime_MetaStereoSupport_native{method}".encode()
                assert symbol + b"\0" in native, f"Missing JNI export: {symbol.decode()}"
    else:
        files = sorted(args.artifact.rglob("*.dex")) if args.artifact.is_dir() else [args.artifact]
        assert files, "No DEX files found"
        for filename in files:
            classes.update(dex_classes(filename.read_bytes()))
    check_classes(classes)
    print(f"Meta packaging passed ({len(classes)} classes; OS stubs absent, guarded boundaries preserved).")


if __name__ == "__main__":
    main()
