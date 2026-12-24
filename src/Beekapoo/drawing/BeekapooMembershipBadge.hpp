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
  // A skewed keycap with a dark right wall and a hand-cut sign.
  nvgTranslate(vg, center.x, center.y);
  nvgScale(vg, radius, radius);
  nvgRotate(vg, remove ? .09f : -.08f);
  auto ink = nvgRGB(15, 17, 16);
  auto polygon = [&](std::initializer_list<rack::math::Vec> points,
                     NVGcolor fill, float stroke) {
    nvgBeginPath(vg);
    auto first = points.begin();
    nvgMoveTo(vg, first->x, first->y);
    for (auto it = first + 1; it != points.end(); ++it)
      nvgLineTo(vg, it->x, it->y);
    nvgClosePath(vg);
    nvgFillColor(vg, fill);
    nvgFill(vg);
    if (stroke > 0) {
      nvgStrokeColor(vg, ink);
      nvgStrokeWidth(vg, stroke);
      nvgStroke(vg);
    }
  };
  polygon(
      {{-.99f, .77f}, {.78f, -.97f}, {1.04f, -.72f}, {1, .99f}, {-.77f, 1.04f}},
      remove ? nvgRGB(151, 55, 36) : nvgRGB(0, 104, 89), .14f);
  polygon({{-1, -.89f}, {.78f, -.97f}, {.82f, .73f}, {-.99f, .77f}},
          remove ? nvgRGB(255, 123, 83) : nvgRGB(0, 212, 173), .14f);
  polygon({{-.74f, -.26f}, {.56f, -.32f}, {.55f, .11f}, {-.69f, .07f}}, ink, 0);
  if (!remove)
    polygon({{-.29f, -.74f}, {.07f, -.71f}, {.13f, .54f}, {-.3f, .49f}}, ink,
            0);
  nvgRestore(vg);
}
}  // namespace drawing
}  // namespace beekapoo
