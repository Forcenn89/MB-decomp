#!/usr/bin/env bash
# Build the native Linux version and install next to the user's imported data.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
if [[ $# -ne 1 ]]; then
    printf 'Usage: %s /absolute/path/to/MB\n' "$0" >&2
    exit 2
fi
if [[ ! -d "$1/Extracted/resources" || ! -d "$1/Extracted/midi" ]]; then
    printf 'The target must be your unpacked MB directory (with Extracted/resources and Extracted/midi).\n' >&2
    exit 2
fi
dest="$(cd -- "$1" && pwd -P)"
for tool in cmake c++ ninja pkg-config glslc; do
    command -v "$tool" >/dev/null || { echo "Missing build tool: $tool" >&2; exit 1; }
done
pkg-config --exists sdl2 SDL2_mixer SDL2_ttf || {
    echo 'Missing SDL2 development libraries (sdl2, SDL2_mixer, SDL2_ttf).' >&2; exit 1;
}
build="$root/build-linux"
args=()
if [[ -n "${MAGEBROS_SOUNDFONT:-}" ]]; then args+=("-DMAGEBROS_SOUNDFONT=$MAGEBROS_SOUNDFONT"); fi
cmake -S "$root/recovered/vulkan" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release "${args[@]}"
cmake --build "$build" --target MageBros_Launcher --parallel "${JOBS:-4}"
cmake --install "$build" --prefix "$dest"
printf '\nNative Linux build installed: %s/MageBros.sh\n' "$dest"
