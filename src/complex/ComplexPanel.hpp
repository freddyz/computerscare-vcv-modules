#pragma once
#include "PerspectivePentagonWidget.hpp"

namespace cpx {
struct PanelLettering : widget::TransparentWidget {
  std::string text;
  bool lightFaces = false;
  float size;

  PanelLettering(Rect bounds, std::string value, float height, int variant)
      : text(computerscare::type::alternates(value, variant)), size(height) {
    box = bounds;
  }

  void draw(const DrawArgs& args) override {
    auto* vg = args.vg;
    nvgFontFaceId(
        vg, computerscare::type::handle(computerscare::type::Face::Display));
    nvgFontSize(vg, size);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, panelInk(lightFaces));
    auto mid = box.size.mult(.5f);
    float width = nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr);
    nvgTranslate(vg, mid.x, mid.y);
    nvgScale(vg, std::min(1.f, box.size.x / std::max(1.f, width)), 1);
    nvgText(vg, 0, 0, text.c_str(), nullptr);
  }
};

// Two skewed eyes and a different expression for each panel.
struct PanelFace : widget::TransparentWidget {
  int expression;
  void draw(const DrawArgs& args) override {
    auto* vg = args.vg;
    nvgTranslate(vg, 1, 4);
    nvgRotate(vg, -.19f + expression * .045f);
    nvgStrokeColor(vg, nvgRGB(17, 17, 17));
    nvgStrokeWidth(vg, 2.1f);
    nvgBeginPath(vg);
    nvgRect(vg, 0, 0, 7, 3);
    nvgRect(vg, 11, 1, 7, 3);
    nvgMoveTo(vg, 9, 5);
    nvgLineTo(vg, 8, 9);
    nvgLineTo(vg, 11, 9);
    nvgMoveTo(vg, 1, 13);
    nvgLineTo(vg, 10, 15 - 2 * expression);
    nvgLineTo(vg, 17, 12);
    nvgLineTo(vg, 17, 15);
    nvgStroke(vg);
  }
};

inline void panelBlock(ModuleWidget* owner, Rect bounds, int seed,
                       PanelTone tone = PanelTone::Normal) {
  auto* block = new PerspectivePentagonWidget(nullptr, seed);
  block->box = bounds;
  block->display->tone = tone;
  owner->addChild(block);
}

inline void panelHeader(ModuleWidget* owner, int variant, std::string name) {
  float width = owner->box.size.x;
  bool wide = width > 120;
  int seed = 100 * (variant + 1);
  panelBlock(owner, Rect(0, 0, width - 48, 35), seed);
  panelBlock(owner, Rect(width - 51, 0, 51, 35), seed + 1, PanelTone::Light);
  if (wide)
    owner->addChild(new PanelLettering(Rect(6, 3, 118, 27), name, 19, seed));
  else {
    owner->addChild(
        new PanelLettering(Rect(6, 2, 60, 14), "complex", 14, seed));
    owner->addChild(
        new PanelLettering(Rect(5, 15, 62, 14), name, 13, seed + 5));
  }
  auto* face = new PanelFace;
  face->expression = variant;
  face->box = Rect(width - 48, 9, 21, 20);
  owner->addChild(face);
}
}  // namespace cpx
