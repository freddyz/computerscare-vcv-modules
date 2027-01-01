OUTPUT_DIR=${OUTPUT_DIR:-$BUILD_DIR/$MODULE}
mkdir -p "$OUTPUT_DIR" "$BUILD_DIR/bin"
OUTPUT_DIR=$(cd "$OUTPUT_DIR" && pwd)
if [[ $BUILD_PLUGIN == 1 ]]; then
  make -C "$REPO_DIR" RACK_DIR="$RACK_PREVIEW_DIR" -j4
fi
if [[ ! -f "$REPO_DIR/plugin.dylib" ]]; then
  echo "Build plugin.dylib first, or omit --no-build." >&2
  exit 1
fi
PREVIEW_BIN="$BUILD_DIR/bin/$RUNNER"
PREVIEW_SRC="$SOURCE_DIR/$RUNNER.cpp"
RUNNER_FLAGS=(-O2)
if [[ "${RACK_TEST_ASAN:-0}" == 1 ]]; then
  PREVIEW_BIN="$PREVIEW_BIN-asan"
  RUNNER_FLAGS=(-O0 -gline-tables-only -fsanitize=address -fno-omit-frame-pointer)
fi
RACK_STAMP="$PREVIEW_BIN.rack-dir"
REBUILD_PREVIEW=0
if [[ ! -f "$RACK_STAMP" || "$(cat "$RACK_STAMP" 2>/dev/null)" != "$RACK_PREVIEW_DIR" ||
      ! -f "$PREVIEW_BIN" || "$REPO_DIR/plugin.dylib" -nt "$PREVIEW_BIN" ||
      "$RACK_PREVIEW_DIR/libRack.dylib" -nt "$PREVIEW_BIN" ||
      "$RACK_PREVIEW_DIR/src/window/Window.cpp" -nt "$PREVIEW_BIN" || "$0" -nt "$PREVIEW_BIN" ]]; then
  REBUILD_PREVIEW=1
elif [[ -n "$(find "$REPO_DIR/src" "$REPO_DIR/scripts/rack" "$SOURCE_DIR" \
    "$RACK_PREVIEW_DIR/include" "$RACK_PREVIEW_DIR/dep/include" \
    -type f -newer "$PREVIEW_BIN" -print -quit)" ]]; then
  REBUILD_PREVIEW=1
fi
if [[ $REBUILD_PREVIEW == 1 ]]; then
  echo "Building $RUNNER..."
  python3 "$REPO_DIR/scripts/rack/prepare-render-window.py" "$RACK_PREVIEW_DIR" "$PREVIEW_BIN-window.cpp"
  c++ -std=c++11 "${RUNNER_FLAGS[@]}" -DARCH_MAC -Wno-deprecated-declarations -I"$RACK_PREVIEW_DIR/include" \
  -I"$RACK_PREVIEW_DIR/dep/include" -I"$REPO_DIR/src" \
  "$PREVIEW_SRC" "$PREVIEW_BIN-window.cpp" "$REPO_DIR/plugin.dylib" \
  -L"$RACK_PREVIEW_DIR" -lRack -framework OpenGL -framework CoreFoundation \
  -Wl,-rpath,"$REPO_DIR" -Wl,-rpath,"$RACK_PREVIEW_DIR" \
  -o "$PREVIEW_BIN"
  printf '%s\n' "$RACK_PREVIEW_DIR" > "$RACK_STAMP"
else
  echo "Using cached $RUNNER."
fi
RACK_PREVIEW_RENDERER="$RENDERER" DYLD_LIBRARY_PATH="$RACK_PREVIEW_DIR:$REPO_DIR${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}" \
  "$PREVIEW_BIN" "$REPO_DIR" "$RACK_PREVIEW_DIR" "$OUTPUT_DIR" "$SCALE" "$PREVIEW_MODE" "$MODULE"
