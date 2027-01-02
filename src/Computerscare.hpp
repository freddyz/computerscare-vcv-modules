#pragma once

#include "rack.hpp"

using namespace rack;

// Forward-declare the Plugin, defined in Template.cpp
extern Plugin* pluginInstance;
// UI-thread installation; also called by browser previews before any instance
// exists.
void installBeekapooRackHooks();

/*
        Toly Poolkit
        Wally Porkshop
*/
// Forward-declare each Model, defined in each module source file
extern Model* modelComputerscareVatchPersions;
extern Model* modelComputerscareDebug;

extern Model* modelComputerscarePatchSequencer;
extern Model* modelComputerscareLaundrySoup;
extern Model* modelComputerscareILoveCookies;
extern Model* modelComputerscareOhPeas;
extern Model* modelComputerscareKnolyPobs;
extern Model* modelComputerscareVolyPector;
extern Model* modelComputerscareBolyPuttons;
extern Model* modelComputerscareRolyPouter;
extern Model* modelComputerscareTolyPools;
extern Model* modelComputerscareSolyPequencer;
extern Model* modelComputerscareFolyPace;
extern Model* modelComputerscareStolyFickPigure;
extern Model* modelComputerscareBlank;
extern Model* modelComputerscareBlankExpander;
extern Model* modelComputerscareGolyPenerator;
extern Model* modelComputerscareMolyPatrix;
extern Model* modelComputerscareMelyPorge;
extern Model* modelComputerscareSlolyPit;
extern Model* modelComputerscareBlunch;

extern Model* modelComputerscareHorseADoodleDoo;
extern Model* modelComputerscareDrolyPaw;

extern Model* modelComputerscareTolyPoolsV2;
extern Model* modelComputerscarePortaloof;

static const NVGcolor COLOR_COMPUTERSCARE_LIGHT_GREEN =
    nvgRGB(0xC0, 0xE7, 0xDE);
static const NVGcolor COLOR_COMPUTERSCARE_GREEN = nvgRGB(0x24, 0xc9, 0xa6);
static const NVGcolor COLOR_COMPUTERSCARE_RED = nvgRGB(0xC4, 0x34, 0x21);
static const NVGcolor COLOR_COMPUTERSCARE_YELLOW = nvgRGB(0xE4, 0xC4, 0x21);
static const NVGcolor COLOR_COMPUTERSCARE_BLUE = nvgRGB(0x24, 0x44, 0xC1);
static const NVGcolor COLOR_COMPUTERSCARE_PINK = nvgRGB(0xAA, 0x18, 0x31);
static const NVGcolor COLOR_COMPUTERSCARE_TRANSPARENT =
    nvgRGBA(0x00, 0x00, 0x00, 0x00);
static const NVGcolor BLACK = nvgRGB(0x00, 0x00, 0x00);

namespace rack {
namespace app {

struct ComputerscareSVGPanel;

struct ComputerscareSVGPanel : widget::FramebufferWidget {
  NVGcolor backgroundColor;
  void step() override;
  void setBackground(std::shared_ptr<Svg> svg);
};

struct ComputerscareSvgPort : PortWidget {
  widget::FramebufferWidget* fb;
  widget::SvgWidget* sw;
  CircularShadow* shadow;
  float svgScale = 1.f;
  bool tinyRail = false;

  ComputerscareSvgPort();
  void draw(const DrawArgs& args) override;
  void setSvg(std::shared_ptr<Svg> svg);
  void setSvgScale(float scale);
  DEPRECATED void setSVG(std::shared_ptr<Svg> svg) { setSvg(svg); }
};

}  // namespace app
}  // namespace rack
struct BGPanel : Widget {
  NVGcolor color;

  BGPanel(NVGcolor _color) { color = _color; }

  void step() override { Widget::step(); }

  void draw(const DrawArgs& args) override {
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0.0, 0.0, box.size.x, box.size.y);
    nvgFillColor(args.vg, color);
    nvgFill(args.vg);
    Widget::draw(args);
  }
};

struct InputBlockBackground : TransparentWidget {
  InputBlockBackground() {}
  void draw(const DrawArgs& args) override {
    nvgBeginPath(args.vg);
    nvgRect(args.vg, box.pos.x, box.pos.y, box.size.x, box.size.y);
    nvgStrokeColor(args.vg, COLOR_COMPUTERSCARE_BLUE);
    nvgStrokeWidth(args.vg, 2.5);
    nvgFillColor(args.vg, COLOR_COMPUTERSCARE_LIGHT_GREEN);
    nvgFill(args.vg);
    Widget::draw(args);
  }
};

struct IsoButton : SvgSwitch {
  IsoButton() {
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-iso-button-down.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-iso-button-up.svg")));
  }
};
struct SmallIsoButton : SvgSwitch {
  bool disabled = true;
  bool lastDisabled = false;
  std::vector<std::shared_ptr<Svg>> enabledFrames;
  std::vector<std::shared_ptr<Svg>> disabledFrames;

  SmallIsoButton() {
    enabledFrames.push_back(APP->window->loadSvg(
        asset::plugin(pluginInstance,
                      "res/components/computerscare-iso-button-small-up.svg")));
    enabledFrames.push_back(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/computerscare-iso-button-small-down.svg")));

    disabledFrames.push_back(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/computerscare-iso-button-small-up-grey.svg")));
    disabledFrames.push_back(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/computerscare-iso-button-small-down-grey.svg")));

    addFrame(enabledFrames[0]);
    addFrame(enabledFrames[1]);
    shadow->opacity = 0.f;
  }

  void step() override {
    if (disabled != lastDisabled) {
      if (disabled) {
        frames[0] = disabledFrames[0];
        frames[1] = disabledFrames[1];
      } else {
        frames[0] = enabledFrames[0];
        frames[1] = enabledFrames[1];
      }
      event::Change eChange;
      onChange(eChange);
      fb->dirty = true;
      lastDisabled = disabled;
    }
    SvgSwitch::step();
  }
};
struct ComputerscareIsoThree : app::SvgSwitch {
  ComputerscareIsoThree() {
    addFrame(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/iso-3way-1.svg")));
    addFrame(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/iso-3way-2.svg")));
    addFrame(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/iso-3way-3.svg")));
  }
};
struct ThreeVerticalXSwitch : app::SvgSwitch {
  ThreeVerticalXSwitch() {
    addFrame(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/vertical-x-1.svg")));
    addFrame(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/vertical-x-2.svg")));
    addFrame(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/components/vertical-x-3.svg")));
    shadow->opacity = 0.f;
  }
};
struct ComputerscareDebugFour : app::SvgSwitch {
  ComputerscareDebugFour() {
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/debug-clock-selector-4way-template.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/debug-clock-selector-4way-template.svg")));

    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/debug-clock-selector-4way-template.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/debug-clock-selector-4way-template.svg")));
  }
};
struct ComputerscareMomentarySvgSwitch : app::SvgSwitch {
  void onButton(const event::Button& e) override {
    if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_RIGHT &&
        (e.mods & RACK_MOD_MASK) == 0) {
      e.consume(this);
      return;
    }
    app::SvgSwitch::onButton(e);
  }
};

struct ComputerscareResetButton : ComputerscareMomentarySvgSwitch {
  ComputerscareResetButton() {
    momentary = true;
    shadow->opacity = 0.f;
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-rst-text.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-rst-text-red.svg")));
  }
};
struct ComputerscareBlankButton : ComputerscareMomentarySvgSwitch {
  widget::SvgWidget* iconWidget = NULL;
  Vec iconUpPos = Vec(5.6f, 1.2f);
  Vec iconDownOffset = Vec(3.6f, 2.9f);
  bool iconPressed = false;

  ComputerscareBlankButton() {
    momentary = true;
    shadow->opacity = 0.f;
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-blank-button.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-blank-button-down.svg")));

    iconWidget = new widget::SvgWidget;
    iconWidget->box.pos = iconUpPos;
    fb->addChild(iconWidget);
  }

  void setIcon(std::shared_ptr<Svg> svg) {
    if (!iconWidget || iconWidget->svg == svg) {
      return;
    }

    iconWidget->setSvg(svg);
    updateIconPosition();
    fb->setDirty();
  }

  void setIconPressed(bool pressed) {
    if (iconPressed == pressed) {
      return;
    }

    iconPressed = pressed;
    updateIconPosition();
    fb->setDirty();
  }

  void updateIconPosition() {
    if (!iconWidget) {
      return;
    }

    iconWidget->box.pos =
        iconPressed ? iconUpPos.plus(iconDownOffset) : iconUpPos;
  }
};
struct ComputerscareNextButton : ComputerscareMomentarySvgSwitch {
  ComputerscareNextButton() {
    momentary = true;

    shadow->opacity = 0.f;
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-next-button.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-next-button-down.svg")));
  }
};
struct ComputerscareClearButton : ComputerscareMomentarySvgSwitch {
  ComputerscareClearButton() {
    momentary = true;

    shadow->opacity = 0.f;
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-CLEAR-BUTTON-UP.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-CLEAR-BUTTON-DOWN.svg")));
  }
};

struct ComputerscareClockButton : ComputerscareMomentarySvgSwitch {
  ComputerscareClockButton() {
    momentary = true;

    shadow->opacity = 0.f;
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-clk-btn-up.svg")));
    addFrame(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-clk-btn-pressed.svg")));
  }
};
struct ComputerscareGreenLight : app::ModuleLightWidget {
  ComputerscareGreenLight() { addBaseColor(COLOR_COMPUTERSCARE_GREEN); }
};

struct ComputerscareRedLight : app::ModuleLightWidget {
  ComputerscareRedLight() {
    bgColor = nvgRGBA(0x5a, 0x5a, 0x5a, 0x00);
    borderColor = nvgRGBA(0, 0, 0, 0x00);
    addBaseColor(COLOR_COMPUTERSCARE_RED);
  }
};
/*
struct ComputerscareYellowLight : ModuleLightWidget {
        ComputerscareYellowLight() {
                bgColor = nvgRGBA(0x5a, 0x5a, 0x5a, 0x00);
                borderColor = nvgRGBA(0, 0, 0, 0x00);
                addBaseColor(COLOR_COMPUTERSCARE_YELLOW);
        }
};
struct ComputerscareBlueLight : ModuleLightWidget {
        ComputerscareBlueLight() {
                bgColor = nvgRGBA(0x5a, 0x5a, 0x5a, 0x00);
                borderColor = nvgRGBA(0, 0, 0, 0x00);
                addBaseColor(COLOR_COMPUTERSCARE_BLUE);
        }
};




*/
template <typename BASE>
struct ComputerscareHugeLight : BASE {
  ComputerscareHugeLight() { this->box.size = mm2px(Vec(8.179, 8.179)); }
};

template <typename BASE>
struct ComputerscareMediumLight : BASE {
  ComputerscareMediumLight() { this->box.size = mm2px(Vec(6, 6)); }
};

template <typename BASE>
struct ComputerscareSmallLight : BASE {
  ComputerscareSmallLight() { this->box.size = mm2px(Vec(3, 3)); }
};

// Appearance only: choose independently of input/output signal direction.
// Outline variants add a second outer pentagon; regular variants use one
// border.
struct JackSmallPointingDown : ComputerscareSvgPort {
  JackSmallPointingDown() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/jack-small-pointing-down.svg")));
  }
};
struct JackLargeOutlinePointingDown : ComputerscareSvgPort {
  JackLargeOutlinePointingDown() {
    setSvg(APP->window->loadSvg(
        asset::plugin(pluginInstance,
                      "res/components/jack-large-outline-pointing-down.svg")));
  }
};

struct JackLargeOutlinePointingUp : ComputerscareSvgPort {
  JackLargeOutlinePointingUp() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/jack-large-outline-pointing-up.svg")));
    // background->wrap();
  }
};

struct JackSmallPointingUp : ComputerscareSvgPort {
  JackSmallPointingUp() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/jack-small-pointing-up.svg")));
    // background->wrap();
  }
};

struct JackLargePointingUp : ComputerscareSvgPort {
  JackLargePointingUp() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/jack-large-pointing-up.svg")));
    // background->wrap();
    // box.size = background->box.size;
  }
};

struct JackLargePointingDown : ComputerscareSvgPort {
  JackLargePointingDown() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/jack-large-pointing-down.svg")));
    // background->wrap();
    // box.size = background->box.size;
  }
};

// Knobs

struct ComputerscareRoundKnob : RoundKnob {
  float drawPadding = 4.f;

  void layoutSvg() {
    if (!sw || !sw->svg) return;
    math::Vec svgSize = sw->box.size;
    math::Vec pad(drawPadding, drawPadding);

    box.size = svgSize;
    fb->box.pos = pad.neg();
    fb->box.size = svgSize.plus(pad.mult(2.f));
    tw->box.size = fb->box.size;
    sw->box.pos = pad;

    bg->box.pos = pad;
    bg->box.size = svgSize;
    shadow->box.pos = pad.plus(math::Vec(0.f, svgSize.y * 0.10f));
    shadow->box.size = svgSize;

    fb->setDirty();
  }

  void setSvg(std::shared_ptr<window::Svg> svg) {
    if (svg == sw->svg) return;

    sw->setSvg(svg);
    layoutSvg();
  }

  void onChange(const ChangeEvent& e) override {
    float angle = 0.f;
    engine::ParamQuantity* pq = getParamQuantity();
    if (pq) {
      float value = pq->getValue();
      if (!pq->isBounded()) {
        angle = value * (2.f * (float)M_PI);
      } else if (pq->getRange() == 0.f) {
        angle = (minAngle + maxAngle) * 0.5f;
      } else {
        angle = math::rescale(value, pq->getMinValue(), pq->getMaxValue(),
                              minAngle, maxAngle);
      }
      angle = std::fmod(angle, 2.f * (float)M_PI);
    }

    tw->identity();
    math::Vec center = sw->box.getCenter();
    tw->translate(center);
    tw->rotate(angle);
    tw->translate(center.neg());
    fb->setDirty();

    Knob::onChange(e);
  }
};

struct LrgKnob : ComputerscareRoundKnob {
  LrgKnob() {
    snap = true;
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-big-knob-effed.svg")));
  }
};

struct MediumSnapKnob : ComputerscareRoundKnob {
  MediumSnapKnob() {
    snap = true;
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-medium-knob-effed.svg")));
  }
};
struct MediumDotSnapKnob : ComputerscareRoundKnob {
  MediumDotSnapKnob() {
    shadow->opacity = 0.f;
    snap = true;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/computerscare-medium-knob-dot-indicator.svg")));
  }
};

struct SmoothKnob : ComputerscareRoundKnob {
  SmoothKnob() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-medium-knob-effed.svg")));
  }
};
struct SmoothKnobNoRandom : ComputerscareRoundKnob {
  SmoothKnobNoRandom() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-medium-knob-effed.svg")));
  }
};
struct SmallKnob : ComputerscareRoundKnob {
  SmallKnob() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-small-knob-effed.svg")));
  }
};

struct SmallDotSnapKnob : ComputerscareRoundKnob {
  SmallDotSnapKnob() {
    snap = true;
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/computerscare-small-knob-dot-indicator.svg")));
  }
  void draw(const DrawArgs& args) override {
    auto* q = getParamQuantity();
    if (q && q->isBounded() && q->getRange() >= 1) {
      // Keep dense integer ranges legible: small selectors get a tick for
      // every state, larger ranges get evenly spaced major divisions.
      int ticks = int(std::min(16.f, q->getRange())) + 1;
      nvgBeginPath(args.vg);
      Vec center = box.size * .5f;
      for (int i = 0; i < ticks; ++i) {
        float step = std::round(i * (q->getRange() / (ticks - 1)));
        float angle = minAngle + (maxAngle - minAngle) * step / q->getRange();
        Vec direction(std::sin(angle), -std::cos(angle));
        Vec inner = center + direction * (box.size.x * .5f + .7f);
        Vec outer = inner + direction * 1.7f;
        nvgMoveTo(args.vg, inner.x, inner.y);
        nvgLineTo(args.vg, outer.x, outer.y);
      }
      nvgStrokeWidth(args.vg, .7f);
      nvgStrokeColor(args.vg, nvgRGB(42, 67, 60));
      nvgStroke(args.vg);
    }
    ComputerscareRoundKnob::draw(args);
  }
};

struct DarkSmallKnob : ComputerscareRoundKnob {
  DarkSmallKnob() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance,
        "res/components/computerscare-small-knob-effed-dark.svg")));
  }
};

struct ScrambleKnob : ComputerscareRoundKnob {
  ScrambleKnob() {
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-scramble-knob.svg")));
  }
};
struct ScrambleKnobNoRandom : ComputerscareRoundKnob {
  ScrambleKnobNoRandom() {
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-scramble-knob.svg")));
  }
};

struct ScrambleSnapKnob : ComputerscareRoundKnob {
  ScrambleSnapKnob() {
    snap = true;
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-scramble-knob.svg")));
  }
};
struct ScrambleSnapKnobNoRandom : ComputerscareRoundKnob {
  ScrambleSnapKnobNoRandom() {
    snap = true;
    shadow->opacity = 0.f;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-scramble-knob.svg")));
  }
};

struct SmallSnapKnob : ComputerscareRoundKnob {
  SmallSnapKnob() {
    snap = true;
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-small-knob-effed.svg")));
    shadow->box.size = math::Vec(0, 0);
    shadow->opacity = 0.f;
  }
};
struct BigSmoothKnob : ComputerscareRoundKnob {
  BigSmoothKnob() {
    setSvg(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/computerscare-big-knob-effed.svg")));
  }
};
struct ComputerscareDotKnob : SmallKnob {
  ComputerscareDotKnob() {}
};

struct ComputerscareTextField : ui::TextField {
  std::string fontPath = "res/fonts/ShareTechMono-Regular.ttf";
  math::Vec textOffset;
  NVGcolor color = COLOR_COMPUTERSCARE_LIGHT_GREEN;
  int fontSize = 16;
  bool inError = false;
  int textColorState = 0;
  bool dimWithRoom = false;

  ComputerscareTextField() {
    color = nvgRGB(0xff, 0xd7, 0x14);
    textOffset = math::Vec(1, 2);
  }

  void draw(const DrawArgs& args) override {
    nvgScissor(args.vg, RECT_ARGS(args.clipBox));

    // Background
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 5.0);
    if (inError) {
      nvgFillColor(args.vg, COLOR_COMPUTERSCARE_PINK);
    } else {
      nvgFillColor(args.vg, nvgRGB(0x00, 0x00, 0x00));
    }
    nvgFill(args.vg);

    if (dimWithRoom) {
      drawText(args);
    }
  }
  void drawLayer(const BGPanel::DrawArgs& args, int layer) override {
    if (layer == 1 && !dimWithRoom) {
      drawText(args);
    }
    Widget::drawLayer(args, layer);
  }
  void drawText(const BGPanel::DrawArgs& args) {
    std::shared_ptr<Font> font = getFont();
    if (font) {
      // Text
      nvgFontFaceId(args.vg, font->handle);
      bndSetFont(font->handle);

      NVGcolor highlightColor = color;
      highlightColor.a = 0.5;
      int begin = std::min(cursor, selection);
      int end = (this == APP->event->selectedWidget)
                    ? std::max(cursor, selection)
                    : -1;
      bndIconLabelCaret(args.vg, textOffset.x, textOffset.y,
                        box.size.x - 2 * textOffset.x,
                        box.size.y - 2 * textOffset.y, -1, color, fontSize,
                        text.c_str(), highlightColor, begin, end);

      bndSetFont(APP->window->uiFont->handle);
      nvgResetScissor(args.vg);
    }
  }
  int getTextPosition(Vec mousePos) override {
    std::shared_ptr<Font> font = getFont();
    if (font) {
      bndSetFont(font->handle);
      int textPos = bndIconLabelTextPosition(
          APP->window->vg, textOffset.x, textOffset.y,
          box.size.x - 2 * textOffset.x, box.size.y - 2 * textOffset.y, -1,
          fontSize, text.c_str(), mousePos.x, mousePos.y);
      bndSetFont(APP->window->uiFont->handle);
      return textPos;
    } else {
      return bndTextFieldTextPosition(APP->window->vg, 0.0, 0.0, box.size.x,
                                      box.size.y, -1, text.c_str(), mousePos.x,
                                      mousePos.y);
    }
  }
  std::shared_ptr<Font> getFont() {
    return APP->window->loadFont(asset::system(fontPath));
  }
};
////////////////////////////////////
struct SmallLetterDisplay : Widget {
  std::string value;
  std::string fontPath;
  int fontSize = 19;
  std::string defaultFontPath = "res/fonts/Oswald-Regular.ttf";
  NVGcolor baseColor = COLOR_COMPUTERSCARE_TRANSPARENT;
  NVGcolor textColor = nvgRGB(0x10, 0x10, 0x00);
  Vec textOffset = Vec(0, 0);

  float letterSpacing = 2.5;
  int textAlign = 1;
  bool active = false;
  bool blink = false;
  bool doubleblink = false;
  float breakRowWidth = 80.f;

  Rect backgroundBounds() const {
    return Rect(Vec(1, -1), box.size.minus(Vec(3, 3)));
  }
  SmallLetterDisplay() {
    value = "";
    fontPath = asset::plugin(pluginInstance, defaultFontPath);
  };
  SmallLetterDisplay(std::string providedFontPath) {
    value = "";
    fontPath = asset::plugin(pluginInstance, providedFontPath);
  };

  void draw(const DrawArgs& ctx) override {
    // Background
    std::shared_ptr<Font> font = getFont();
    NVGcolor backgroundColor = COLOR_COMPUTERSCARE_RED;
    NVGcolor doubleblinkColor = COLOR_COMPUTERSCARE_YELLOW;

    nvgBeginPath(ctx.vg);
    const auto bounds = backgroundBounds();
    nvgRoundedRect(ctx.vg, bounds.pos.x, bounds.pos.y, bounds.size.x,
                   bounds.size.y, 4.f);
    if (doubleblink) {
      nvgFillColor(ctx.vg, doubleblinkColor);
    } else {
      if (blink) {
        nvgFillColor(ctx.vg, backgroundColor);
      } else {
        nvgFillColor(ctx.vg, baseColor);
      }
    }
    nvgFill(ctx.vg);

    // text

    if (font) {
      nvgFontFaceId(ctx.vg, font->handle);
      nvgFontSize(ctx.vg, fontSize);

      nvgTextLetterSpacing(ctx.vg, letterSpacing);
      nvgTextLineHeight(ctx.vg, 0.7);
      nvgTextAlign(ctx.vg, textAlign);

      Vec textPos = Vec(6.0f, 12.0f).plus(textOffset);
      NVGcolor color =
          (!blink || doubleblink) ? textColor : COLOR_COMPUTERSCARE_YELLOW;
      nvgFillColor(ctx.vg, color);
      nvgTextBox(ctx.vg, textPos.x, textPos.y, breakRowWidth, value.c_str(),
                 NULL);
    }
  }

  std::shared_ptr<Font> getFont() { return APP->window->loadFont(fontPath); }
};

struct StepResetButton : app::Switch {
  StepResetButton() { momentary = true; }
  void draw(const DrawArgs& args) override {
    auto* quantity = getParamQuantity();
    if (!quantity || quantity->getValue() <= 0.f) return;
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 4.f);
    nvgFillColor(args.vg, nvgRGBA(0, 98, 141, 112));
    nvgFill(args.vg);
  }
};

template <typename M>
struct FormulaStepDisplay : SmallLetterDisplay {
  M* module = nullptr;
  int index;
  explicit FormulaStepDisplay(int row) : index(row) {
    box.size = Vec(60, 30);
    baseColor = COLOR_COMPUTERSCARE_LIGHT_GREEN;
  }
  StepResetButton* createResetButton() {
    const Rect bounds = backgroundBounds();
    auto* button = createParam<StepResetButton>(
        box.pos.plus(bounds.pos), module, M::INDIVIDUAL_RESET_PARAM + index);
    button->box.size = bounds.size;
    return button;
  }
  void draw(const DrawArgs& args) override {
    if (module) {
      value = module->getDisplayString(index);
      blink = module->shouldChange[index];
      doubleblink = module->changeImminent[index];
    }
    SmallLetterDisplay::draw(args);
  }
};

#include "ComputerscarePolyModule.hpp"
#include "MenuParams.hpp"
#include "drawFunctions.hpp"
#include "pointFunctions.hpp"

extern Model* modelComputerscarePhlooper;

extern Model* modelComputerscareBeekapoo;
