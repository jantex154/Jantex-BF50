#!/usr/bin/env bash
# Builds the BF-50 Plexi AU + VST3 (+ Standalone) on macOS (universal binary).
# Requirements: Xcode command line tools and CMake 3.22+.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
cmake -S "$ROOT" -B "$ROOT/build-mac" -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build "$ROOT/build-mac" --config Release --parallel
echo "AU:   $ROOT/build-mac/BF50Plexi_artefacts/Release/AU/BF-50 Plexi.component"
echo "VST3: $ROOT/build-mac/BF50Plexi_artefacts/Release/VST3/BF-50 Plexi.vst3"
echo "Copy them to ~/Library/Audio/Plug-Ins/Components and ~/Library/Audio/Plug-Ins/VST3"
