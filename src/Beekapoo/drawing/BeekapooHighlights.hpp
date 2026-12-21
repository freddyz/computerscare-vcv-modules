#pragma once
#include <rack.hpp>

namespace beekapoo {
namespace drawing {
inline void drawLogoHover(NVGcontext* vg, rack::math::Rect area, bool dark) {
  nvgSave(vg);
  nvgTranslate(vg, area.pos.x, area.pos.y);
  float w = area.size.x, h = area.size.y;
  nvgBeginPath(vg);
  nvgMoveTo(vg, -1, h * .06f);
  nvgLineTo(vg, w * .97f, -1);
  nvgLineTo(vg, w + 1, h * .94f);
  nvgLineTo(vg, 0, h + 1);
  nvgClosePath(vg);
  nvgFillColor(vg, dark ? nvgRGBA(235, 235, 235, 44) : nvgRGBA(25, 25, 25, 34));
  nvgFill(vg);
  nvgStrokeColor(vg,
                 dark ? nvgRGBA(220, 220, 220, 180) : nvgRGBA(45, 45, 45, 160));
  nvgStrokeWidth(vg, 1.1f);
  nvgStroke(vg);
  nvgRestore(vg);
}
inline void drawReturnHighlight(NVGcontext* vg, rack::math::Vec size,
                                float remaining, NVGcolor color) {
  float fade = remaining / .8f;
  fade = fade * fade * (3 - 2 * fade);
  nvgSave(vg);
  nvgBeginPath(vg);
  nvgMoveTo(vg, 2, 3);
  nvgLineTo(vg, size.x - 2, 1);
  nvgLineTo(vg, size.x - 1, size.y - 3);
  nvgLineTo(vg, 3, size.y - 1);
  nvgClosePath(vg);
  nvgFillColor(vg, nvgTransRGBAf(color, .55f * fade));
  nvgFill(vg);
  nvgStrokeColor(vg, nvgTransRGBAf(color, .95f * fade));
  nvgStrokeWidth(vg, 2);
  nvgStroke(vg);
  nvgRestore(vg);
}
}  // namespace drawing
}  // namespace beekapoo
