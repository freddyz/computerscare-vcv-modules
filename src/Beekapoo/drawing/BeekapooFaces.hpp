#pragma once
#include "Beekapoo/panel/BeekapooLooks.hpp"
namespace beekapoo {
inline NVGcolor faceRGB(int hex) {
  return nvgRGB((hex >> 16) & 255, (hex >> 8) & 255, hex & 255);
}
inline bool darkFace(NVGcolor c) {
  return .2126f * c.r + .7152f * c.g + .0722f * c.b < .53f;
}
// All symbols share a 24-unit viewport. Style renderers own no GL handles.
inline void paintControlFace(NVGcontext* vg, FaceKind kind, float angle,
                             bool on = false) {
  nvgSave(vg);
  nvgTranslate(vg, 12, 12);
  auto disk = [&](float x, float y, float r, int col) {
    nvgBeginPath(vg);
    nvgCircle(vg, x, y, r);
    nvgFillColor(vg, faceRGB(col));
    nvgFill(vg);
  };
  auto rect = [&](float x, float y, float w, float h, float r, int col) {
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, r);
    nvgFillColor(vg, faceRGB(col));
    nvgFill(vg);
  };
  if (kind == Toggle) {
    rect(-6, -11, 12, 22, 5, 0x19191a);
    rect(-5, -10, 10, 20, 4, 0x686868);
    rect(-4, -9, 8, 18, 3, 0x232323);
    float y = on ? -5 : 5;
    disk(0, y, 4, 0x101010);
    disk(0, y - .4f, 3.5f, 0xaaa9a4);
    disk(-.5f, y - 1, 2.6f, 0xeeeae3);
  } else if (kind == Lamp) {
    disk(0, .5f, 11, 0x151515);
    disk(0, 0, 9.5f, 0x737371);
    disk(0, 0, 8.4f, 0x111212);
    disk(0, 0, 7, on ? 0x14ecb6 : 0x15554a);
    disk(-1, -2, 4.5f, on ? 0x77ffce : 0x1c6d5e);
  } else if (kind == Square) {
    rect(-11, -11, 22, 22, 2, 0x141414);
    rect(-10, on ? -9 : -10, 20, 19, 1, on ? 0x18bc99 : 0xe2e1dc);
    rect(-6, -1, 12, 2, 1, 0x232323);
  } else {
    bool white = kind == Ivory || kind == Metal || kind == Dot;
    int ink = white ? 0x141515 : 0xfffbed;
    float r = kind == Skirt ? 7.4f : 9.5f;
    disk(0, .6f, 10.9f, 0x151515);
    if (kind == Skirt) {
      disk(0, 0, 10.3f, 0x383632);
      for (int i = 0; i < 30; i++) {
        float a = i * 2 * M_PI / 30;
        disk(9.5f * std::sin(a), 9.5f * std::cos(a), .38f, 0xb9ad91);
      }
    }
    if (kind == Odd) {
      nvgBeginPath(vg);
      nvgMoveTo(vg, -10, -7);
      nvgLineTo(vg, 7, -10);
      nvgLineTo(vg, 11, 4);
      nvgLineTo(vg, 0, 11);
      nvgLineTo(vg, -9, 6);
      nvgClosePath(vg);
    } else {
      nvgBeginPath(vg);
      nvgCircle(vg, 0, 0, r);
    }
    auto paint = nvgLinearGradient(vg, -4, -9, 5, 10,
                                   faceRGB(kind == Metal    ? 0xfafafa
                                           : white          ? 0xfffcf0
                                           : kind == Needle ? 0x49777a
                                                            : 0x535354),
                                   faceRGB(kind == Metal ? 0x898d90
                                           : white       ? 0xc6c3bb
                                                         : 0x19191a));
    nvgFillPaint(vg, paint);
    nvgFill(vg);
    if (kind == Metal)
      for (int i = 1; i < 9; ++i) {
        nvgBeginPath(vg);
        nvgCircle(vg, 0, 0, i);
        nvgStrokeWidth(vg, .18f);
        nvgStrokeColor(vg, nvgRGBA(55, 55, 55, 100));
        nvgStroke(vg);
      }
    nvgRotate(vg, angle);
    if (kind == Dot)
      disk(0, -6.5f, 1.7f, ink);
    else if (kind == Skirt) {
      rect(-1, -10, 2, 10, .4f, ink);
      disk(0, 0, 4.6f, 0xbfa97b);
    } else
      rect(-.9f, -9, 1.8f, kind == Needle ? 11 : 6.5f, .6f, ink);
  }
  nvgRestore(vg);
}
}  // namespace beekapoo
