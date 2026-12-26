#pragma once
#include "Beekapoo/panel/BeekapooLooks.hpp"
namespace beekapoo {
inline NVGcolor faceRGB(int hex) {
  return nvgRGB((hex >> 16) & 255, (hex >> 8) & 255, hex & 255);
}
inline bool darkFace(NVGcolor c) {
  return .2126f * c.r + .7152f * c.g + .0722f * c.b < .53f;
}
// Local coordinates are centered on the spindle in a 24 x 24 viewport.
struct ControlArt {
  NVGcontext* v;
  int size;
  static constexpr int ink = 0x181819, paper = 0xf6f5ee;
  void fill(int c) {
    nvgFillColor(v, faceRGB(c));
    nvgFill(v);
  }
  void disk(float r, int c, float y = 0) {
    nvgBeginPath(v);
    nvgCircle(v, 0, y, r);
    fill(c);
  }
  void box(float w, float h, float y, float r, int c) {
    nvgBeginPath(v);
    nvgRoundedRect(v, -w / 2, y - h / 2, w, h, r);
    fill(c);
  }
  void line(float a, float b, float w, int c) {
    nvgBeginPath(v);
    nvgMoveTo(v, 0, a);
    nvgLineTo(v, 0, b);
    nvgStrokeWidth(v, w);
    nvgStrokeColor(v, faceRGB(c));
    nvgStroke(v);
  }
  void rim(float r, float w, int c) {
    nvgBeginPath(v);
    nvgCircle(v, 0, 0, r);
    nvgStrokeWidth(v, w);
    nvgStrokeColor(v, faceRGB(c));
    nvgStroke(v);
  }
  void bevel(float r, int light, int dark) {
    nvgBeginPath(v);
    nvgCircle(v, 0, 0, r);
    nvgFillPaint(v, nvgLinearGradient(v, -r * .35f, -r, r * .35f, r,
                                      faceRGB(light), faceRGB(dark)));
    nvgFill(v);
  }
  void flutes(int count, float r, float depth, int c) {
    nvgBeginPath(v);
    for (int i = 0; i < count * 8; i++) {
      float a = i * 2 * M_PI / (count * 8),
            d = r -
                depth * (1 + std::cos(count * a)) * (i % 16 < 8 ? .6f : .36f);
      if (i)
        nvgLineTo(v, d * std::sin(a), -d * std::cos(a));
      else
        nvgMoveTo(v, 0, -d);
    }
    nvgClosePath(v);
    fill(c);
  }
  // Motifs are shared by the two controls in each set. Keep the spindle
  // and pointer on axis even when the grip is asymmetric.
  void pin(float y, float r, int c) {
    disk(r, c, y);
    disk(r * .48f, c == ink ? paper : ink, y);
  }
  void vents(float y, int c) {
    nvgSave(v);
    nvgTranslate(v, 0, y);
    for (int i = -1; i <= 1; i++) {
      nvgSave(v);
      nvgTranslate(v, i * 2.3f, 0);
      nvgRotate(v, .4f);
      box(1.1f, i == 0 ? 3.6f : 2.4f, 0, .5f, c);
      nvgRestore(v);
    }
    nvgRestore(v);
  }
  void orbit(float angle, float r, int c) {
    nvgBeginPath(v);
    nvgArc(v, 0, 0, r, -M_PI / 2 - 2.6f, angle - M_PI / 2, NVG_CW);
    nvgStrokeWidth(v, size == 4 ? 1.25f : 1);
    nvgStrokeColor(v, faceRGB(c));
    nvgStroke(v);
    nvgSave(v);
    nvgRotate(v, angle);
    disk(size == 1 ? 2.9f : size == 2 ? 2.4f : 1.95f, c, -r);
    nvgRestore(v);
  }
  void wing(float scale) {
    nvgSave(v);
    nvgScale(v, scale, scale);
    nvgBeginPath(v);
    nvgMoveTo(v, -4, -10);
    nvgLineTo(v, 3, -10.6f);
    nvgLineTo(v, 3.8f, -4);
    nvgLineTo(v, 6, 6);
    nvgLineTo(v, 4, 9);
    nvgLineTo(v, -5, 8);
    nvgLineTo(v, -3, 1);
    nvgClosePath(v);
    fill(ink);
    box(2.4f, 7, -5.5f, .4f, paper);
    if (size > 1) box(6, 1, 6, .3f, 0x929292);
    disk(4.9f, ink);
    if (size >= 3) rim(3.8f, .6f, 0x969696);
    disk(size == 4 ? 2.6f : 1.8f, paper);
    if (size >= 2) {
      nvgRotate(v, .65f);
      line(-1.5f, 1.5f, .85f, ink);
    }
    nvgRestore(v);
  }
  void key(FaceKind kind, bool on, bool dark) {
    float y = on ? 1 : -1;
    switch (kind) {
      case Ebony: {
        // Vertical lever in a recessed slot.
        box(12, 22, 0, 5, ink);
        box(10, 20, 0, 4, 0x777777);
        box(8, 18, 0, 3, ink);
        if (size >= 3) {
          box(2, 12, 0, 1, 0x595959);
          if (size == 4) box(1, 12, 0, 0, 0xaaaaaa);
        }
        nvgTranslate(v, 0, -5 * y);
        disk(4, ink);
        bevel(3.6f, paper, 0x969696);
        if (size > 1) pin(-.4f, 2.5f, paper);
        break;
      }
      case Ivory:
        // A two-position piano rocker.
        box(16, 22, 0, 2, ink);
        box(13, 19, y, 1, 0x777571);
        box(13, 16, 2 * y, 1, paper);
        if (size >= 3)
          for (int i = 0; i < size; i++)
            box(9, .48f, y * (8 - i * 1.5f), 0, 0xb8b7b1);
        nvgSave(v);
        nvgTranslate(v, 0, 2 * y - 3);
        flutes(size + 4, 3.7f, .85f, ink);
        disk(1.3f, paper);
        nvgRestore(v);
        box(8, 1.3f, -8 * y, .3f, on ? paper : ink);
        break;
      case Metal:
        disk(11, ink);
        bevel(10, paper, 0x656565);
        disk(8, ink);
        if (size > 1) rim(8.9f, .45f, paper);
        bevel(on ? 6.4f : 7.4f, on ? 0x777777 : 0xffffff,
              on ? 0x252525 : 0x969696);
        if (size >= 3) rim(5, .45f, 0x888888);
        if (size == 4) rim(4, .3f, paper);
        if (size == 1)
          disk(2, on ? paper : ink);
        else
          vents(0, on ? paper : ink);
        break;
      case Needle:
        // Sliding grip with a striped thumb rest.
        box(14, 22, 0, 1, ink);
        box(10, 19, 0, .4f, 0x575757);
        box(4, 17, 0, 1, ink);
        box(18, 10, -5 * y, 4, ink);
        box(16, 7, -5 * y - .6f, 3, paper);
        for (int i = 1; i <= size; i++)
          box(6, .8f, -5 * y - 3 + 5.f * i / (size + 1), 0, ink);
        nvgTranslate(v, 5, -5 * y - .6f);
        disk(1.45f, ink);
        break;
      case Dot:
        disk(10.7f, ink);
        disk(9.4f, on ? ink : paper);
        orbit(on ? 2.24f : -2.24f, 5.8f, on ? paper : ink);
        if (size >= 3) rim(2.8f, .6f, on ? paper : ink);
        break;
      case Skirt:
        box(20, 18, 0, 2, ink);
        box(18, 16, 0, 1, 0x676767);
        box(16, 14, 0, 1, ink);
        box(14, on ? 10 : 12, on ? 1 : -1, .8f, on ? paper : 0x424242);
        nvgSave(v);
        nvgTranslate(v, 0, on ? 1 : -2);
        for (int i = -2; i <= 2; i++) {
          nvgSave(v);
          nvgTranslate(v, i * 2, 0);
          line(-2, i == 0 ? 3 : 1, .95f, on ? ink : paper);
          nvgRestore(v);
        }
        nvgRestore(v);
        if (size >= 3) box(10, .5f, 5, 0, 0x999999);
        if (size == 4) box(10, .5f, 4, 0, 0x999999);
        break;
      case Wing:
        // Short pivoting lever with a pair of end stops.
        disk(6.3f, dark ? 0x999999 : 0x666666);
        for (int side : {-1, 1}) {
          nvgSave(v);
          nvgRotate(v, side * .85f);
          line(-11, -8, 1.65f, dark ? 0xbbbbbb : ink);
          nvgRestore(v);
        }
        nvgRotate(v, y * .85f);
        wing(.82f);
        break;
      default:
        break;
    }
  }
  void dial(FaceKind kind, float angle, bool dark, int finish) {
    const bool light = finish == AutoFinish ? dark : finish == LightFinish;
    const int body = light ? paper : ink, marker = light ? ink : paper;
    // Keep the marker legible as the diameter shrinks.
    const float stroke = 2.45f - .35f * size;
    const float radius = 10.8f;
    const float inset = stroke * .6f;
    // Auto-sized controls use the medium artwork. Pairings vary by theme.
    const bool medium = size == 2;
    const bool compact = size <= 2;
    // Keep reflected light and cast shadows stationary as the pointer turns.
    switch (kind) {
      case Ebony:
        disk(radius, body);
        nvgBeginPath(v);
        nvgMoveTo(v, -9, 1);
        nvgBezierTo(v, -9, -6, -3, -10, 3, -8.7f);
        nvgBezierTo(v, -3, -8, -7, -5, -9, 1);
        fill(light ? 0xb6b6b6 : 0x606060);
        break;
      case Ivory:
        disk(radius, ink, .85f);
        disk(radius - inset, light ? 0xa7a7a7 : 0x717171, .85f);
        disk(radius, ink, -.55f);
        disk(radius - inset, light ? paper : 0x393939, -.55f);
        break;
      case Metal:
        disk(radius, body);
        bevel(radius - inset, light ? 0xfafafa : 0x676767,
              light ? 0x959595 : 0x171717);
        nvgBeginPath(v);
        nvgCircle(v, 0, 0, radius - inset);
        nvgFillPaint(
            v, nvgLinearGradient(v, -4, -2, 0, 0, nvgRGBA(255, 255, 255, 0),
                                 nvgRGBA(255, 255, 255, light ? 80 : 40)));
        nvgFill(v);
        break;
      case Needle:
        nvgBeginPath(v);
        nvgCircle(v, .55f, 1, radius);
        fill(0x161616);
        disk(radius, light ? (compact ? 0xbfbfbf : 0xdadada)
                           : (compact ? 0x343434 : 0x454545));
        break;
      default:
        break;
    }
    nvgRotate(v, angle);
    switch (kind) {
      case Ebony:
        if (compact)
          disk(medium ? 2.1f : 2.45f, marker, -6.8f);
        else
          line(-radius, -size, stroke, marker);
        break;
      case Ivory:
        if (compact)
          box(4.1f, 6.8f, -7.25f, .65f, marker);
        else
          line(-radius, 0, stroke, marker);
        break;
      case Metal:
        if (size == 3 || medium) {
          line(-8.5f, 0, stroke, marker);
          disk(1.9f, marker);
        } else
          line(-8.5f, 2 - size, stroke, marker);
        break;
      case Needle:
        nvgBeginPath(v);
        nvgMoveTo(v, 0, -10);
        nvgLineTo(v, stroke, 1 - size);
        nvgLineTo(v, -stroke, 1 - size);
        nvgClosePath(v);
        fill(marker);
        break;
      case Dot:
        disk(radius, body);
        disk(3.f - .4f * size, marker, -5.4f - .5f * size);
        break;
      case Skirt:
        disk(radius, body);
        if (compact) {
          line(-10, 0, stroke, marker);
          disk(5 + .45f * size, marker);
        } else {
          line(-10, 0, stroke, marker);
          nvgRotate(v, -angle);
          bevel(5 + .45f * size, light ? 0x797979 : 0xc9c9c9,
                light ? 0x262626 : 0x636363);
        }
        break;
      case Wing:
        disk(radius, body);
        // Fan the tail out from behind the marker, fading into the cap.
        nvgBeginPath(v);
        nvgMoveTo(v, 0, -6);
        nvgLineTo(v, 6.4f, 8.5f);
        nvgLineTo(v, -6.4f, 8.5f);
        nvgClosePath(v);
        nvgFillPaint(
            v, nvgLinearGradient(
                   v, 0, -5, 0, 8.5f,
                   nvgTransRGBA(faceRGB(light ? 0x636363 : 0xa4a4a4), 215),
                   nvgTransRGBA(faceRGB(light ? 0x636363 : 0xa4a4a4), 0)));
        nvgFill(v);
        if (compact)
          disk(2.25f, marker, -6);
        else
          box(5.2f, 8.6f, -4.2f, 2.4f, marker);
        break;
      default:
        break;
    }
    // Keep the outline inside the face so it never covers scale marks.
    if (light != dark) {
      float w = .38f * stroke + .14f;
      rim(radius - w * .5f, w, dark ? 0x929292 : 0x555555);
    }
  }
};
inline void paintControlFace(NVGcontext* vg, FaceKind kind, float angle,
                             int size, bool dark, bool button = false,
                             bool on = false, int finish = AutoFinish) {
  nvgSave(vg);
  nvgTranslate(vg, 12, 12);
  nvgLineCap(vg, NVG_BUTT);
  ControlArt art{vg, size ? size : 2};
  if (button)
    art.key(kind, on, dark);
  else
    art.dial(kind, angle, dark, finish);
  nvgRestore(vg);
}
}  // namespace beekapoo
