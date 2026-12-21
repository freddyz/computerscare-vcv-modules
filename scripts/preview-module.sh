#!/usr/bin/env bash
# Offscreen renders of real Rack module widgets, for local layout development.
set -euo pipefail
REPO_DIR=$(cd "$(dirname "$0")/.." && pwd)
RACK_PREVIEW_DIR=${RACK_SOURCE_DIR:-${RACK_DIR:-$HOME/dev/VCV-Rack/Rack}}
# The build environment often points RACK_DIR at the SDK, which lacks assets.
if [[ ! -d "$RACK_PREVIEW_DIR/res" && -d "$(dirname "$RACK_PREVIEW_DIR")/Rack/res" ]]; then
  RACK_PREVIEW_DIR="$(dirname "$RACK_PREVIEW_DIR")/Rack"
fi
OUTPUT_DIR=""
MODULE=phlooper
SCALE=2
BUILD_PLUGIN=1
PREVIEW_MODE=""
RENDERER=""
while (($#)); do
  case "$1" in
    [a-z0-9]*)
      MODULE=${1#computerscare-}
      [[ "$MODULE" =~ ^[a-z0-9][a-z0-9-]*$ ]] || { echo "Invalid module slug: $1" >&2; exit 2; }
      shift ;;
    --output) OUTPUT_DIR=$2; shift 2 ;;
    --scale) SCALE=$2; shift 2 ;;
    --renderer) RENDERER=$2; shift 2 ;;
    --browser) PREVIEW_MODE=browser; shift ;;
    --controls) PREVIEW_MODE=controls; shift ;;
    --no-build) BUILD_PLUGIN=0; shift ;;
    -h|--help)
      echo "Usage: scripts/preview-module.sh [MODULE-SLUG|groups|window-reopen] [--output DIR] [--scale 2] [--no-build] [--browser] [--controls] [--renderer cgl|glfw]"
      echo "RACK_DIR must contain a built Rack library and res/. No audio device or patch is opened."
      echo "Images and the preview executable default to ignored build/previews/."
      exit 0 ;;
    *) echo "Unknown option: $1" >&2; exit 2 ;;
  esac
done
if [[ -z "$PREVIEW_MODE" ]]; then
  if [[ "$MODULE" == phlooper ]]; then PREVIEW_MODE=scenarios; else PREVIEW_MODE=browser; fi
fi
# Blunch's copy/paste checks require an initialized GLFW clipboard.
if [[ "$MODULE" == blunch && "$PREVIEW_MODE" == controls ]]; then
  if [[ "$RENDERER" == cgl ]]; then
    echo "Blunch --controls needs clipboard access. Use --renderer glfw." >&2
    exit 2
  fi
  RENDERER=${RENDERER:-glfw}
fi
RENDERER=${RENDERER:-cgl}
case "$RENDERER" in
  cgl|glfw) ;;
  *) echo "Unknown renderer: $RENDERER (expected cgl or glfw)" >&2; exit 2 ;;
esac
if [[ ! -f "$RACK_PREVIEW_DIR/libRack.dylib" ]]; then
  echo "A built macOS Rack source tree is required. Set RACK_DIR (missing $RACK_PREVIEW_DIR/libRack.dylib)." >&2
  exit 1
fi
OUTPUT_DIR=${OUTPUT_DIR:-$REPO_DIR/build/previews/$MODULE}
mkdir -p "$OUTPUT_DIR" "$REPO_DIR/build/previews"
OUTPUT_DIR=$(cd "$OUTPUT_DIR" && pwd)
if [[ "$MODULE" == beekapoo ]]; then
  # Fundamental and our plugin both use the install name plugin.dylib. Give
  # the isolated test copy a unique identity; never modify the installed one.
  FUNDAMENTAL_SOURCE="$RACK_PREVIEW_DIR/plugins/Fundamental/plugin.dylib"
  FUNDAMENTAL_COPY="$REPO_DIR/build/previews/fundamental-preview.dylib"
  if [[ ! -f "$FUNDAMENTAL_COPY" || "$FUNDAMENTAL_SOURCE" -nt "$FUNDAMENTAL_COPY" ]]; then
    cp "$FUNDAMENTAL_SOURCE" "$FUNDAMENTAL_COPY"
    install_name_tool -id fnd.dylib "$FUNDAMENTAL_COPY"
  fi
  if [[ -n "${BEEKAPOO_EVERYTHING_STRESS:-}" ]]; then
    STRESS_PLUGINS=(Bogaudio AudibleInstruments Stoermelder-P1)
    if [[ -n "${BEEKAPOO_JOOPER_PLUGIN_DIR:-}" ]]; then STRESS_PLUGINS+=(NYSTHI); fi
    for PREVIEW_PLUGIN in "${STRESS_PLUGINS[@]}"; do
      PREVIEW_SOURCE="$RACK_PREVIEW_DIR/plugins/$PREVIEW_PLUGIN/plugin.dylib"
      if [[ "$PREVIEW_PLUGIN" == NYSTHI ]]; then PREVIEW_SOURCE="$BEEKAPOO_JOOPER_PLUGIN_DIR/plugin.dylib"; fi
      PREVIEW_COPY="$REPO_DIR/build/previews/$PREVIEW_PLUGIN-stress.dylib"
      if [[ ! -f "$PREVIEW_COPY" || "$PREVIEW_SOURCE" -nt "$PREVIEW_COPY" ]]; then
        cp "$PREVIEW_SOURCE" "$PREVIEW_COPY"
        install_name_tool -id "$PREVIEW_PLUGIN-stress.dylib" "$PREVIEW_COPY"
      fi
      if ! codesign --verify "$PREVIEW_COPY" 2>/dev/null; then
        codesign --force --sign - "$PREVIEW_COPY"
      fi
    done
  fi
  if [[ -n "${BEEKAPOO_AUDIBLE_RULES:-}" ]]; then
    AUDIBLE_SOURCE="$RACK_PREVIEW_DIR/plugins/AudibleInstruments/plugin.dylib"
    AUDIBLE_COPY="$REPO_DIR/build/previews/audible-preview.dylib"
    if [[ ! -f "$AUDIBLE_COPY" || "$AUDIBLE_SOURCE" -nt "$AUDIBLE_COPY" ]]; then
      cp "$AUDIBLE_SOURCE" "$AUDIBLE_COPY"
      install_name_tool -id audible-preview.dylib "$AUDIBLE_COPY"
    fi
  fi
fi
if [[ $BUILD_PLUGIN == 1 ]]; then
  make -C "$REPO_DIR" RACK_DIR="$RACK_PREVIEW_DIR" -j4
fi
if [[ ! -f "$REPO_DIR/plugin.dylib" ]]; then
  echo "Build plugin.dylib first, or omit --no-build." >&2
  exit 1
fi
PREVIEW_BIN="$REPO_DIR/build/previews/module-preview"
PREVIEW_SRC="$REPO_DIR/scripts/preview/runner.cpp"
if [[ "$MODULE" == window-reopen ]]; then
  RENDERER=glfw
  PREVIEW_BIN="$REPO_DIR/build/previews/window-reopen-check"
  PREVIEW_SRC="$REPO_DIR/scripts/preview/window-reopen.cpp"
fi
RACK_STAMP="$PREVIEW_BIN.rack-dir"
REBUILD_PREVIEW=0
if [[ ! -f "$RACK_STAMP" || "$(cat "$RACK_STAMP" 2>/dev/null)" != "$RACK_PREVIEW_DIR" ||
      ! -f "$PREVIEW_BIN" || "$REPO_DIR/plugin.dylib" -nt "$PREVIEW_BIN" ||
      "$RACK_PREVIEW_DIR/libRack.dylib" -nt "$PREVIEW_BIN" ||
      "$RACK_PREVIEW_DIR/src/window/Window.cpp" -nt "$PREVIEW_BIN" || "$0" -nt "$PREVIEW_BIN" ]]; then
  REBUILD_PREVIEW=1
elif [[ -n "$(find "$REPO_DIR/src" "$REPO_DIR/scripts/preview" \
    "$RACK_PREVIEW_DIR/include" "$RACK_PREVIEW_DIR/dep/include" \
    -type f -newer "$PREVIEW_BIN" -print -quit)" ]]; then
  REBUILD_PREVIEW=1
fi
if [[ $REBUILD_PREVIEW == 1 ]]; then
  echo "Building preview runner..."
  python3 "$REPO_DIR/scripts/preview/prepare-render-window.py" "$RACK_PREVIEW_DIR" "$REPO_DIR/build/previews/render-window.cpp"
c++ -std=c++11 -O2 -DARCH_MAC -Wno-deprecated-declarations -I"$RACK_PREVIEW_DIR/include" \
  -I"$RACK_PREVIEW_DIR/dep/include" -I"$REPO_DIR/src" \
  "$PREVIEW_SRC" "$REPO_DIR/build/previews/render-window.cpp" "$REPO_DIR/plugin.dylib" \
  -L"$RACK_PREVIEW_DIR" -lRack -framework OpenGL -framework CoreFoundation \
  -Wl,-rpath,"$REPO_DIR" -Wl,-rpath,"$RACK_PREVIEW_DIR" \
  -o "$PREVIEW_BIN"
  printf '%s\n' "$RACK_PREVIEW_DIR" > "$RACK_STAMP"
else
  echo "Using cached preview runner."
fi
RACK_PREVIEW_RENDERER="$RENDERER" DYLD_LIBRARY_PATH="$RACK_PREVIEW_DIR:$REPO_DIR${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}" \
  "$PREVIEW_BIN" "$REPO_DIR" "$RACK_PREVIEW_DIR" "$OUTPUT_DIR" "$SCALE" "$PREVIEW_MODE" "$MODULE"
