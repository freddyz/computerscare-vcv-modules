#pragma once

#include <array>

#include "Beekapoo/panel/BeekapooIdentity.hpp"
#include "Computerscare.hpp"

namespace beekapoo {
enum class KnobMark {
  Original,
  EdgeBlob,
  TwinStroke,
  Ladder,
  Zigzag,
  Coil,
  RimPatch,
  Wedge,
  Fin,
  Tab,
  Blade,
  BrokenRing,
  Beads,
  BentArm,
  Hatched
};
struct KnobMarkStyle {
  KnobMark kind = KnobMark::Original;
  float width = .8f, length = .8f, spread = .18f, irregularity = .1f;
  int count = 4;
  int cap = NVG_ROUND;
  bool tipDot = true;
  bool hollow = false;
  bool projects() const {
    return kind == KnobMark::Fin || kind == KnobMark::Tab ||
           kind == KnobMark::Blade;
  }
};
inline KnobMarkStyle knobMarkStyle(uint64_t family, uint64_t source,
                                   const PatchIdentity& patch) {
  // A separate hash leaves the existing body, rim and marker choices intact.
  // Numbered controls in a family share the same new drawing vocabulary.
  uint64_t hash = mixIdentity(
      family ^ source, mixIdentity(patch.types, patch.manufacturerTypes));
  hash = mixIdentity(hash, patch.wiring ^ patch.modules);
  KnobMarkStyle mark;
  if (hash % 100 >= 30) return mark;
  mark.kind = KnobMark(1 + (hash >> 8) % 14);
  mark.width = .55f + float((hash >> 16) & 255) / 255.f * .75f;
  mark.length = .68f + float((hash >> 24) & 255) / 255.f * .24f;
  mark.spread = .12f + float((hash >> 32) & 255) / 255.f * .12f;
  mark.irregularity = .03f + float((hash >> 40) & 255) / 255.f * .09f;
  mark.count = 3 + (hash >> 48) % 4;
  mark.hollow = (hash >> 52) & 1;
  if (mark.kind != KnobMark::BrokenRing) {
    const int caps[] = {NVG_ROUND, NVG_BUTT, NVG_SQUARE};
    mark.cap = caps[(hash >> 54) % 3];
  }
  if (mark.kind == KnobMark::Zigzag || mark.kind == KnobMark::Coil) {
    unsigned weight = mixIdentity(hash, 0x7374726f6b65ull) % 100;
    mark.width = weight < 40   ? .55f
                 : weight < 70 ? .85f
                 : weight < 90 ? 1.2f
                 : weight < 97 ? 1.6f
                               : 2.f;
    mark.tipDot = (hash >> 61) & 1;
  }
  return mark;
}
// Map normalized face coordinates to the actual cached silhouette. This keeps
// marks inside polygons and lopsided bodies rather than assuming a circle.
inline Vec knobMarkPoint(const std::array<float, 64>& radii, Vec point) {
  float angle = std::atan2(point.x, -point.y);
  if (angle < 0) angle += 2.f * M_PI;
  float index = angle * radii.size() / (2.f * M_PI);
  size_t low = size_t(index) % radii.size();
  float radius = radii[low] + (radii[(low + 1) % radii.size()] - radii[low]) *
                                  (index - std::floor(index));
  return Vec(12, 11.5f) + point * radius;
}
inline void drawKnobMark(NVGcontext* vg, const KnobMarkStyle& mark,
                         const std::array<float, 64>& radii, NVGcolor ink,
                         NVGcolor face, float pixels) {
  auto point = [&](float x, float y) {
    return knobMarkPoint(radii, Vec(x, y));
  };
  auto move = [&](float x, float y) {
    auto p = point(x, y);
    nvgMoveTo(vg, p.x, p.y);
  };
  auto line = [&](float x, float y) {
    auto p = point(x, y);
    nvgLineTo(vg, p.x, p.y);
  };
  auto dot = [&](float x, float y, float radius) {
    auto p = point(x, y);
    nvgBeginPath(vg);
    nvgCircle(vg, p.x, p.y, radius);
    nvgFillColor(vg, ink);
    nvgFill(vg);
  };
  auto finish = [&](bool hollow) {
    nvgClosePath(vg);
    nvgFillColor(vg, hollow ? face : ink);
    nvgFill(vg);
    // The tab crosses onto the panel: a pale fill needs a dark edge even
    // when pale ink is the right choice against the knob itself.
    NVGcolor boundary = ink;
    if (mark.kind == KnobMark::Tab) {
      auto fill = hollow ? face : ink;
      float value = fill.r * .2126f + fill.g * .7152f + fill.b * .0722f;
      boundary = value > .45f ? nvgRGB(25, 25, 25) : nvgRGB(220, 220, 220);
    }
    nvgStrokeColor(vg, boundary);
    nvgStroke(vg);
  };
  auto arc = [&](float a, float b, float radius) {
    for (int i = 0; i <= 16; ++i) {
      float angle = a + (b - a) * i / 16;
      float x = std::sin(angle) * radius, y = -std::cos(angle) * radius;
      if (i)
        line(x, y);
      else
        move(x, y);
    }
  };
  float length = mark.length, spread = mark.spread;
  int count = pixels < 32 ? std::min(3, mark.count) : mark.count;
  nvgStrokeColor(vg, ink);
  nvgFillColor(vg, ink);
  nvgStrokeWidth(vg, mark.width);
  nvgLineCap(vg, mark.cap);
  nvgLineJoin(vg, NVG_ROUND);
  nvgBeginPath(vg);
  switch (mark.kind) {
    case KnobMark::EdgeBlob:
      for (int i = 0; i < 12; ++i) {
        float a = 2.f * M_PI * i / 12;
        float r = 1.f + mark.irregularity * std::sin(i * 2.3f);
        float x = spread * std::cos(a) * r, y = -.78f + .2f * std::sin(a) * r;
        if (i)
          line(x, y);
        else
          move(x, y);
      }
      finish(false);
      break;
    case KnobMark::TwinStroke:
      move(-spread * .5f, -.1f);
      line(-spread * .5f, -length);
      move(spread * .5f, -.1f);
      line(spread * .5f, -length * .95f);
      nvgStroke(vg);
      break;
    case KnobMark::Ladder:
      move(0, .08f);
      line(0, -.94f);
      for (int i = 0; i < count; ++i) {
        float t = float(i) / std::max(1, count - 1), y = -.12f - t * .65f;
        float w = spread * (1.5f - .7f * t);
        move(-w, y);
        line(w, y + mark.irregularity * (i % 2 ? 1 : -1));
      }
      nvgStroke(vg);
      break;
    case KnobMark::Zigzag:
    case KnobMark::Coil:
      // Thick strokes need fewer turns to remain a visible squiggle.
      count = std::min(
          count, std::max(2, int((point(0, -length) - point(0, -.06f)).norm() /
                                 (mark.width * 1.6f))));
      move(0, -.06f);
      if (mark.kind == KnobMark::Zigzag) {
        for (int i = 1; i < count * 2; ++i)
          line((i % 2 ? 1 : -1) * spread,
               -.06f - (length - .06f) * i / (count * 2));
        line(0, -length);
      } else {
        for (int i = 1; i <= count * 12; ++i) {
          float t = float(i) / (count * 12);
          line(std::sin(t * count * 2.f * M_PI) * spread,
               -.06f - (length - .06f) * t);
        }
      }
      nvgStroke(vg);
      if (mark.tipDot) dot(0, -length, mark.width * .65f);
      break;
    case KnobMark::RimPatch:
      arc(-spread * 1.6f, spread * 1.6f, .87f);
      nvgStrokeWidth(vg, mark.width * 2.3f);
      nvgStroke(vg);
      nvgBeginPath(vg);
      move(0, -.87f);
      line(0, -.32f);
      nvgStrokeWidth(vg, mark.width);
      nvgStroke(vg);
      break;
    case KnobMark::Wedge:
      move(-spread, -.88f);
      line(spread, -.88f);
      line(0, -.04f);
      finish(mark.hollow);
      break;
    case KnobMark::Fin:
      move(-spread, -.7f);
      line(-spread * .25f, -1.2f);
      line(spread, -.72f);
      finish(mark.hollow);
      break;
    case KnobMark::Tab:
      move(-spread, -.76f);
      line(-spread, -1.15f);
      if (mark.count % 2) {
        line(spread * .2f, -1.15f);
        line(spread * .2f, -1.03f);
        line(spread, -1.03f);
      } else
        line(spread, -1.15f);
      line(spread, -.76f);
      finish(mark.hollow);
      break;
    case KnobMark::Blade:
      move(-spread * .65f, -.12f);
      line(-spread, -1.14f);
      line(spread, -1.14f);
      line(spread * .65f, -.12f);
      finish(mark.hollow);
      break;
    case KnobMark::BrokenRing:
      // Center a straight pointer in the ring's symmetric gap. Match its
      // stroke width; avoid a second arc that makes the rim look uneven.
      move(0, -.86f);
      line(0, -.43f);
      nvgStroke(vg);
      break;
    case KnobMark::Beads: {
      // Keep even the smallest bead readable, reducing the count before
      // enlarged dots would run together on a small face.
      float minimum =
          std::max(.65f, std::min(1.5f, 18.f / std::max(1.f, pixels)));
      float largest = std::max(minimum, mark.width);
      float span = (point(0, -length) - point(0, -.14f)).norm();
      count =
          std::min(count, std::max(2, int(span / (2 * largest + .35f)) + 1));
      for (int i = 0; i < count; ++i) {
        float t = float(i) / std::max(1, count - 1);
        dot(mark.irregularity * std::sin(i * 2.f), -.14f - t * (length - .14f),
            std::max(minimum, mark.width * (.6f + .4f * t)));
      }
      break;
    }
    case KnobMark::BentArm:
      move(0, 0);
      line(spread, -.2f);
      line(-spread * .55f, -.42f);
      line(0, -.79f);
      nvgStroke(vg);
      dot(0, 0, mark.width * 1.2f);
      nvgBeginPath(vg);
      move(-spread, -.72f);
      line(0, -.96f);
      line(spread, -.72f);
      finish(mark.hollow);
      break;
    case KnobMark::Hatched:
      nvgStrokeColor(vg, nvgTransRGBAf(ink, .38f));
      nvgStrokeWidth(vg, mark.width * .55f);
      for (int i = 0; i < count; ++i) {
        float y = -.65f + 1.3f * (i + .5f) / count;
        float x = std::sqrt(.78f * .78f - y * y);
        move((-x - y) * .7071f, (-x + y) * .7071f);
        line((x - y) * .7071f, (x + y) * .7071f);
      }
      nvgStroke(vg);
      nvgBeginPath(vg);
      move(0, -.12f);
      line(0, -.88f);
      nvgStrokeColor(vg, ink);
      nvgStrokeWidth(vg, mark.width * 1.4f);
      nvgStroke(vg);
      break;
    default:
      break;
  }
}
}  // namespace beekapoo
