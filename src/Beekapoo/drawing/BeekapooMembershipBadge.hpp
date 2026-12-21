#pragma once
#include <rack.hpp>

namespace beekapoo {
namespace drawing {
// Shared add/remove overlay for module-set cards and exposed controls.
inline void drawMembershipBadge(NVGcontext* vg, rack::math::Vec center,
                                float radius, bool remove,
                                bool enabled = true) {
  nvgSave(vg);
  if (!enabled) nvgGlobalAlpha(vg, .4f);
  nvgBeginPath(vg);
  nvgCircle(vg, center.x, center.y, radius);
  nvgFillColor(vg, remove ? nvgRGB(117, 48, 51) : nvgRGB(32, 91, 68));
  nvgFill(vg);
  nvgStrokeColor(vg, nvgRGB(236, 241, 238));
  nvgStrokeWidth(vg, radius * .16f);
  nvgStroke(vg);
  nvgBeginPath(vg);
  nvgMoveTo(vg, center.x - radius * .48f, center.y);
  nvgLineTo(vg, center.x + radius * .48f, center.y);
  if (!remove) {
    nvgMoveTo(vg, center.x, center.y - radius * .48f);
    nvgLineTo(vg, center.x, center.y + radius * .48f);
  }
  nvgStrokeWidth(vg, radius * .23f);
  nvgStroke(vg);
  nvgRestore(vg);
}
}  // namespace drawing
}  // namespace beekapoo
