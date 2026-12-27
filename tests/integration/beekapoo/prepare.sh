# Fundamental and our plugin both use the install name plugin.dylib. Give
# the isolated test copy a unique identity; never modify the installed one.
FUNDAMENTAL_SOURCE="$RACK_PREVIEW_DIR/plugins/Fundamental/plugin.dylib"
FUNDAMENTAL_COPY="$BUILD_DIR/fundamental-preview.dylib"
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
    PREVIEW_COPY="$BUILD_DIR/$PREVIEW_PLUGIN-stress.dylib"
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
  AUDIBLE_COPY="$BUILD_DIR/audible-preview.dylib"
  if [[ ! -f "$AUDIBLE_COPY" || "$AUDIBLE_SOURCE" -nt "$AUDIBLE_COPY" ]]; then
    cp "$AUDIBLE_SOURCE" "$AUDIBLE_COPY"
    install_name_tool -id audible-preview.dylib "$AUDIBLE_COPY"
  fi
fi
if [[ -n "${BEEKAPOO_COPY_MAPPINGS:-}" && -n "${BEEKAPOO_MINDMELD_DIR:-}" ]]; then
  copy="$BUILD_DIR/mindmeld-preview.dylib"
  cp "$BEEKAPOO_MINDMELD_DIR/plugin.dylib" "$copy"
  install_name_tool -id mm.dylib "$copy"
  codesign --force --sign - "$copy"
fi
