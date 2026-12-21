#pragma once
#include <algorithm>
#include <rack.hpp>

namespace beekapoo {
namespace drawing {
// Stateless icon artwork. Button interaction, captions and tooltips stay in
// ActionButton; this renderer receives only appearance and display state.
inline void drawActionIcon(NVGcontext* vg, int icon, rack::math::Vec size,
                           bool pressed, bool iconAndText, unsigned shapeSeed,
                           NVGcolor color, bool modified, float magnification) {
  using rack::math::Vec;
  Vec c = size * .5f + (pressed ? Vec(2, 1) : Vec(-1, -1));
  if (iconAndText) c.x = 8 + (pressed ? 2 : -1);
  nvgSave(vg);
  nvgTranslate(vg, c.x, c.y);
  float iconScale =
      (icon == 6 || icon == 10)
          ? .75f * std::min({1.f, (size.x - 4) / 12.f, (size.y - 4) / 12.f})
          : std::min(1.f, std::max(.4f, (size.x - 6) / 16.f));
  if (iconAndText) iconScale = .7f * std::min(1.f, (size.y - 4) / 16.f);
  nvgScale(vg, iconScale * magnification, iconScale * magnification);
  nvgStrokeColor(vg, color);
  nvgFillColor(vg, color);
  nvgStrokeWidth(vg, 1.3f);
  if (icon == 1) {
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, -6);
    nvgLineTo(vg, 6, -5);
    nvgLineTo(vg, 5, 6);
    nvgLineTo(vg, -5, 5);
    nvgClosePath(vg);
    nvgStroke(vg);
    for (Vec p : {Vec(-3, -3), Vec(3, -2), Vec(0, 0), Vec(-2, 3), Vec(3, 3)}) {
      nvgBeginPath(vg);
      nvgCircle(vg, p.x, p.y, .8f);
      nvgFill(vg);
    }
  } else if (icon == 0) {
    for (int j = 0; j < 2; ++j) {
      nvgBeginPath(vg);
      nvgMoveTo(vg, -7, -2 + j * 4);
      nvgBezierTo(vg, -2, -9 + j * 4, 2, 5 + j * 4, 7, -2 + j * 4);
      nvgStroke(vg);
    }
  } else if (icon == 3) {
    float skew = (int(shapeSeed % 101) - 50) * .012f;
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, .6f + skew);
    nvgBezierTo(vg, -3.8f, -6.5f, 2.3f, -5.3f + skew, 7, -.6f);
    nvgBezierTo(vg, 3.8f, 6.3f, -2.4f, 5.1f, -7, .6f + skew);
    nvgClosePath(vg);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -1.7f + skew, -1.8f);
    nvgLineTo(vg, 1.4f + skew, -2.2f);
    nvgLineTo(vg, 2.1f + skew, .8f);
    nvgLineTo(vg, -.2f + skew, 2.2f);
    nvgLineTo(vg, -2 + skew, 1.2f);
    nvgClosePath(vg);
    nvgFill(vg);
  } else if (icon == 4) {
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, -2);
    nvgLineTo(vg, 0, -6);
    nvgLineTo(vg, 7, -2);
    nvgLineTo(vg, 0, 2);
    nvgClosePath(vg);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, 2);
    nvgLineTo(vg, 0, 6);
    nvgLineTo(vg, 7, 2);
    nvgStroke(vg);
  } else if (icon == 7) {
    // An uneven eject triangle above a separate tray.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, 1);
    nvgLineTo(vg, .5f, -6);
    nvgLineTo(vg, 6, 1.5f);
    nvgClosePath(vg);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, 4);
    nvgLineTo(vg, 6, 4.5f);
    nvgLineTo(vg, 5.5f, 7);
    nvgLineTo(vg, -5.5f, 6.5f);
    nvgClosePath(vg);
    nvgFill(vg);
  } else if (icon == 13) {
    // Clock: an uneven dial and two deliberately off-axis hands.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -5, -5);
    nvgLineTo(vg, 2, -7);
    nvgLineTo(vg, 7, -1);
    nvgLineTo(vg, 5, 5);
    nvgLineTo(vg, -2, 7);
    nvgLineTo(vg, -7, 1);
    nvgClosePath(vg);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -1, -4);
    nvgLineTo(vg, 0, 1);
    nvgLineTo(vg, 4, 2);
    nvgStroke(vg);
  } else if (icon == 14) {
    // Reset: a skewed return-to-start marker.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, -6);
    nvgLineTo(vg, -7, 6);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 5, -6);
    nvgLineTo(vg, -3, 0);
    nvgLineTo(vg, 6, 5);
    nvgClosePath(vg);
    nvgFill(vg);
  } else if (icon == 15 || icon == 16) {
    // Store into a tray; Store New adds a small raised plus.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, 2);
    nvgLineTo(vg, -6, 7);
    nvgLineTo(vg, 6, 6);
    nvgLineTo(vg, 7, 1);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -1, -7);
    nvgLineTo(vg, 0, 3);
    nvgMoveTo(vg, -4, 0);
    nvgLineTo(vg, 0, 3);
    nvgLineTo(vg, 3, -1);
    nvgStroke(vg);
    if (modified) {
      nvgBeginPath(vg);
      nvgCircle(vg, -3.8f, 3.8f, 1.4f);
      nvgFill(vg);
    }
    if (icon == 16) {
      nvgBeginPath(vg);
      nvgMoveTo(vg, 3, -5);
      nvgLineTo(vg, 8, -6);
      nvgMoveTo(vg, 5, -8);
      nvgLineTo(vg, 6, -3);
      nvgStroke(vg);
    }
  } else if (icon == 17) {
    // Viewed-step chooser: a crooked stack with a selected row.
    for (int row = 0; row < 3; ++row) {
      float y = -5 + row * 5;
      nvgBeginPath(vg);
      nvgMoveTo(vg, -2, y);
      nvgLineTo(vg, 7, y + (row == 1 ? -.6f : .6f));
      nvgStroke(vg);
    }
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, -2);
    nvgLineTo(vg, -3, 0);
    nvgLineTo(vg, -6, 3);
    nvgClosePath(vg);
    nvgFill(vg);
  } else if (icon == 21) {
    // Recall: an uneven return arrow, separate from reset-to-first.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, -3);
    nvgBezierTo(vg, 4, -10, 10, 2, 3, 6);
    nvgLineTo(vg, -2, 5);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, -7);
    nvgLineTo(vg, -7, -2);
    nvgLineTo(vg, -2, -1);
    nvgStroke(vg);
  } else if (icon == 20) {
    nvgBeginPath(vg);
    nvgMoveTo(vg, -5, -6);
    nvgLineTo(vg, 3, 0);
    nvgLineTo(vg, -4, 6);
    nvgClosePath(vg);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 6, -6);
    nvgLineTo(vg, 5, 6);
    nvgStroke(vg);
  } else if (icon == 18) {
    // Delete one step: a tilted bin with an interrupted lid.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -5, -3);
    nvgLineTo(vg, -4, 7);
    nvgLineTo(vg, 5, 6);
    nvgLineTo(vg, 6, -3);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, -5);
    nvgLineTo(vg, 7, -4);
    nvgMoveTo(vg, -2, -5);
    nvgLineTo(vg, -1, -7);
    nvgLineTo(vg, 3, -7);
    nvgLineTo(vg, 4, -4);
    nvgMoveTo(vg, -1, -1);
    nvgLineTo(vg, 0, 4);
    nvgMoveTo(vg, 3, -1);
    nvgLineTo(vg, 2, 4);
    nvgStroke(vg);
  } else if (icon == 12) {
    // Small skewed disk, using the same line weight as the other actions.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, -6);
    nvgLineTo(vg, 4, -5.5f);
    nvgLineTo(vg, 6, -3);
    nvgLineTo(vg, 5.5f, 6);
    nvgLineTo(vg, -6, 5.5f);
    nvgClosePath(vg);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -3, -5.5f);
    nvgLineTo(vg, -3, -1);
    nvgLineTo(vg, 3, -.5f);
    nvgLineTo(vg, 3, -5.5f);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -3.5f, 5.5f);
    nvgLineTo(vg, -3, 2);
    nvgLineTo(vg, 3, 2.5f);
    nvgLineTo(vg, 3.5f, 6);
    nvgStroke(vg);
  } else if (icon == 11) {
    for (int i = 0; i < 3; ++i) {
      float x = (i - 1) * 5.f;
      float y = (int((shapeSeed >> (i * 5)) & 15) - 7) * .09f;
      nvgBeginPath(vg);
      nvgMoveTo(vg, x - 1.4f, y - .8f);
      nvgLineTo(vg, x + .7f, y - 1.5f);
      nvgLineTo(vg, x + 1.5f, y + .6f);
      nvgLineTo(vg, x - .2f, y + 1.4f);
      nvgLineTo(vg, x - 1.3f, y + .8f);
      nvgClosePath(vg);
      nvgFill(vg);
    }
  } else if (icon == 9) {
    // An angular branching plus, distinct from the section add buttons.
    nvgBeginPath(vg);
    nvgMoveTo(vg, -7, 1.5f);
    nvgLineTo(vg, 0, .5f);
    nvgLineTo(vg, 6, -1);
    nvgMoveTo(vg, -.5f, 7);
    nvgLineTo(vg, 0, .5f);
    nvgLineTo(vg, 1, -6);
    nvgMoveTo(vg, 0, .5f);
    nvgLineTo(vg, 5, 5);
    nvgStroke(vg);
    for (Vec p : {Vec(-7, 1.5f), Vec(6, -1), Vec(1, -6), Vec(5, 5)}) {
      nvgBeginPath(vg);
      nvgRect(vg, p.x - 1, p.y - 1, 2, 2);
      nvgFill(vg);
    }
  } else if (icon == 8) {
    for (Vec offset : {Vec(-2, -2), Vec(2, 2)}) {
      nvgBeginPath(vg);
      nvgMoveTo(vg, offset.x - 4, offset.y - 4);
      nvgLineTo(vg, offset.x + 4, offset.y - 3);
      nvgLineTo(vg, offset.x + 3, offset.y + 4);
      nvgLineTo(vg, offset.x - 4, offset.y + 3);
      nvgClosePath(vg);
      nvgStroke(vg);
      for (Vec dot : {Vec(-1.5f, -1.5f), Vec(1.5f, 1.5f)}) {
        nvgBeginPath(vg);
        nvgCircle(vg, offset.x + dot.x, offset.y + dot.y, .75f);
        nvgFill(vg);
      }
    }
  } else if (icon == 6 || icon == 10) {
    nvgStrokeWidth(vg, 1.8f);
    nvgBeginPath(vg);
    nvgMoveTo(vg, -6, .4f);
    nvgLineTo(vg, 6, -.3f);
    if (icon == 6) {
      nvgMoveTo(vg, .3f, -6);
      nvgLineTo(vg, -.2f, 6);
    }
    nvgStroke(vg);
  } else if (icon == 5) {
    nvgBeginPath(vg);
    nvgMoveTo(vg, -5, -5);
    nvgLineTo(vg, 5, 5);
    nvgMoveTo(vg, 5, -5);
    nvgLineTo(vg, -5, 5);
    nvgStroke(vg);
  } else {
    nvgBeginPath(vg);
    nvgMoveTo(vg, 5, -4);
    nvgBezierTo(vg, -5, -10, -10, 5, 0, 6);
    nvgLineTo(vg, 5, 5);
    nvgStroke(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 1, 2);
    nvgLineTo(vg, 6, 5);
    nvgLineTo(vg, 2, 8);
    nvgStroke(vg);
  }
  nvgRestore(vg);
}
}  // namespace drawing
}  // namespace beekapoo
