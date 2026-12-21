#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
include=(-I Sources/TVMedia/include)
if [[ "$(uname -s)" != Darwin ]]; then
  # Layout-only stand-in; the Apple CI check uses the real SDK.
  mkdir -p "$work/CoreAudioTypes"
  cat > "$work/CoreAudioTypes/CoreAudioTypes.h" <<'HEADER'
#pragma once
#include <stdint.h>
typedef uint32_t UInt32;
typedef struct { UInt32 mNumberChannels, mDataByteSize; void *mData; } AudioBuffer;
typedef struct { UInt32 mNumberBuffers; AudioBuffer mBuffers[1]; } AudioBufferList;
HEADER
  include+=(-I "$work")
fi
"${CC:-cc}" -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter \
  "${include[@]}" Sources/TVMedia/MusicSound.c Tests/PersonalDSP/MusicScenePCM.c -lm -o "$work/music-scene-pcm"
"$work/music-scene-pcm"
