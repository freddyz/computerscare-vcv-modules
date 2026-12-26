#pragma once
#include <array>
#include <cstdint>

#include "Beekapoo/drawing/BeekapooFaces.hpp"
#include "Beekapoo/drawing/BeekapooKnobMarks.hpp"
#include "Beekapoo/panel/BeekapooIdentity.hpp"
#include "Beekapoo/panel/BeekapooParamLayout.hpp"
#include "Computerscare.hpp"
#include "ComputerscareTypeface.hpp"

namespace beekapoo {
// Retain palette selection separately while the panel uses a monochrome skin.
inline NVGcolor panelGray(NVGcolor color) {
  float value = color.r * .2126f + color.g * .7152f + color.b * .0722f;
  return nvgRGBAf(value, value, value, color.a);
}

inline uint32_t controlHash(const std::string& text) {
  uint32_t hash = 2166136261u;
  for (unsigned char c : text) {
    hash ^= c;
    hash *= 16777619u;
  }
  return hash;
}
inline std::string moduleStyleName(const plugin::Model* model) {
  if (!model || !model->plugin) return "Unknown module";
  return model->plugin->getBrand() + "\x1f" + model->name + "\x1f" +
         model->plugin->slug + "/" + model->slug;
}
struct ControlStyle {
  float hue, saturation, lightness, exponent, ripple, rotation, pointer;
  int lobes;
  float size, aspectX, aspectY, bevel;
  int shape, indicator;
  float ink;
  bool tipDot, innerRing;
  int border, ridges;
  float borderWidth;
  NVGcolor color(float shade = 0, bool dark = false) const {
    if (dark) {
      float value = clamp(.86f - lightness * .55f + shade, .015f, .95f);
      return nvgRGBf(value, value, value);
    }
    return panelGray(
        nvgHSL(hue, saturation, clamp(lightness + shade, .015f, .9f)));
  }
  NVGcolor indicatorColor(bool dark = false) const {
    float value = dark ? .05f + .08f * (1.f - ink) : ink;
    return nvgRGBf(value, value, value);
  }
};
inline ControlStyle controlStyle(const std::string& parameter,
                                 const std::string& source,
                                 const PatchIdentity& patch = PatchIdentity()) {
  uint64_t family =
      mixIdentity(controlHash(paramFamily(parameter)), patch.types);
  uint64_t module = mixIdentity(controlHash(source), patch.modules);
  uint64_t detail = mixIdentity(family ^ module, patch.wiring);
  uint64_t maker = mixIdentity(patch.manufacturerTypes, 0x6d616b6572ull);
  uint64_t makerCount = mixIdentity(patch.manufacturers, maker);
  auto part = [](uint64_t hash, unsigned shift) {
    return float((hash >> shift) & 255u) / 255.f;
  };
  // One discrete, restrained palette for the complete subpatch. Parameter
  // families vary in shade and a neighbouring hue, never across a rainbow.
  const float hues[] = {.48f, .25f, .59f, .07f, .52f, .77f};
  unsigned palette = patchPalette(patch);
  // Half the families are circular. The patch chooses their shared edge
  // treatment, with occasional family-wide variations.
  uint64_t theme = mixIdentity(patch.types, maker);
  constexpr unsigned circleWeight = 50;
  unsigned roll = mixIdentity(maker ^ family, module) % 100;
  unsigned unusual = mixIdentity(module, family ^ 0x7368617065ull) % 100;
  int shape = roll < circleWeight ? 6
              : unusual < 22      ? 0
              : unusual < 38      ? 3
              : unusual < 48      ? 5
              : unusual < 78      ? 1
              : unusual < 90      ? 7
              : unusual < 98      ? 8
              : unusual < 99      ? 2
                                  : 4;
  bool circle = shape == 6;
  uint64_t edgeFamily = mixIdentity(controlHash(paramFamily(parameter)), theme);
  int border = int((theme >> 24) % 4);
  if (edgeFamily % 5 == 0) border = int((edgeFamily >> 12) % 4);
  uint64_t surface = mixIdentity(family, maker);
  const float grays[] = {.035f, .075f, .13f, .21f, .32f, .46f, .6f, .75f};
  float lightness =
      grays[(surface >> 8) % 8] + (paramNumber(parameter) % 3 - 1) * .008f;
  float ink = lightness < .4f ? .76f + part(detail, 56) * .23f
                              : .035f + part(detail, 56) * .13f;
  bool oblong = !circle && (module >> 48) % 6 == 0;
  float aspect = circle   ? 1.f
                 : oblong ? .74f + part(module, 24) * .12f
                          : .9f + part(module, 24) * .1f;
  return {hues[palette] + (part(family, 8) - .5f) * .025f,
          palette == 4 ? .09f : .28f + part(family, 16) * .18f,
          lightness,
          2.6f + part(maker, 0) * 1.4f + part(module, 0) * 3.8f,
          .025f + part(detail, 8) * .065f,
          (part(detail, 16) - .5f) * .65f,
          .65f + part(detail, 40) * 2.f,
          3 + int((detail >> 24) % 5),
          .7f + part(family, 0) * .7f,
          module & 1 ? aspect : 1.f,
          module & 1 ? 1.f : aspect,
          circle ? .45f + part(detail, 32) * .65f
                 : .7f + part(makerCount, 32) * .8f + part(detail, 32) * .6f,
          shape,
          int((detail >> 48) % (circle ? 2 : 4)),
          ink,
          !circle && ((detail >> 52) % 3 != 0),
          (surface >> 40) % 3 == 0 && (!circle || border == 0),
          border,
          16 + 4 * int((theme >> 40) % 5),
          .45f + part(theme, 48) * .5f};
}
inline NVGcolor patchCableColor(const PatchIdentity& patch, size_t cable) {
  auto style = controlStyle("Cable", "Cable", patch);
  // Cable shades stay independent of the knob's wider black-to-gray range.
  uint64_t family = mixIdentity(controlHash(paramFamily("Cable")), patch.types);
  float lightness = .428f + float((family >> 24) & 255u) / 255.f * .2f;
  const float shades[] = {-.08f, .04f, .14f, -.16f};
  return panelGray(nvgHSL(style.hue + (cable % 3 - 1.f) * .008f,
                          std::min(.65f, style.saturation + .12f),
                          clamp(lightness + shades[cable % 4], .28f, .74f)));
}
inline NVGcolor generatedCableColor(const PatchIdentity& patch, size_t cable) {
  const NVGcolor colors[] = {nvgRGB(231, 76, 91), nvgRGB(240, 181, 55),
                             nvgRGB(40, 158, 224), nvgRGB(49, 185, 139),
                             nvgRGB(164, 106, 223)};
  return colors[(cable + patch.types % 5) % 5];
}
// Native Rack interaction and parameter identity, with a cached procedural
// face. No SVG rotation, parameter proxy, new DSP work or per-frame geometry.
struct ParametricKnob : app::Knob {
  float lastDrawnValue = NAN;
  ControlStyle style = controlStyle("Parameter", "Module");
  KnobMarkStyle mark;
  std::array<Vec, 48> profile;
  std::array<float, 64> pointerRadii{};
  std::array<Vec, 64> ridgePoints{};
  float circleRadius = 0;
  FaceKind faceKind = Generated;
  int faceSize = 0;
  int finish = AutoFinish;
  bool lightFinish() const {
    return finish == AutoFinish ? dark : finish == LightFinish;
  }
  void chooseFace(FaceKind next, int size, int nextFinish) {
    if (next != faceKind || size != faceSize || finish != nextFinish) {
      finish = nextFinish;
      faceSize = size;
      faceKind = next;
      faceBuffer->setDirty();
    }
  }
  bool normalizedSize = false;
  widget::FramebufferWidget* faceBuffer;
  std::string identity;
  int channelNumber = 0;
  bool numberedLabel = false;
  bool groupedNumber = false;
  int groupOrdinal = 0;
  int groupModuleOrdinal = 0;
  void setGroupedNumber(bool next, int ordinal = 0, int moduleOrdinal = 0) {
    if (groupedNumber == next && groupOrdinal == ordinal &&
        groupModuleOrdinal == moduleOrdinal)
      return;
    groupedNumber = next;
    groupOrdinal = ordinal;
    groupModuleOrdinal = moduleOrdinal;
    faceBuffer->setDirty();
  }
  std::string numberLabel() {
    auto* q = getParamQuantity();
    const int value = numberedLabel      ? channelNumber
                      : groupOrdinal > 0 ? groupOrdinal
                      : q                ? int(std::round(q->getValue()))
                                         : 0;
    return (groupModuleOrdinal > 0 ? std::to_string(groupModuleOrdinal) + "."
                                   : "") +
           std::to_string(value);
  }
  bool dark = false;
  unsigned numberCorner = 0;
  uint64_t numberSeed = 0;
  Vec numberPosition() const {
    const Vec corners[] = {Vec(4.f, 4.f), Vec(20.f, 4.f), Vec(20.f, 20.f),
                           Vec(4.f, 20.f)};
    return corners[numberCorner];
  }
  computerscare::type::Text numberText;
  void setDark(bool next) {
    if (dark == next) return;
    dark = next;
    faceBuffer->setDirty();
  }
  float lastRange = NAN;
  struct Face : widget::Widget {
    ParametricKnob* owner;
    void draw(const DrawArgs& args) override { owner->drawControl(args); }
  };
  ParametricKnob() {
    box.size = Vec(24, 24);
    minAngle = -.75f * M_PI;
    maxAngle = .75f * M_PI;
    faceBuffer = new widget::FramebufferWidget;
    faceBuffer->box.size = box.size;
    addChild(faceBuffer);
    auto* face = new Face;
    face->owner = this;
    face->box.size = box.size;
    faceBuffer->addChild(face);
    setIdentity("Parameter", "Module");
  }
  void setIdentity(const std::string& parameter, const std::string& source,
                   const PatchIdentity& patch = PatchIdentity(),
                   bool normalize = false) {
    std::string next =
        source + "\n" + parameter + std::to_string(patch.modules) + ":" +
        std::to_string(patch.types) + ":" + std::to_string(patch.wiring) + ":" +
        std::to_string(patch.manufacturers) + ":" +
        std::to_string(patch.manufacturerTypes);
    if (next == identity && normalizedSize == normalize) return;
    normalizedSize = normalize;
    identity = next;
    numberSeed = patch.manufacturerTypes;
    numberCorner = mixIdentity(numberSeed, 0x6e756d626572ull) % 4;
    channelNumber = paramNumber(parameter);
    numberedLabel =
        std::any_of(parameter.begin(), parameter.end(),
                    [](unsigned char c) { return std::isdigit(c); });
    style = controlStyle(parameter, source, patch);
    mark = knobMarkStyle(controlHash(paramFamily(parameter)),
                         controlHash(source), patch);
    uint64_t blendHash =
        mixIdentity(controlHash(paramFamily(parameter)) ^ controlHash(source),
                    mixIdentity(patch.wiring, patch.manufacturers));
    bool circle = style.shape == 6;
    bool straight = style.shape == 1 || style.shape == 7 || style.shape == 8;
    float blend =
        circle ? 0.f : .08f + float((blendHash >> 8) & 255u) / 255.f * .2f;
    float phase = float((blendHash >> 24) & 255u) / 255.f * 2.f * M_PI;
    float dent =
        circle ? 0.f : .015f + float((blendHash >> 40) & 255u) / 255.f * .07f;
    // Sample along edges rather than around a radius: every corner must land
    // on the outline, and blending must not bow the straight sections.
    if (straight) {
      std::vector<Vec> corners;
      if (style.shape == 1) {
        int sides = 3 + style.lobes % 3;
        for (int i = 0; i < sides; ++i) {
          float angle =
              -M_PI / 2 + (sides == 4 ? M_PI / 4 : 0) + 2.f * M_PI * i / sides;
          corners.emplace_back(std::cos(angle), std::sin(angle));
        }
      } else if (style.shape == 7) {
        // Three square edges and one bowed side.
        corners = {Vec(-.84f, -.84f), Vec(.72f, -.84f), Vec(.72f, .84f),
                   Vec(-.84f, .84f)};
      } else {
        // Triangle on the left, half a hexagon on the right.
        corners = {Vec(0, -.866f),  Vec(.5f, -.866f), Vec(1, 0),
                   Vec(.5f, .866f), Vec(0, .866f),    Vec(-1, 0)};
      }
      for (size_t edge = 0; edge < corners.size(); ++edge) {
        size_t start = edge * profile.size() / corners.size();
        size_t end = (edge + 1) * profile.size() / corners.size();
        Vec a = corners[edge], b = corners[(edge + 1) % corners.size()];
        for (size_t i = start; i < end; ++i) {
          float t = float(i - start) / float(end - start);
          profile[i] = style.shape == 7 && edge == 1
                           ? a * ((1 - t) * (1 - t)) +
                                 Vec(1.6f, 0) * (2 * t * (1 - t)) + b * (t * t)
                           : a * (1 - t) + b * t;
        }
      }
    } else
      for (size_t i = 0; i < profile.size(); ++i) {
        float angle = float(i) * 2.f * M_PI / profile.size();
        float c = std::cos(angle), s = std::sin(angle);
        float x = c, y = s;
        float radius = 1;
        if (style.shape == 0 || style.shape == 3) {
          x = std::copysign(std::pow(std::abs(c), 2.f / style.exponent), c);
          y = std::copysign(std::pow(std::abs(s), 2.f / style.exponent), s);
          if (style.shape == 3) {
            float skew = (float((blendHash >> 48) & 255u) / 255.f - .5f) * .55f;
            x += skew * y;
            y *= 1.f + .1f * c;
          }
        } else if (style.shape == 2) {
          radius = 1 + style.ripple * std::cos(style.lobes * angle);
        } else if (style.shape == 4) {
          radius = i % 4 < 2 ? 1.f : .88f + style.ripple * .4f;
        } else if (!circle) {
          radius = 1 + .19f * std::cos(angle) + .11f * std::sin(3 * angle);
        }
        Vec secondary;
        if (blendHash % 3 == 0) {
          float exponent = 2.5f + float((blendHash >> 16) & 255u) / 255.f * 3.f;
          secondary =
              Vec(std::copysign(std::pow(std::abs(c), 2.f / exponent), c),
                  std::copysign(std::pow(std::abs(s), 2.f / exponent), s));
        } else {
          int lobes = blendHash % 3 == 1 ? 2 : 3 + int((blendHash >> 32) % 3);
          float r = 1.f + .22f * std::cos(lobes * angle + phase);
          secondary = Vec(c, s) * r;
        }
        Vec combined = Vec(x, y) * radius * (1 - blend) + secondary * blend;
        float damping =
            1.f - dent * std::pow(std::max(0.f, std::cos(angle - phase)), 8.f);
        profile[i] = combined * damping;
      }
    for (auto& point : profile) {
      float x = point.x, y = point.y;
      point =
          Vec((x * std::cos(style.rotation) - y * std::sin(style.rotation)) *
                  style.aspectX,
              (x * std::sin(style.rotation) + y * std::cos(style.rotation)) *
                  style.aspectY) *
          7.8f;
    }
    float maximumX = 0, maximumY = 0, maximumRadius = 0;
    for (const auto& point : profile) {
      maximumX = std::max(maximumX, std::abs(point.x));
      maximumY = std::max(maximumY, std::abs(point.y));
      maximumRadius = std::max(maximumRadius, point.norm());
    }
    float fitted = std::min(10.5f / std::max(1.f, maximumX),
                            (11.5f - style.bevel) / std::max(1.f, maximumY));
    fitted =
        std::min(fitted, (11.5f - style.bevel) / std::max(1.f, maximumRadius));
    // Reserve ink thickness and the protrusion's complete swept area, not
    // just its initial pose. Original styles keep their existing fit.
    if (mark.kind != KnobMark::Original) {
      float sweep = mark.projects() ? 1.23f : 1.f;
      float padding = std::max(style.bevel, mark.width * 1.2f);
      fitted = std::min(
          fitted, (11.5f - padding) / (std::max(1.f, maximumRadius) * sweep));
    }
    // Equal hit boxes can make round knobs look much larger than diamonds.
    // Limit the painted area for manual sizes, keeping the pointer sweep safe.
    if (normalize) {
      float twiceArea = 0;
      for (size_t i = 0; i < profile.size(); ++i) {
        Vec a = profile[i], b = profile[(i + 1) % profile.size()];
        twiceArea += a.x * b.y - a.y * b.x;
      }
      constexpr float targetArea = 250.f;
      fitted = std::min(fitted, std::sqrt(2 * targetArea /
                                          std::max(1.f, std::abs(twiceArea))));
    }
    for (auto& point : profile) point *= fitted;
    circleRadius = circle ? profile[0].norm() : 0;
    if (circle && style.border == 3)
      for (int i = 0; i < style.ridges; ++i) {
        float angle = 2.f * M_PI * (i + .5f) / style.ridges;
        Vec direction(std::cos(angle), std::sin(angle));
        ridgePoints[i * 2] = direction * (circleRadius - .35f);
        ridgePoints[i * 2 + 1] = direction * (circleRadius - 1.35f);
      }
    // Cache the distance to the actual irregular face in each direction.
    // The longer pointer stays inside narrow/triangular profiles too.
    auto cross = [](Vec a, Vec b) { return a.x * b.y - a.y * b.x; };
    for (size_t i = 0; i < pointerRadii.size(); ++i) {
      float angle = i * 2.f * M_PI / pointerRadii.size();
      Vec ray(std::sin(angle), -std::cos(angle));
      float radius = 12;
      for (size_t edge = 0; edge < profile.size(); ++edge) {
        Vec a = profile[edge], side = profile[(edge + 1) % profile.size()] - a;
        float denominator = cross(ray, side);
        if (std::abs(denominator) < .0001f) continue;
        float distance = cross(a, side) / denominator;
        float along = cross(a, ray) / denominator;
        if (distance > 0 && along >= 0 && along <= 1)
          radius = std::min(radius, distance);
      }
      pointerRadii[i] = radius;
    }
    faceBuffer->setDirty();
  }
  void shape(NVGcontext* vg, Vec offset) const {
    nvgBeginPath(vg);
    if (style.shape == 6) {
      nvgCircle(vg, offset.x, offset.y, circleRadius);
      return;
    }
    for (size_t i = 0; i < profile.size(); ++i) {
      Vec p = profile[i] + offset;
      if (!i)
        nvgMoveTo(vg, p.x, p.y);
      else
        nvgLineTo(vg, p.x, p.y);
    }
    nvgClosePath(vg);
  }
  NVGcolor generatedColor(float shade) const {
    if (finish == AutoFinish) return style.color(shade, dark);
    float l = clamp((lightFinish() ? .83f : .21f) + shade, .03f, .98f);
    return nvgRGBf(l, l, l);
  }
  NVGcolor generatedInk() const {
    if (finish == AutoFinish) return style.indicatorColor(dark);
    return lightFinish() ? nvgRGB(20, 20, 20) : nvgRGB(243, 243, 243);
  }
  void drawFace(const DrawArgs& args, float angle) {
    auto* vg = args.vg;
    // The face is already rotated. Convert panel-space depth and lighting
    // back into its local coordinates so neither direction turns with it.
    auto local = [angle](Vec p) {
      return Vec(p.x * std::cos(angle) + p.y * std::sin(angle),
                 -p.x * std::sin(angle) + p.y * std::cos(angle));
    };
    const Vec center(12, 11.5f);
    if (mark.kind != KnobMark::BrokenRing) {
      // Match the section frames' down-right perspective, preserving the
      // thickness length so the rotating silhouette stays inside its bounds.
      const Vec depth =
          local(Vec(1, .65f) * (style.bevel / std::sqrt(1.f + .65f * .65f)));
      // Trace the front-facing edges at the top, the depth-facing edges
      // at the base, and join their endpoints. This makes a solid sidewall
      // rather than two separated copies of the face.
      auto lowerEdge = [&](size_t i) {
        Vec edge = profile[(i + 1) % profile.size()] - profile[i];
        return edge.x * depth.y - edge.y * depth.x < 0;
      };
      nvgBeginPath(vg);
      for (size_t i = 0; i < profile.size(); ++i) {
        bool before = lowerEdge((i + profile.size() - 1) % profile.size());
        bool after = lowerEdge(i);
        Vec a = center + profile[i] + (before ? depth : Vec());
        if (!i)
          nvgMoveTo(vg, a.x, a.y);
        else
          nvgLineTo(vg, a.x, a.y);
        if (before != after) {
          Vec b = center + profile[i] + (after ? depth : Vec());
          nvgLineTo(vg, b.x, b.y);
        }
      }
      nvgClosePath(vg);
      nvgFillColor(vg, generatedColor(-.27f));
      nvgFill(vg);
      nvgStrokeColor(vg, dark ? nvgRGB(120, 120, 120) : nvgRGB(29, 29, 29));
      nvgStrokeWidth(vg, .8f);
      nvgStroke(vg);
    }
    shape(vg, Vec(12, 11.5f));
    Vec lightStart = center + local(Vec(7, 4) - center);
    Vec lightEnd = center + local(Vec(18, 20) - center);
    nvgFillPaint(vg, nvgLinearGradient(
                         vg, lightStart.x, lightStart.y, lightEnd.x, lightEnd.y,
                         generatedColor(style.shape == 6 ? .04f : .09f),
                         generatedColor(style.shape == 6 ? -.02f : -.05f)));
    nvgFill(vg);
    nvgStrokeColor(vg, nvgRGB(32, 32, 32));
    nvgStrokeWidth(vg, .8f);
    if (mark.kind == KnobMark::BrokenRing) {
      nvgBeginPath(vg);
      if (style.shape == 6) {
        nvgArc(vg, 12, 11.5f, circleRadius * .86f, -M_PI / 2 + .24f,
               3 * M_PI / 2 - .24f, NVG_CW);
      } else {
        for (int i = 0; i <= 64; ++i) {
          float angle = .24f + (2.f * M_PI - .48f) * i / 64;
          auto p = knobMarkPoint(pointerRadii,
                                 Vec(std::sin(angle), -std::cos(angle)) * .86f);
          if (i)
            nvgLineTo(vg, p.x, p.y);
          else
            nvgMoveTo(vg, p.x, p.y);
        }
      }
      nvgLineCap(vg, NVG_ROUND);
      nvgStrokeWidth(vg, mark.width);
      nvgStrokeColor(vg, generatedInk());
    }
    nvgStroke(vg);
    if (style.shape == 6 && style.border && mark.kind == KnobMark::Original) {
      auto ink = generatedInk();
      nvgStrokeColor(vg, nvgTransRGBAf(ink, style.border == 3 ? .5f : .42f));
      nvgStrokeWidth(vg, style.borderWidth);
      nvgBeginPath(vg);
      nvgCircle(vg, 12, 11.5f,
                circleRadius - (style.border == 3 ? 1.5f : .75f));
      if (style.border == 2) nvgCircle(vg, 12, 11.5f, circleRadius - 1.65f);
      nvgStroke(vg);
      if (style.border == 3) {
        nvgBeginPath(vg);
        for (int i = 0; i < style.ridges; ++i) {
          Vec a = Vec(12, 11.5f) + ridgePoints[i * 2],
              b = Vec(12, 11.5f) + ridgePoints[i * 2 + 1];
          nvgMoveTo(vg, a.x, a.y);
          nvgLineTo(vg, b.x, b.y);
        }
        nvgLineCap(vg, NVG_BUTT);
        nvgStrokeWidth(vg, style.borderWidth * .65f);
        nvgStroke(vg);
      }
    }
    if (style.innerRing && mark.kind == KnobMark::Original) {
      nvgBeginPath(vg);
      nvgEllipse(vg, 12, 11.5f, 4.7f * style.aspectX, 4.7f * style.aspectY);
      nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 32));
      nvgStrokeWidth(vg, .45f);
      nvgStroke(vg);
    }
  }
  void step() override {
    auto* q = getParamQuantity();
    if (q && q->getValue() != lastDrawnValue) {
      lastDrawnValue = q->getValue();
      faceBuffer->setDirty();
    }
    float range = q ? q->getRange() : 0;
    if (range != lastRange) {
      lastRange = range;
      faceBuffer->setDirty();
    }
    app::Knob::step();
  }
  void onChange(const ChangeEvent& e) override {
    faceBuffer->setDirty();
    app::Knob::onChange(e);
  }
  void drawControl(const DrawArgs& args) {
    auto* q = getParamQuantity();
    float value = q ? (q->isBounded() ? q->getScaledValue()
                                      : std::fmod(q->getValue(), 1.f))
                    : .5f;
    if (!std::isfinite(value)) value = 0;
    float angle = minAngle + (maxAngle - minAngle) * clamp(value, 0.f, 1.f);
    auto* vg = args.vg;
    bool showNumber = groupedNumber && ((snap && q && q->getRange() <= 32) ||
                                        numberedLabel || groupOrdinal > 0);
    nvgSave(vg);
    if (showNumber) {
      // Reserve a corner inside the control's existing layout cell. The
      // number is outside the entire rotating body and its scale marks.
      Vec corner = numberPosition();
      nvgTranslate(vg, 12 + (corner.x < 12 ? 1.2f : -1.2f),
                   11.5f + (corner.y < 12 ? 1.2f : -1.2f));
      nvgScale(vg, .8f, .8f);
      nvgTranslate(vg, -12, -11.5f);
    }
    if (snap && q && q->getRange() >= 1) {
      int ticks =
          std::max(2, std::min(17, int(std::min(16.f, q->getRange())) + 1));
      nvgBeginPath(vg);
      for (int i = 0; i < ticks; ++i) {
        float angle = minAngle + (maxAngle - minAngle) * i / (ticks - 1);
        Vec direction(std::sin(angle), -std::cos(angle));
        Vec a = Vec(12, 12) + direction * 10.2f,
            b = Vec(12, 12) + direction * 11.5f;
        nvgMoveTo(vg, a.x, a.y);
        nvgLineTo(vg, b.x, b.y);
      }
      nvgStrokeWidth(vg, .65f);
      nvgStrokeColor(vg, dark ? nvgRGB(205, 205, 205) : style.color(-.3f));
      nvgStroke(vg);
    }
    nvgSave(vg);
    if (faceKind != Generated)
      paintControlFace(vg, faceKind, angle, faceSize, dark, false, false,
                       finish);
    else {
      nvgTranslate(vg, 12, 11.5f);
      nvgRotate(vg, angle);
      nvgTranslate(vg, -12, -11.5f);
      drawFace(args, angle);
      // The cached body and pointer rotate together; scale marks and numbers
      // stay upright. The normalized profile fits at every angle.
      angle = 0;
      Vec direction(std::sin(angle), -std::cos(angle));
      float index = std::fmod(angle + 2.f * M_PI, 2.f * M_PI) *
                    pointerRadii.size() / (2.f * M_PI);
      int lower = int(index) % pointerRadii.size();
      float edge = pointerRadii[lower] +
                   (pointerRadii[(lower + 1) % pointerRadii.size()] -
                    pointerRadii[lower]) *
                       (index - int(index));
      float length = edge * (.76f + style.ripple * .55f);
      Vec center(12, 11.5f),
          end = center +
                direction * std::max(1.5f, length - style.pointer * .35f);
      const auto ink = generatedInk();
      nvgStrokeColor(args.vg, ink);
      nvgLineCap(args.vg, NVG_ROUND);
      if (mark.kind != KnobMark::Original) {
        float transform[6];
        nvgCurrentTransform(vg, transform);
        float pixels = 24.f * std::sqrt(transform[0] * transform[0] +
                                        transform[1] * transform[1]);
        drawKnobMark(vg, mark, pointerRadii, ink, generatedColor(0), pixels);
      } else if (snap) {
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, end.x, end.y, 1.45f);
        nvgFillColor(args.vg, ink);
        nvgFill(args.vg);
      } else {
        Vec start = center + direction * (.4f + style.pointer * .25f);
        nvgBeginPath(vg);
        if (style.indicator < 2) {
          nvgLineCap(vg, style.indicator == 0 ? NVG_BUTT : NVG_ROUND);
          nvgMoveTo(vg, start.x, start.y);
          nvgLineTo(vg, end.x, end.y);
          nvgStrokeWidth(vg, style.pointer);
          nvgStroke(vg);
        } else {
          float half = style.pointer * .85f;
          nvgMoveTo(vg, start.x - half, start.y);
          nvgLineTo(vg, start.x + half,
                    start.y + (style.indicator == 3 ? .5f : 0));
          if (style.indicator == 3)
            nvgLineTo(vg, end.x + half * .6f, end.y + 1);
          nvgLineTo(vg, end.x, end.y);
          nvgClosePath(vg);
          nvgFillColor(vg, ink);
          nvgFill(vg);
        }
        if (style.tipDot) {
          nvgBeginPath(vg);
          nvgCircle(vg, end.x, end.y, .7f + style.pointer * .3f);
          nvgFillColor(vg, ink);
          nvgFill(vg);
        }
      }
    }
    nvgRestore(vg);
    nvgRestore(vg);
    if (showNumber) {
      auto font = computerscare::type::font(computerscare::type::Face::Display);
      if (font) {
        const auto& number = numberText.get(numberLabel(), numberSeed);
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 6);
        float textWidth =
            nvgTextBounds(args.vg, 0, 0, number.c_str(), nullptr, nullptr);
        float available = groupModuleOrdinal > 0 ? 11.f : 7.f;
        if (textWidth > available)
          nvgFontSize(args.vg, 6 * available / textWidth);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg,
                     dark ? nvgRGB(230, 230, 230) : nvgRGB(40, 40, 40));
        Vec position = numberPosition();
        nvgText(args.vg, position.x, position.y, number.c_str(), nullptr);
      }
    }
  }
};
}  // namespace beekapoo
