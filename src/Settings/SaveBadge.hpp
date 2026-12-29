#pragma once
#include "../ComputerscareTypeface.hpp"
#include "../Phlooper/Block.hpp"
#include "Settings.hpp"

namespace cssettings {
// The toolbar can also be present in dev mode with Settings switched off.
float belowVersionToolbar(float rightEdge);

struct SaveBadge : phlooper::WarpedBlock {
  std::string title;
  float wink = 0, smirk = 0, opacity = 1;
  static constexpr double duration = 1.5;
  double expires = 0;

  SaveBadge() {
    configure(Rect(Vec(), Vec(178, 36)), 3, 1.8f, 241, nvgRGB(35, 39, 40));
  }
  static float eyeClosure(double age) {
    // Close quickly, hold for a beat, then ease back open.
    float t =
        clamp(float(std::min((age - .09) / .06, (.34 - age) / .10)), 0.f, 1.f);
    return t * t * (3 - 2 * t);
  }
  void setAge(double age) {
    wink = eyeClosure(age);
    // The lifted corner settles a fraction later than the eyelid.
    smirk = eyeClosure(age * .76);
    opacity = clamp(float((duration - age) / .25), 0.f, 1.f);
  }
  void step() override {
    double remaining = expires - system::getTime();
    if (!prefs.confirmations || remaining <= 0) {
      requestDelete();
      return;
    }
    setAge(duration - remaining);
    if (!parent) return;
    box.size.x = std::min(178.f, std::max(0.f, parent->box.size.x - 16));
    box.pos.x = 8;
    auto* bar = APP->scene->menuBar;
    box.pos.y = std::max(bar ? bar->box.getBottom() + 8.f : 34.f,
                         belowVersionToolbar(box.getRight()));
  }
  // Local geometry of SettingsLogo.svg, with a separate movable right eyelid.
  void drawFace(NVGcontext* vg) const {
    nvgSave(vg);
    nvgTranslate(vg, 20, 17 + smirk);
    nvgRotate(vg, .22f * smirk);
    nvgTranslate(vg, -20, -17);
    nvgTransform(vg, 1.22f, -.38f, .04f, 1.18f, 8, 12);
    nvgFillColor(vg, nvgRGB(250, 250, 246));
    for (int i = 0; i < 2; i++) {
      float x = i ? 9.35f : 0;
      float closed = i ? wink : 0.f;
      nvgBeginPath(vg);
      // Pinch the inside corner and lift the outer edge into a crooked wink.
      nvgMoveTo(vg, x, 2.2f * closed);
      nvgLineTo(vg, x + 8, 0);
      nvgLineTo(vg, x + 8, 4 - 2.4f * closed);
      nvgLineTo(vg, x + 3.6f, 4 - 1.4f * closed);
      nvgLineTo(vg, x + 8, 4 + 1.1f * closed);
      nvgLineTo(vg, x + 8, 4 + 2.6f * closed);
      nvgLineTo(vg, x, 4 - .85f * closed);
      nvgClosePath(vg);
      if (closed < .95f) {
        nvgRect(vg, x + (i ? 2.1f : 2.65f), 1.33f + .67f * closed,
                i ? 3.2f : 4.f, 1.34f * (1 - closed));
        nvgPathWinding(vg, NVG_HOLE);
      }
      nvgFill(vg);
    }
    nvgBeginPath(vg);
    nvgRect(vg, 8, 5.34f, 1.34f, 4);
    nvgRect(vg, 9.3f, 8, 2.2f, 1.34f);
    // The left end stays hooked down. Only the short right end turns up.
    nvgMoveTo(vg, 0, 10.7f);
    nvgLineTo(vg, 12.2f, 10.7f + 1.35f * smirk);
    nvgLineTo(vg, 16.6f, 10.7f - 1.8f * smirk);
    nvgLineTo(vg, 16.6f, 10.7f - 3.1f * smirk);
    nvgLineTo(vg, 18.7f, 10.7f - 3.35f * smirk);
    nvgLineTo(vg, 18.7f, 13.34f - 4.7f * smirk);
    nvgLineTo(vg, 16, 13.34f - 2.8f * smirk);
    nvgLineTo(vg, 16, 12 - 1.46f * smirk);
    nvgLineTo(vg, 12.6f, 12 + 1.8f * smirk);
    nvgLineTo(vg, 2.7f, 12 + .25f * smirk);
    nvgLineTo(vg, 2.7f, 13.34f);
    nvgLineTo(vg, 0, 13.34f);
    nvgClosePath(vg);
    nvgFill(vg);
    nvgRestore(vg);
  }
  void draw(const DrawArgs& args) override {
    if (box.size.x < 80 || !prefs.confirmations) return;
    auto* vg = args.vg;
    nvgSave(vg);
    nvgGlobalAlpha(vg, opacity);
    WarpedBlock::draw(args);
    drawFace(vg);
    float right = box.size.x - 10;
    nvgBeginPath(vg);
    nvgMoveTo(vg, right - 15, 17);
    nvgLineTo(vg, right - 10, 22);
    nvgLineTo(vg, right, 10);
    nvgStrokeColor(vg, nvgRGB(53, 230, 124));
    nvgStrokeWidth(vg, 3);
    nvgStroke(vg);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFontFaceId(vg, computerscare::type::handle());
    nvgFontSize(vg, 15);
    float length = nvgTextBounds(vg, 0, 0, title.c_str(), nullptr, nullptr);
    float space = box.size.x - 68;
    if (length > space) nvgFontSize(vg, 15 * space / length);
    nvgFillColor(vg, nvgRGB(250, 250, 246));
    nvgText(vg, 37 + space * .5f, 16.5f, title.c_str(), nullptr);
    nvgRestore(vg);
  }
};
inline void confirmSave(bool branch, bool snapshot) {
  if (!prefs.confirmations || !APP->scene) return;
  SaveBadge* badge = nullptr;
  for (auto* child : APP->scene->children)
    if (auto* existing = dynamic_cast<SaveBadge*>(child)) {
      if (!existing->requestedDelete) {
        badge = existing;
        break;
      }
    }
  if (!badge) {
    badge = new SaveBadge;
    APP->scene->addChild(badge);
  }
  badge->title = snapshot ? "Snapshot saved"
                 : branch ? "Branch saved"
                          : "Version saved";
  badge->expires = system::getTime() + SaveBadge::duration;
  badge->step();
}
}  // namespace cssettings
