#!/usr/bin/env bash
# Readies a bare Ubuntu 22.04 container for the Linux build (D410), as root: JUCE's packages, Clang from LLVM's own
# repository, CMake and Ninja from PyPI (22.04's CMake is too old for the presets), nfpm for the .deb and .rpm, and
# Xvfb for the tests that open windows. Every version pinned. Built on 22.04 so the result runs on glibc 2.35 and
# newer; Clang uses 22.04's libstdc++ (GCC 12), which every newer system's library also serves.
set -euo pipefail

clangVersion=23
cmakeVersion=4.5.1
ninjaVersion=1.13.2
nfpmVersion=2.49.0
nfpmSha256=2afaa5ffb5e3493402e31e7c67a5a1fb42133e3f66fc315ca0051934125561c7

export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends \
    ca-certificates curl gnupg git python3-pip xz-utils file \
    libstdc++-12-dev libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev \
    libglu1-mesa-dev mesa-common-dev libegl-dev ladspa-sdk xvfb xauth \
    libwebkit2gtk-4.1-dev pkg-config

curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /usr/share/keyrings/llvm.gpg
echo "deb [signed-by=/usr/share/keyrings/llvm.gpg] https://apt.llvm.org/jammy/ llvm-toolchain-jammy-$clangVersion main" \
    > /etc/apt/sources.list.d/llvm.list
apt-get update
apt-get install -y --no-install-recommends "clang-$clangVersion" "lld-$clangVersion"
# The linux preset asks for plain clang and clang++.
ln -sf "/usr/bin/clang-$clangVersion" /usr/local/bin/clang
ln -sf "/usr/bin/clang++-$clangVersion" /usr/local/bin/clang++

pip3 install --no-cache-dir "cmake==$cmakeVersion" "ninja==$ninjaVersion"

curl -fsSL -o /tmp/nfpm.tar.gz \
    "https://github.com/goreleaser/nfpm/releases/download/v$nfpmVersion/nfpm_${nfpmVersion}_Linux_x86_64.tar.gz"
echo "$nfpmSha256  /tmp/nfpm.tar.gz" | sha256sum -c -
tar -xzf /tmp/nfpm.tar.gz -C /usr/local/bin nfpm
rm /tmp/nfpm.tar.gz

# The checkout belongs to the runner's user, the container runs as root: git would refuse it (source-archive.sh).
git config --global --add safe.directory '*'

clang++ --version | sed -n 1p
cmake --version | sed -n 1p
nfpm --version | sed -n 1p
