#!/usr/bin/env bash
set -euo pipefail
REPO_DIR=$(cd "$(dirname "$0")/.." && pwd)
SOURCE_DIR="$REPO_DIR/scripts/preview"
BUILD_DIR="$REPO_DIR/build/previews"
MODULE=phlooper
RENDERER=cgl
USAGE="scripts/preview-module.sh [groups|debug-modes|debug-volts|goly-sigmoid|MODULE-SLUG] [--browser] [--rack]"
# Keep old test invocations working without loading their fixtures for screenshots.
args=("$@")
source "$REPO_DIR/scripts/rack/options.sh"
suite=""
case "$MODULE" in
  vatch-persions) if [[ "$PREVIEW_MODE" == controls ]]; then suite=vatch-persions; fi ;;
  window-reopen) suite=window-reopen ;;
  blunch) if [[ "$PREVIEW_MODE" == controls || -n "${!BLUNCH_@}" ]]; then suite=blunch; fi ;;
  beekapoo) if [[ -n "${!BEEKAPOO_@}" ]]; then suite=beekapoo; fi ;;
  phlooper) if [[ -n "${!PHLOOPER_@}" ]]; then suite=phlooper; fi ;;
  voly-pector) if [[ -n "${VOLY_PREVIEW_CHECKS:-}" ]]; then suite=voly-pector; fi ;;
esac
if [[ -n "${JACK_PREVIEW_CHECKS:-}" ]]; then suite=jacks; fi
if [[ -n "${SHORTCUT_PREVIEWS:-}" ]]; then suite=shortcuts; fi
if [[ -n "${VCVMON_PREVIEW_CHECKS:-}" ]]; then suite=watcher; fi
if [[ -n "$suite" ]]; then
  exec "$REPO_DIR/scripts/test-rack.sh" "${args[@]}" "$suite"
fi
case "$MODULE" in
  groups) RENDERER=glfw ;; # Portaloof needs the native window dimensions.
  ohpeas-mix|debug-modes|debug-volts|goly-sigmoid|vatch-persions|phlooper|blunch|beekapoo|mely-porge|voly-pector|laundry-soup|computerscare-*) ;;
  *) echo "$USAGE" >&2; exit 2 ;;
esac
source "$REPO_DIR/scripts/rack/run.sh"
