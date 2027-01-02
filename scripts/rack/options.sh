RACK_PREVIEW_DIR=${RACK_SOURCE_DIR:-${RACK_DIR:-${VCV_ROOT:-$HOME/dev/vcv}/Rack}}
# The build environment often points RACK_DIR at the SDK, which lacks assets.
if [[ ! -d "$RACK_PREVIEW_DIR/res" && -d "$(dirname "$RACK_PREVIEW_DIR")/Rack/res" ]]; then
  RACK_PREVIEW_DIR="$(dirname "$RACK_PREVIEW_DIR")/Rack"
fi
OUTPUT_DIR=""
SCALE=2
BUILD_PLUGIN=1
PREVIEW_MODE=scenarios
RUNNER=runner
while (($#)); do
  case "$1" in
    --output) OUTPUT_DIR=$2; shift 2 ;;
    --scale) SCALE=$2; shift 2 ;;
    --renderer) RENDERER=$2; shift 2 ;;
    --rack) export PREVIEW_RACK_BACKGROUND=1; shift ;;
    --browser) PREVIEW_MODE=browser; shift ;;
    --controls) PREVIEW_MODE=controls; shift ;;
    --no-build) BUILD_PLUGIN=0; shift ;;
    -h|--help)
      echo "Usage: $USAGE [--output DIR] [--scale 2] [--no-build] [--renderer cgl|glfw]"
      exit 0 ;;
    -*) echo "Unknown option: $1" >&2; exit 2 ;;
    *) MODULE=$1; shift ;;
  esac
done
case "$RENDERER" in
  cgl|glfw) ;;
  *) echo "Unknown renderer: $RENDERER (expected cgl or glfw)" >&2; exit 2 ;;
esac
if [[ ! -f "$RACK_PREVIEW_DIR/libRack.dylib" ]]; then
  echo "A built macOS Rack source tree is required. Set RACK_DIR (missing $RACK_PREVIEW_DIR/libRack.dylib)." >&2
  exit 1
fi
mkdir -p "$BUILD_DIR"
