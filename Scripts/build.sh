#!/usr/bin/env bash
# Linux / macOS host build. Linux hosts can build Linux and Android; Windows .exe needs a Windows host.
# Usage: Scripts/build.sh /path/to/UnrealEngine [Android|Linux]
set -euo pipefail
UE_ROOT="${1:?path to Unreal Engine}"
PLATFORM="${2:-Android}"
DIR="$(cd "$(dirname "$0")/.." && pwd)"
EXTRA=()
[ "$PLATFORM" = "Android" ] && EXTRA+=(-cookflavor=ASTC)
"$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$DIR/DeadHour.uproject" -noP4 -platform="$PLATFORM" -clientconfig=Shipping \
  -build -cook -stage -pak -package -archive -archivedirectory="$DIR/Build/Packaged/$PLATFORM" \
  -utf8output "${EXTRA[@]}"
echo "Done: $DIR/Build/Packaged/$PLATFORM"
