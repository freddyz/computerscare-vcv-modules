#!/usr/bin/env bash
set -euo pipefail
REPO_DIR=$(cd "$(dirname "$0")/.." && pwd)
SOURCE_DIR="$REPO_DIR/tests/integration"
BUILD_DIR="$REPO_DIR/build/integration"
MODULE=""
RENDERER=glfw
USAGE="scripts/test-rack.sh beekapoo|blunch|formulas|father-and-son|laundry-soup|ohpeas|vatch-persions|phlooper|voly-pector|shortcuts|jacks|watcher|window-reopen"
source "$REPO_DIR/scripts/rack/options.sh"
case "$MODULE" in
  beekapoo) source "$SOURCE_DIR/beekapoo/prepare.sh" ;;
  window-reopen) RENDERER=glfw; RUNNER=window-reopen ;;
  blunch|formulas|father-and-son|laundry-soup|ohpeas|vatch-persions|phlooper|voly-pector|shortcuts|jacks|watcher) ;;
  *) echo "$USAGE" >&2; exit 2 ;;
esac
source "$REPO_DIR/scripts/rack/run.sh"
