#pragma once
#include "../Computerscare.hpp"

namespace cssettings {
enum class ToolbarIcon {
  Empty,
  Pause,
  Resume,
  Version,
  Collapse,
  Expand,
  Rebuild,
  Branch,
  Browse,
  SaveCopy
};

// Draw around the origin in the caller's current stroke and fill colors.
inline void drawToolbarIcon(NVGcontext* vg, ToolbarIcon icon) {
  const bool patchAction =
      icon == ToolbarIcon::Version || icon == ToolbarIcon::Branch ||
      icon == ToolbarIcon::SaveCopy || icon == ToolbarIcon::Browse;
  nvgStrokeWidth(vg, patchAction ? .95f : 1.3f);
  if (patchAction) nvgLineJoin(vg, NVG_ROUND);
  nvgBeginPath(vg);
  if (icon == ToolbarIcon::Pause) {
    nvgRect(vg, -4, -5, 2.5f, 10);
    nvgRect(vg, 1.5f, -5, 2.5f, 10);
    nvgFill(vg);
  } else if (icon == ToolbarIcon::Resume) {
    nvgMoveTo(vg, -3, -5);
    nvgLineTo(vg, 5, 0);
    nvgLineTo(vg, -3, 5);
    nvgClosePath(vg);
    nvgFill(vg);
  } else if (icon == ToolbarIcon::Version) {
    nvgMoveTo(vg, -5.6f, -4.9f);
    nvgLineTo(vg, 2.6f, -5.6f);
    nvgLineTo(vg, 5.5f, -2.9f);
    nvgLineTo(vg, 5.1f, 5.5f);
    nvgLineTo(vg, -5.1f, 4.9f);
    nvgClosePath(vg);
    nvgMoveTo(vg, -2.8f, -5.1f);
    nvgLineTo(vg, -2.5f, -1.4f);
    nvgLineTo(vg, 1.7f, -1.7f);
    nvgLineTo(vg, 1.5f, -5.5f);
    nvgMoveTo(vg, -3, 5);
    nvgLineTo(vg, -3.2f, .9f);
    nvgLineTo(vg, 3.1f, .5f);
    nvgLineTo(vg, 2.8f, 5.3f);
    nvgStroke(vg);
  } else if (icon == ToolbarIcon::Collapse || icon == ToolbarIcon::Expand) {
    // The toolbar is anchored on the right, so it expands left.
    const float direction = icon == ToolbarIcon::Expand ? -1.f : 1.f;
    for (float x : {-2.5f, 2.5f}) {
      nvgMoveTo(vg, x - direction * 2.f, -4.5f);
      nvgLineTo(vg, x + direction * 2.f, 0);
      nvgLineTo(vg, x - direction * 2.f, 4.5f);
    }
    nvgStroke(vg);
  } else if (icon == ToolbarIcon::SaveCopy) {
    nvgMoveTo(vg, -1.7f, 3.4f);
    nvgLineTo(vg, -5.9f, 2.5f);
    nvgLineTo(vg, -4.7f, -6);
    nvgLineTo(vg, 2.4f, -5.1f);
    nvgLineTo(vg, 2, -3.1f);
    nvgMoveTo(vg, -2.7f, -2.1f);
    nvgLineTo(vg, 4.3f, -3.6f);
    nvgLineTo(vg, 5.7f, 5.4f);
    nvgLineTo(vg, -1.5f, 6);
    nvgClosePath(vg);
    nvgStroke(vg);
  } else if (icon == ToolbarIcon::Browse) {
    // Open folder with a raised tab and a forward-leaning flap.
    nvgMoveTo(vg, -5.8f, 4.9f);
    nvgLineTo(vg, -6.3f, -4.7f);
    nvgLineTo(vg, -2.1f, -5.3f);
    nvgLineTo(vg, -.4f, -3.5f);
    nvgLineTo(vg, 4.7f, -3.8f);
    nvgLineTo(vg, 4.5f, -1.3f);
    nvgMoveTo(vg, -5.8f, 4.9f);
    nvgLineTo(vg, -4.1f, -.5f);
    nvgLineTo(vg, 6.5f, -1.5f);
    nvgLineTo(vg, 4.4f, 4.2f);
    nvgClosePath(vg);
    nvgStroke(vg);
  } else if (icon == ToolbarIcon::Branch) {
    nvgMoveTo(vg, -2.4f, 5.5f);
    nvgLineTo(vg, -3.6f, -4.5f);
    nvgMoveTo(vg, -2.8f, 2);
    nvgBezierTo(vg, -2, -1.9f, 4.8f, 2.2f, 3.6f, -3.5f);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgCircle(vg, -3.6f, -4.5f, 1.55f);
    nvgCircle(vg, 3.6f, -3.5f, 1.4f);
    nvgFill(vg);
  } else if (icon == ToolbarIcon::Rebuild) {
    // Clockwise rebuild arrow.
    nvgArc(vg, 0, 0, 5, 0, 5.65f, NVG_CW);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 5, -6);
    nvgLineTo(vg, 5, -1);
    nvgLineTo(vg, 0, -2);
    nvgClosePath(vg);
    nvgFill(vg);
  }
}
}  // namespace cssettings
