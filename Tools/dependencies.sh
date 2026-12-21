#!/usr/bin/env bash
# Optional development tools, installed privately on Ubuntu 24.04 x86-64.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
prefix="${TIDELINE_TOOLS:-$HOME/.local/opt/tideline-tools}"
cache="$PWD/.work/install-deps"
mkdir -p "$cache" "$prefix"
for cmd in apt-get dpkg-deb g++ make; do
    command -v "$cmd" >/dev/null || { echo "Required system tool missing: $cmd"; exit 1; }
done
packages=(libsdl2-dev libglm-dev libvulkan-dev vulkan-tools clang-18 libclang-common-18-dev libclang-rt-18-dev xvfb)
if [[ ! -e /usr/include/GL/glcorearb.h ]]; then packages+=(libgl-dev libglx-dev); fi
if [[ ! -e /usr/include/zlib.h ]]; then packages+=(zlib1g-dev); fi
if [[ ! -e /usr/lib/x86_64-linux-gnu/libclang-cpp.so.18.1 ]]; then packages+=(libclang-cpp18); fi
if [[ ! -e /usr/lib/x86_64-linux-gnu/libLLVM.so.18.1 ]]; then packages+=(libllvm18); fi
(
    cd "$cache"
    if [[ "${1:-}" != --offline ]]; then apt-get download "${packages[@]}"; fi
    for package in "${packages[@]}"; do
        shopt -s nullglob
        files=("${package}"_*.deb)
        if (( ${#files[@]} == 0 )); then echo "Missing package: $package"; exit 1; fi
        dpkg-deb --extract "${files[-1]}" "$prefix"
    done
)
printf 'export PATH=%q:"$PATH"\nexport LD_LIBRARY_PATH=%q"${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"\n' \
    "$prefix/usr/bin" "$prefix/usr/lib/x86_64-linux-gnu" > "$prefix/env.sh"
source "$prefix/env.sh"
clang++-18 --version | head -1
vulkaninfo --summary | grep deviceName
echo "Build tools installed in $prefix"
