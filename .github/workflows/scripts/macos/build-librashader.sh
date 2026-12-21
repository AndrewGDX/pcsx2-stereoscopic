#!/bin/bash
# Build the Intel runtime separately so adding Slang support reuses the existing Qt cache. (AI-assisted)
set -euo pipefail
prefix="$1"
work="$2"
version=0.12.1
digest=dfa1098ac5bda745bf0e0fc4797b0af441baaaae4b3c7f2982503d468cec9548
archive="librashader-v$version.tar.gz"
library="$prefix/lib/liblibrashader.dylib"
mkdir -p "$work" "$prefix/include/librashader" "$prefix/lib"
cd "$work"
if [ -f "$library" ] && [ -f "$prefix/include/librashader/librashader.h" ] && [ -f complete ] && [ "$(cat complete)" = "$digest" ]; then
	exit 0
fi
if ! printf '%s  %s\n' "$digest" "$archive" | shasum -sa 256 --check 2>/dev/null; then
	curl --fail --location --retry 3 -o "$archive" "https://github.com/SnowflakePowered/librashader/archive/refs/tags/$archive"
	printf '%s  %s\n' "$digest" "$archive" | shasum -a 256 --check
fi
tar xf "$archive"
(
	cd "librashader-librashader-v$version"
	cargo run --locked -p librashader-build-script -- --profile optimized --target x86_64-apple-darwin --stable -- --no-default-features --features runtime-vulkan,runtime-metal
	install -m 0644 include/librashader{,_ld}.h "$prefix/include/librashader/"
	for file in target/{x86_64-apple-darwin/,}optimized/{liblibrashader,librashader}.dylib; do
		if [ -f "$file" ]; then
			install -m 0755 "$file" "$library"
			install_name_tool -id "@rpath/liblibrashader.dylib" "$library"
			codesign --force --sign - "$library"
			exit 0
		fi
	done
	echo 'Missing librashader dylib' >&2
	exit 1
)
printf '%s\n' "$digest" > complete
