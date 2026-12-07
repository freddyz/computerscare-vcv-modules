#pragma once

#include "../ImagePathHelpers.hpp"
#include "PortaloofBackdropWidget.hpp"
#include "PortaloofMouseControl.hpp"

// ─── Widget ──────────────────────────────────────────────────────────────────

static const float CONTROLS_WIDTH = 11 * RACK_GRID_WIDTH;  // 165 px / 11 HP
static const float DISPLAY_X = CONTROLS_WIDTH - RACK_GRID_WIDTH;  // 10 HP

struct PortaloofKaleidModeKnob : MediumDotSnapKnob {
  static constexpr float PAD = 6.f;
  std::shared_ptr<Font> font;

  PortaloofKaleidModeKnob() {
    if (!sw || !sw->svg) return;
    math::Vec svgSize = sw->box.size;
    math::Vec pad(PAD, PAD);
    box.size = svgSize.plus(pad.mult(2.f));
    fb->box.pos = math::Vec();
    fb->box.size = box.size;
    tw->box.size = box.size;
    sw->box.pos = pad;
    bg->box.pos = pad;
    bg->box.size = svgSize;
    shadow->box.pos = pad.plus(math::Vec(0.f, svgSize.y * 0.10f));
    shadow->box.size = svgSize;
    fb->setDirty();
  }

  void draw(const DrawArgs& args) override {
    MediumDotSnapKnob::draw(args);

    engine::ParamQuantity* pq = getParamQuantity();
    if (!pq) return;
    int mode = (int)std::lround(pq->getValue());

    std::string label = mode == 0 ? "off"
                                  : (mode > 0 ? string::f("p%d", mode)
                                              : string::f("c%d", -mode));
    if (!font) {
      font = APP->window->loadFont(
          asset::plugin(pluginInstance, "res/fonts/Oswald-Regular.ttf"));
    }
    if (!font) return;

    nvgSave(args.vg);
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 18.f);
    nvgTextLetterSpacing(args.vg, 0.f);
    nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, nvgRGB(0xff, 0xfb, 0xf2));
    float bounds[4] = {};
    nvgTextBounds(args.vg, 0.f, 0.f, label.c_str(), nullptr, bounds);
    float labelW = bounds[2] - bounds[0];
    float maxW = box.size.x - 11.f;
    float scaleX = labelW > maxW && labelW > 0.f ? maxW / labelW : 1.f;
    float cx = box.size.x * 0.5f;
    float cy = box.size.y * 0.50f;
    nvgTranslate(args.vg, cx, cy);
    nvgScale(args.vg, scaleX, 1.f);
    nvgText(args.vg, 0.f, 0.f, label.c_str(), nullptr);
    nvgRestore(args.vg);
  }
};

struct PortaloofPanelWidget : widget::Widget {
  std::shared_ptr<window::Svg> fullSvg;
  std::shared_ptr<window::Svg> minimizedSvg;
  bool minimized = false;

  void draw(const DrawArgs& args) override {
    std::shared_ptr<window::Svg> svg = minimized ? minimizedSvg : fullSvg;
    if (!svg || !svg->handle) return;
    float svgW = svg->handle->width;
    float svgH = svg->handle->height;
    if (svgW <= 0 || svgH <= 0) return;
    float drawW = minimized ? RACK_GRID_WIDTH : CONTROLS_WIDTH;
    nvgSave(args.vg);
    nvgScissor(args.vg, 0.f, 0.f, drawW, RACK_GRID_HEIGHT);
    nvgScale(args.vg, drawW / svgW, RACK_GRID_HEIGHT / svgH);
    window::svgDraw(args.vg, svg->handle);
    nvgRestore(args.vg);
  }
};

static std::string pickRandomDocImage() {
  std::string dir = asset::plugin(pluginInstance, "doc/images");
  DIR* dp = opendir(dir.c_str());
  if (!dp) return "";
  std::vector<std::string> paths;
  struct dirent* entry;
  while ((entry = readdir(dp)) != nullptr) {
    std::string name = entry->d_name;
    std::string path = dir + "/" + name;
    if (computerscareIsSupportedImagePath(path)) paths.push_back(path);
  }
  closedir(dp);
  if (paths.empty()) return "";
  return paths[random::u32() % paths.size()];
}

struct PortaloofRectSelectionOverlay : widget::OpaqueWidget {
  enum Mode { RACK_RECT, SCREEN_RECT };

  ComputerscarePortaloof* module = nullptr;
  Mode mode = SCREEN_RECT;
  int sourceIndex = 0;
  bool selecting = false;
  math::Vec start;
  math::Vec end;

  PortaloofRectSelectionOverlay() {
    if (APP && APP->scene) box.size = APP->scene->box.size;
  }

  void step() override {
    if (APP && APP->scene) box.size = APP->scene->box.size;
    OpaqueWidget::step();
  }

  void draw(const DrawArgs& args) override {
    if (!selecting) return;
    math::Rect r = math::Rect::fromCorners(start, end);
    if (r.size.x <= 0.f || r.size.y <= 0.f) return;
    nvgBeginPath(args.vg);
    nvgRect(args.vg, RECT_ARGS(r));
    nvgFillColor(args.vg, nvgRGBAf(1.f, 0.f, 0.f, 0.18f));
    nvgFill(args.vg);
    nvgStrokeWidth(args.vg, 2.f);
    nvgStrokeColor(args.vg, nvgRGBAf(1.f, 0.f, 0.f, 0.7f));
    nvgStroke(args.vg);
  }

  void onButton(const ButtonEvent& e) override {
    if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
      start = e.pos;
      end = e.pos;
      selecting = true;
      e.consume(this);
      return;
    }
    if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
      requestDelete();
      e.consume(this);
      return;
    }
    OpaqueWidget::onButton(e);
  }

  void onDragMove(const DragMoveEvent& e) override {
    if (selecting) end = end.plus(e.mouseDelta);
  }

  void onDragEnd(const DragEndEvent& e) override {
    if (!selecting || !module) {
      requestDelete();
      return;
    }
    selecting = false;
    math::Rect sceneRect = math::Rect::fromCorners(start, end);
    if (sceneRect.size.x > 2.f && sceneRect.size.y > 2.f) {
      if (mode == RACK_RECT)
        module->setSourceRackRect(sourceIndex, sceneRectToRackRect(sceneRect));
      else
        module->setSourceScreenRect(sourceIndex, sceneRect);
    }
    requestDelete();
  }

  static math::Rect sceneRectToRackRect(math::Rect sceneRect) {
    if (!APP || !APP->scene || !APP->scene->rack) return math::Rect();
    float z = APP->scene->rack->getAbsoluteZoom();
    if (z <= 0.f) return math::Rect();
    math::Vec rackOrigin = APP->scene->rack->getAbsoluteOffset(math::Vec());
    return math::Rect(sceneRect.pos.minus(rackOrigin).div(z),
                      sceneRect.size.div(z));
  }
};

struct ComputerscarePortaloofWidget : ModuleWidget {
  struct HiddenPortPlacement {
    PortWidget* port = nullptr;
    Vec visiblePos;
    std::shared_ptr<window::Svg> visibleSvg;
  };

  BGPanel* bgPanel;
  PortaloofPanelWidget* panelWidget = nullptr;
  ComputerscareResizeHandle* rightHandle;
  ScreenCapture screenCap;
  ColorTransformFBO colorFBOs[2];
  SourceBlendFBO sourceBlendFBO;
  PortaloofLayerFBO sourceLayerFBOs[2];
  PortaloofTextureCopyFBO frozenSourceFBOs[2];
  FlowerKaleidFBO flowerKaleidFBOs[2];
  ClassicKaleidFBO classicKaleidFBOs[2];
  PortaloofRackModuleSource rackSources[2];
  PortaloofRectSource rectSources[2];
  PortaloofBackdropWidget* backdropWidget = nullptr;
  std::shared_ptr<window::Svg> panelSvg;
  std::shared_ptr<window::Svg> minimizedPanelSvg;
  std::shared_ptr<window::Svg> tinyJackSvg;
  std::shared_ptr<window::Svg> headerSvg;
  std::vector<HiddenPortPlacement> hiddenPortPlacements;
  bool portsInHiddenLayout = false;
  bool hiddenUiApplied = false;
  bool lastHideUiForSizing = false;

  // Triggered mode cache holding the last rendered frame's parameters.
  bool cachedRowEnabled[2][10] = {};
  float cachedRowValue[2][10] = {};
  bool hasValidCache = false;
  bool hasFrozenSourceCache = false;
  bool frozenSourceValid[2] = {};

  // Loaded image injection
  std::string lastImagePath[2];
  int loadedNvgImg[2] = {-1, -1};
  GLuint loadedTexId[2] = {0, 0};
  SmallLetterDisplay* mixLeftLabel = nullptr;
  SmallLetterDisplay* mixRightLabel = nullptr;
  PortaloofMouseControl mouseControl;

  // Browser preview fake module
  ComputerscarePortaloof* browserModule = nullptr;

  void releaseTransientFramebuffers() {
    for (PortaloofLayerFBO& sourceLayerFBO : sourceLayerFBOs) {
      sourceLayerFBO.release();
    }
  }

  void onRemove(const RemoveEvent& e) override {
    if (APP && APP->window) {
      releaseTransientFramebuffers();
    }
    ModuleWidget::onRemove(e);
  }

  ~ComputerscarePortaloofWidget() {
    if (backdropWidget) {
      if (APP->scene && APP->scene->rack)
        APP->scene->rack->removeChild(backdropWidget);
      delete backdropWidget;
    }
    delete browserModule;
  }

  ComputerscarePortaloofWidget(ComputerscarePortaloof* module) {
    setModule(module);
    float initialWidth = module ? module->width : 20 * RACK_GRID_WIDTH;
    box.size = Vec(initialWidth, RACK_GRID_HEIGHT);

    bgPanel = new BGPanel(nvgRGB(0x14, 0x14, 0x14));
    bgPanel->box.pos = Vec(DISPLAY_X, 0);
    bgPanel->box.size = Vec(box.size.x - DISPLAY_X, box.size.y);
    addChild(bgPanel);

    panelSvg = APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscarePortaloofPanel.svg"));
    minimizedPanelSvg = APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscarePortaloofMinimized.svg"));
    tinyJackSvg = APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/components/jack-small-pointing-up.svg"));
    {
      auto* svgBg = new PortaloofPanelWidget();
      svgBg->fullSvg = panelSvg;
      svgBg->minimizedSvg = minimizedPanelSvg;
      svgBg->box.pos = Vec(0, 0);
      svgBg->box.size = Vec(box.size.x, RACK_GRID_HEIGHT);
      panelWidget = svgBg;
      setPanel(svgBg);
    }

    // ── Resize handles go below parameter controls in z-order.
    // ────
    rightHandle = new ComputerscareResizeHandle();
    rightHandle->right = true;
    rightHandle->minWidth = CONTROLS_WIDTH;
    rightHandle->box.pos.x = box.size.x - rightHandle->box.size.x;
    addChild(rightHandle);

    // ── Global mode controls
    // ────────────────────────────────────────────────── Both jacks share the
    // same Y (aligned). Button is positioned relative to its jack.
    const float HDR_JACK_Y = 41.f;
    const float HDR_BTN_DX = -24.f;  // button x = jack x + this
    const float HDR_BTN_DY = -2.f;   // button y = jack y + this

    const float CONT_JACK_X = 52.f;
    const float MIX_JACK_X = 118.f;
    const float MIX_INPUT_JACK_Y = HDR_JACK_Y;

    auto addHdrLabel = [&](float x, const char* text) {
      SmallLetterDisplay* lbl = new SmallLetterDisplay();
      lbl->box.pos = Vec(x, HDR_JACK_Y - 11.f);  // above jack
      lbl->box.size = Vec(50.f, 14.f);
      lbl->fontSize = 12;
      lbl->value = text;
      lbl->textColor = nvgRGBf(0.1f, 0.1f, 0.1f);
      lbl->baseColor = COLOR_COMPUTERSCARE_TRANSPARENT;
      lbl->breakRowWidth = 50.f;
      addChild(lbl);
    };

    addHdrLabel(CONT_JACK_X + HDR_BTN_DX - 8.f, "FREEZE");
    addParam(createParam<SmallIsoButton>(
        Vec(CONT_JACK_X + HDR_BTN_DX, HDR_JACK_Y + HDR_BTN_DY), module,
        ComputerscarePortaloof::FREEZE_TOGGLE));
    trackInputPort(createInput<JackLargePointingDown>(
        Vec(CONT_JACK_X, HDR_JACK_Y), module,
        ComputerscarePortaloof::FREEZE_GATE_INPUT));

    addHdrLabel(MIX_JACK_X + HDR_BTN_DX - 4.f, "MIX");
    addParam(createParam<DarkSmallKnob>(
        Vec(MIX_JACK_X + HDR_BTN_DX - 3.f, HDR_JACK_Y + HDR_BTN_DY + 7.f),
        module, ComputerscarePortaloof::INPUT_SOURCE_MIX));
    trackInputPort(createInput<JackLargePointingDown>(
        Vec(MIX_JACK_X, MIX_INPUT_JACK_Y), module,
        ComputerscarePortaloof::INPUT_SOURCE_MIX_INPUT));
    {
      mixLeftLabel = new SmallLetterDisplay();
      mixLeftLabel->box.pos =
          Vec(MIX_JACK_X + HDR_BTN_DX - 19.f, HDR_JACK_Y + 17.f);
      mixLeftLabel->box.size = Vec(34.f, 14.f);
      mixLeftLabel->fontSize = 10;
      mixLeftLabel->letterSpacing = 1.5f;
      mixLeftLabel->value = "Rack";
      mixLeftLabel->textColor = nvgRGBf(0.1f, 0.1f, 0.1f);
      mixLeftLabel->baseColor = COLOR_COMPUTERSCARE_TRANSPARENT;
      mixLeftLabel->breakRowWidth = 34.f;
      addChild(mixLeftLabel);

      mixRightLabel = new SmallLetterDisplay();
      mixRightLabel->box.pos =
          Vec(MIX_JACK_X + HDR_BTN_DX + 4.f, HDR_JACK_Y + 17.f);
      mixRightLabel->box.size = Vec(44.f, 14.f);
      mixRightLabel->fontSize = 10;
      mixRightLabel->letterSpacing = 1.5f;
      mixRightLabel->value = "img2";
      mixRightLabel->textColor = nvgRGBf(0.1f, 0.1f, 0.1f);
      mixRightLabel->baseColor = COLOR_COMPUTERSCARE_TRANSPARENT;
      mixRightLabel->breakRowWidth = 44.f;
      addChild(mixRightLabel);
    }

    // ── 10 effect rows (7 geometry + 3 color) ────────────────────────────────
    // Shifted down 16px from original to accommodate header controls.
    const int N = 10;
    float rowY[N] = {90.f,  123.f, 156.f, 189.f, 222.f,
                     255.f, 288.f, 321.f, 354.f, 354.f};
    const char* rowLabels[N] = {"SCALE", "SCL X", "SCL Y", "ROT",  "KALI",
                                "TRN X", "TRN Y", "HUE",   "FOLD", "WARP"};
    int toggleIds[N] = {
        ComputerscarePortaloof::SCALE_TOGGLE,
        ComputerscarePortaloof::SCALE_X_TOGGLE,
        ComputerscarePortaloof::SCALE_Y_TOGGLE,
        ComputerscarePortaloof::ROT_TOGGLE,
        ComputerscarePortaloof::KALEIDO_TOGGLE,
        ComputerscarePortaloof::TRANS_X_TOGGLE,
        ComputerscarePortaloof::TRANS_Y_TOGGLE,
        ComputerscarePortaloof::HUE_TOGGLE,
        ComputerscarePortaloof::INVERT_TOGGLE,
        ComputerscarePortaloof::CURVES_TOGGLE,
    };
    int knobIds[N] = {
        ComputerscarePortaloof::SCALE_KNOB,
        ComputerscarePortaloof::SCALE_X_KNOB,
        ComputerscarePortaloof::SCALE_Y_KNOB,
        ComputerscarePortaloof::ROT_KNOB,
        ComputerscarePortaloof::KALEIDO_KNOB,
        ComputerscarePortaloof::TRANS_X_KNOB,
        ComputerscarePortaloof::TRANS_Y_KNOB,
        ComputerscarePortaloof::HUE_KNOB,
        ComputerscarePortaloof::INVERT_KNOB,
        ComputerscarePortaloof::CURVES_KNOB,
    };
    int attenIds[N] = {
        ComputerscarePortaloof::SCALE_ATTEN,
        ComputerscarePortaloof::SCALE_X_ATTEN,
        ComputerscarePortaloof::SCALE_Y_ATTEN,
        ComputerscarePortaloof::ROT_ATTEN,
        ComputerscarePortaloof::KALEIDO_ATTEN,
        ComputerscarePortaloof::TRANS_X_ATTEN,
        ComputerscarePortaloof::TRANS_Y_ATTEN,
        ComputerscarePortaloof::HUE_ATTEN,
        ComputerscarePortaloof::INVERT_ATTEN,
        ComputerscarePortaloof::CURVES_ATTEN,
    };
    int gateInputIds[N] = {
        ComputerscarePortaloof::SCALE_GATE_INPUT,
        ComputerscarePortaloof::SCALE_X_GATE_INPUT,
        ComputerscarePortaloof::SCALE_Y_GATE_INPUT,
        ComputerscarePortaloof::ROT_GATE_INPUT,
        ComputerscarePortaloof::KALEIDO_GATE_INPUT,
        ComputerscarePortaloof::TRANS_X_GATE_INPUT,
        ComputerscarePortaloof::TRANS_Y_GATE_INPUT,
        ComputerscarePortaloof::HUE_GATE_INPUT,
        ComputerscarePortaloof::INVERT_GATE_INPUT,
        ComputerscarePortaloof::CURVES_GATE_INPUT,
    };
    int cvInputIds[N] = {
        ComputerscarePortaloof::SCALE_CV_INPUT,
        ComputerscarePortaloof::SCALE_X_CV_INPUT,
        ComputerscarePortaloof::SCALE_Y_CV_INPUT,
        ComputerscarePortaloof::ROT_CV_INPUT,
        ComputerscarePortaloof::KALEIDO_CV_INPUT,
        ComputerscarePortaloof::TRANS_X_CV_INPUT,
        ComputerscarePortaloof::TRANS_Y_CV_INPUT,
        ComputerscarePortaloof::HUE_CV_INPUT,
        ComputerscarePortaloof::INVERT_CV_INPUT,
        ComputerscarePortaloof::CURVES_CV_INPUT,
    };

    for (int i = 0; i < N; i++) {
      if (i == 8) continue;  // FOLD row moved to right-click menu

      float y = rowY[i];

      SmallLetterDisplay* lbl = new SmallLetterDisplay();
      lbl->box.pos = Vec(0.f, y - 22.f);
      lbl->box.size = Vec(165.f, 14.f);
      lbl->fontSize = 12;
      lbl->value = rowLabels[i];
      lbl->textColor = nvgRGBf(0.1f, 0.1f, 0.1f);
      lbl->baseColor = COLOR_COMPUTERSCARE_TRANSPARENT;
      lbl->breakRowWidth = 165.f;
      addChild(lbl);

      addParam(createParam<SmallIsoButton>(Vec(2.f, y - 14.f), module,
                                           toggleIds[i]));
      trackInputPort(createInput<JackLargeOutlinePointingUp>(
          Vec(30.f, y - 17.f), module, gateInputIds[i]));
      trackInputPort(createInput<JackLargePointingDown>(Vec(68.f, y - 14.f),
                                                        module, cvInputIds[i]));
      addParam(createParam<SmallKnob>(Vec(98.f, y - 9.f), module, attenIds[i]));
      if (knobIds[i] == ComputerscarePortaloof::KALEIDO_KNOB) {
        addParam(createParam<PortaloofKaleidModeKnob>(
            Vec(120.f - PortaloofKaleidModeKnob::PAD,
                y - 13.f - PortaloofKaleidModeKnob::PAD),
            module, knobIds[i]));
      } else {
        addParam(
            createParam<SmoothKnob>(Vec(120.f, y - 13.f), module, knobIds[i]));
      }
    }

    headerSvg = APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscarePortaloofHeader.svg"));
  }

  void trackInputPort(PortWidget* port) {
    addInput(port);
    HiddenPortPlacement placement;
    placement.port = port;
    placement.visiblePos = port->box.pos;
    auto* svgPort = dynamic_cast<ComputerscareSvgPort*>(port);
    if (svgPort && svgPort->sw) placement.visibleSvg = svgPort->sw->svg;
    hiddenPortPlacements.push_back(placement);
  }

  bool isHiddenPort(Widget* child) {
    for (HiddenPortPlacement& p : hiddenPortPlacements) {
      if (p.port == child) return true;
    }
    return false;
  }

  void updateHiddenPortLayout(bool hideUi) {
    if (portsInHiddenLayout == hideUi) return;

    const float hiddenJackStartY = 24.f;
    const float hiddenJackSpacing = 17.f;
    for (size_t i = 0; i < hiddenPortPlacements.size(); i++) {
      HiddenPortPlacement& p = hiddenPortPlacements[i];
      if (!p.port) continue;
      auto* svgPort = dynamic_cast<ComputerscareSvgPort*>(p.port);

      if (hideUi) {
        if (svgPort && tinyJackSvg) svgPort->setSvg(tinyJackSvg);
        if (svgPort) svgPort->setSvgScale(0.90f);
        float x = (RACK_GRID_WIDTH - p.port->box.size.x) * 0.5f;
        p.port->box.pos = Vec(x, hiddenJackStartY + i * hiddenJackSpacing);
      } else {
        if (svgPort) svgPort->setSvgScale(1.f);
        if (svgPort && p.visibleSvg) svgPort->setSvg(p.visibleSvg);
        p.port->box.pos = p.visiblePos;
      }
    }

    portsInHiddenLayout = hideUi;
  }

  void updateHiddenUiVisibility(bool hideUi) {
    if (hiddenUiApplied == hideUi) return;

    for (Widget* child : children) {
      child->setVisible(!hideUi || child == panelWidget ||
                        child == rightHandle || isHiddenPort(child));
    }

    hiddenUiApplied = hideUi;
  }

  void drawPartialModuleShadow(const DrawArgs& args, float shadowWidth) {
    if (shadowWidth <= 1.f) return;

    nvgBeginPath(args.vg);
    float r = 20.f;
    float c = 20.f;
    math::Rect shadowBox =
        math::Rect(0.f, 0.f, shadowWidth, box.size.y).grow(Vec(10.f, -30.f));
    math::Rect shadowOutsideBox = shadowBox.grow(Vec(r, r));
    nvgRect(args.vg, RECT_ARGS(shadowOutsideBox));
    NVGcolor shadowColor = nvgRGBAf(0.f, 0.f, 0.f, 0.2f);
    NVGcolor transparentColor = nvgRGBAf(0.f, 0.f, 0.f, 0.f);
    nvgFillPaint(args.vg, nvgBoxGradient(args.vg, RECT_ARGS(shadowBox), c, r,
                                         shadowColor, transparentColor));
    nvgFill(args.vg);
  }

  void drawPanelSvg(const DrawArgs& args, bool minimized, bool applyRoomTint) {
    std::shared_ptr<window::Svg> svg = minimized ? minimizedPanelSvg : panelSvg;
    if (!svg || !svg->handle) return;
    float svgW = svg->handle->width;
    float svgH = svg->handle->height;
    if (svgW <= 0.f || svgH <= 0.f) return;

    float drawW = minimized ? RACK_GRID_WIDTH : CONTROLS_WIDTH;
    nvgSave(args.vg);
    if (applyRoomTint) {
      float b = math::clamp(rack::settings::rackBrightness, 0.f, 1.f);
      nvgGlobalTint(args.vg, nvgRGBAf(b, b, b, 1.f));
    }
    nvgScale(args.vg, drawW / svgW, RACK_GRID_HEIGHT / svgH);
    window::svgDraw(args.vg, svg->handle);
    nvgRestore(args.vg);
  }

  void drawNormalControlsAbovePanel(const DrawArgs& args) {
    for (Widget* child : children) {
      if (!child->isVisible()) continue;
      if (child == panelWidget || child == bgPanel) continue;
      if (!args.clipBox.intersects(child->box)) continue;
      drawChild(child, args, 0);
    }
  }

  void drawPanelAndControlsOverlay(const DrawArgs& args, bool minimized) {
    nvgSave(args.vg);
    float b = math::clamp(rack::settings::rackBrightness, 0.f, 1.f);
    nvgGlobalTint(args.vg, nvgRGBAf(b, b, b, 1.f));
    drawPanelSvg(args, minimized, false);
    drawNormalControlsAbovePanel(args);
    nvgRestore(args.vg);
  }

  float getHiddenWidth(ComputerscarePortaloof* m) const {
    float fullWidth = m ? m->width : box.size.x;
    return std::max(fullWidth - DISPLAY_X + RACK_GRID_WIDTH, RACK_GRID_WIDTH);
  }

  void drawBrowserPreview(const DrawArgs& args) {
    // Create the fake module once with random params + a random doc image
    if (!browserModule) {
      browserModule = new ComputerscarePortaloof();
      browserModule->clearSource(0);
      browserModule->setSourceImage(1, pickRandomDocImage());
      browserModule->inputSourceMix = 1.f;
      browserModule->params[ComputerscarePortaloof::INPUT_SOURCE_MIX].setValue(
          1.f);

      for (int i = 0; i < ROW_COUNT; i++) {
        browserModule->rowEnabled[i] = false;
        browserModule->rowValue[i] = 0.f;
      }

      browserModule->rowEnabled[ROW_SCALE] = true;
      browserModule->rowValue[ROW_SCALE] = 0.9f + random::uniform() * 0.7f;

      // kali always on with mode >= 2
      browserModule->rowEnabled[ROW_KALEIDO] = true;
      browserModule->rowValue[ROW_KALEIDO] =
          random::uniform() > 0.5f ? 2.f + (int)(random::uniform() * 4.f)
                                   : -(2.f + (int)(random::uniform() * 4.f));

      // rotation always on with a meaningful angle
      browserModule->rowEnabled[ROW_ROT] = true;
      browserModule->rowValue[ROW_ROT] = -160.f + random::uniform() * 320.f;

      browserModule->rowEnabled[ROW_TRANS_X] = random::uniform() > 0.35f;
      browserModule->rowValue[ROW_TRANS_X] = -0.35f + random::uniform() * 0.7f;
      browserModule->rowEnabled[ROW_TRANS_Y] = random::uniform() > 0.35f;
      browserModule->rowValue[ROW_TRANS_Y] = -0.35f + random::uniform() * 0.7f;

      // hue or warp always on (pick one or both)
      browserModule->rowEnabled[ROW_HUE] = random::uniform() > 0.3f;
      browserModule->rowValue[ROW_HUE] = -240.f + random::uniform() * 480.f;
      browserModule->rowEnabled[ROW_CURVES] = random::uniform() > 0.3f;
      browserModule->rowValue[ROW_CURVES] = -0.6f + random::uniform() * 1.2f;
      if (!browserModule->rowEnabled[ROW_HUE] &&
          !browserModule->rowEnabled[ROW_CURVES])
        browserModule->rowEnabled[ROW_HUE] = true;

      for (int s = 0; s < 2; s++) {
        memcpy(browserModule->sourceRowEnabled[s], browserModule->rowEnabled,
               sizeof(browserModule->rowEnabled));
        memcpy(browserModule->sourceRowValue[s], browserModule->rowValue,
               sizeof(browserModule->rowValue));
      }

      browserModule->freezeMode = false;
      browserModule->maintainAspect = true;
      browserModule->tileEmptySpace = true;
    }

    // Swap in the fake module, run the normal drawLayer pipeline, swap back
    module = browserModule;
    drawLayer(args, 1);
    module = nullptr;
  }

  void draw(const DrawArgs& args) override {
    ComputerscarePortaloof* m = dynamic_cast<ComputerscarePortaloof*>(module);
    if (m && m->hideUi) {
      ModuleWidget::draw(args);
      return;
    }

    if (!module) {
      // Narrow bgPanel to controls only so the display area stays transparent,
      // letting the kaleidoscope show through when we redraw the panel on top.
      bgPanel->box.size.x = 0;
      drawBrowserPreview(args);
    } else {
      ModuleWidget::draw(args);
    }
  }

  void drawHeaderLayer(const DrawArgs& args, int layer, bool hideUi) {
    // Draw the header last so it appears above every layer.
    if (!hideUi && layer == 1 && headerSvg && headerSvg->handle) {
      float svgW = headerSvg->handle->width;
      float svgH = headerSvg->handle->height;
      const float drawW = 170.f;
      const float drawH = drawW * (svgH / svgW);
      float b = math::clamp(rack::settings::rackBrightness, 0.f, 1.f);
      nvgSave(args.vg);
      nvgGlobalTint(args.vg, nvgRGBAf(b, b, b, 1.f));
      nvgTranslate(args.vg, 3.f, 3.f);
      nvgScale(args.vg, drawW / svgW, drawH / svgH);
      window::svgDraw(args.vg, headerSvg->handle);
      nvgRestore(args.vg);
    }
  }

  void drawLayer(const DrawArgs& args, int layer) override {
    ComputerscarePortaloof* m = dynamic_cast<ComputerscarePortaloof*>(module);
    bool hideUi = m && m->hideUi;
    bool bgActive = backdropWidget != nullptr;
    bool renderInWindow = !bgActive || (m && !m->emptyWindowInBgMode);
    if (layer == -1 && bgActive && m && m->emptyWindowInBgMode) {
      if (!hideUi) drawPartialModuleShadow(args, DISPLAY_X);
      return;
    }
    if (portaloofRenderingRackRectSource()) {
      if (!hideUi) ModuleWidget::drawLayer(args, layer);
      return;
    }
    if (layer == 1 && m && APP->scene && APP->scene->rack && renderInWindow) {
      bool freezeCaptureRequested = m->capturePending.exchange(false);
      bool doCapture = !m->freezeMode || freezeCaptureRequested ||
                       !hasValidCache ||
                       (m->freezeMode && !hasFrozenSourceCache);
      bool hasConfiguredSource =
          m->sources[0].hasSource() || m->sources[1].hasSource();

      if (doCapture || hasConfiguredSource || hasValidCache) {
        float baseAlpha = 1.f;

        // Choose live params on capture, or based on transform pre/post setting
        bool useLive = doCapture || !m->freezeMode || m->transformPost;

        const float displayX = hideUi ? RACK_GRID_WIDTH : DISPLAY_X;
        float mirrorW = box.size.x - displayX;
        float mirrorH = box.size.y;

        if (mirrorW <= 2.f) {
          if (!hideUi) ModuleWidget::drawLayer(args, layer);
          return;
        }

        if (doCapture) {
          screenCap.capture(args.vg);
          // Update cache with current params
          memcpy(cachedRowEnabled, m->sourceRowEnabled,
                 sizeof(cachedRowEnabled));
          memcpy(cachedRowValue, m->sourceRowValue, sizeof(cachedRowValue));
          hasValidCache = true;
        }
        if (!m->freezeMode) {
          hasFrozenSourceCache = false;
          frozenSourceValid[0] = false;
          frozenSourceValid[1] = false;
        }

        int fbW, fbH;
        glfwGetFramebufferSize(APP->window->win, &fbW, &fbH);

        PortaloofInjectedSource renderSources[2];
        if (m->freezeMode && !doCapture && hasFrozenSourceCache) {
          for (int i = 0; i < 2; i++) {
            if (frozenSourceValid[i])
              renderSources[i] = frozenSourceFBOs[i].getSource();
          }
        } else {
          renderSources[0] = getSource(args.vg, screenCap, m, 0);
          renderSources[1] = getSource(args.vg, screenCap, m, 1);
        }
        if (m->freezeMode) {
          if (doCapture) {
            hasFrozenSourceCache = true;
            for (int i = 0; i < 2; i++) {
              frozenSourceValid[i] = false;
              if (!renderSources[i].isValid()) continue;
              int frozenImg = frozenSourceFBOs[i].apply(
                  args.vg, renderSources[i].texId, fbW, fbH,
                  renderSources[i].flipInputUV);
              frozenSourceValid[i] = frozenImg >= 0;
              if (frozenSourceValid[i])
                renderSources[i] = frozenSourceFBOs[i].getSource();
            }
          }
        }
        bool hasSource1 = renderSources[0].isValid();
        bool hasSource2 = renderSources[1].isValid();
        if (!hasSource1 && !hasSource2) {
          if (!hideUi) ModuleWidget::drawLayer(args, layer);
          drawHeaderLayer(args, layer, hideUi);
          return;
        }
        float source2Amt = 0.5f * (1.f + m->inputSourceMix);

        nvgSave(args.vg);
        if (m->dimVisualsWithRoom) {
          float b = math::clamp(rack::settings::rackBrightness, 0.f, 1.f);
          nvgGlobalTint(args.vg, nvgRGBAf(b, b, b, 1.f));
        }

        float hw =
            mirrorW * 0.5f;  // display half-width (for scissor/translate)
        float hh = mirrorH * 0.5f;

        // In aspect-ratio mode, size the image to the framebuffer's natural
        // aspect. The scissor clips pillarboxes; scaleX/Y are independent NVG
        // transforms.
        float imgW =
            m->maintainAspect ? (mirrorH * (float)fbW / (float)fbH) : mirrorW;
        float imgHW = imgW * 0.5f;

        auto drawStageBackground = [&](NVGcontext* drawVg) {
          nvgSave(drawVg);
          nvgBeginPath(drawVg);
          nvgRect(drawVg, displayX, 0.f, mirrorW, box.size.y);
          nvgFillColor(drawVg, nvgRGB(0x23, 0x21, 0x29));
          nvgFill(drawVg);
          nvgRestore(drawVg);
        };

        auto drawOneSource = [&](NVGcontext* drawVg, int renderSourceIndex,
                                 PortaloofInjectedSource currentSource,
                                 float alpha, float drawDisplayX) {
          if (!currentSource.isValid() || alpha <= 0.f) return;
          bool* en = (useLive || !hasValidCache)
                         ? m->sourceRowEnabled[renderSourceIndex]
                         : cachedRowEnabled[renderSourceIndex];
          float* rv = (useLive || !hasValidCache)
                          ? m->sourceRowValue[renderSourceIndex]
                          : cachedRowValue[renderSourceIndex];

          bool scaleOn = en[0];
          bool scaleXOn = en[1];
          bool scaleYOn = en[2];
          bool rotOn = en[3];
          bool kaliOn = en[4];
          bool txOn = en[5];
          bool tyOn = en[6];
          bool hueOn = en[7];
          bool invertOn = en[8];
          bool curvesOn = en[9];

          float scaleV = rv[0];
          float scaleXV = rv[1];
          float scaleYV = rv[2];
          float rotV = rv[3];
          float kaliV = rv[4];
          float txV = rv[5];
          float tyV = rv[6];
          float hueV = hueOn ? rv[7] : 0.f;
          float foldFreqV = invertOn ? (1.0f + rv[8] * 3.0f) : 1.0f;
          float warpV = curvesOn ? rv[9] : 0.f;

          GLuint srcTex = currentSource.texId;
          int srcImg = currentSource.nvgImg;
          bool flipInputUV = currentSource.flipInputUV;

          float sx = (scaleOn ? scaleV : 1.f) * (scaleXOn ? scaleXV : 1.f);
          float sy = (scaleOn ? scaleV : 1.f) * (scaleYOn ? scaleYV : 1.f);
          // Translation is relative to one image width/height
          float txLocal = txOn ? txV * imgW : 0.f;
          float tyLocal = tyOn ? tyV * mirrorH : 0.f;

          nvgSave(drawVg);
          nvgScissor(drawVg, drawDisplayX, 0.f, mirrorW, box.size.y);
          nvgTranslate(drawVg, drawDisplayX + hw,
                       hh);  // center of display area

          if (sx != 1.f || sy != 1.f) nvgScale(drawVg, sx, sy);

          bool tileOn = m->tileEmptySpace;
          int img = colorFBOs[renderSourceIndex].apply(drawVg, srcTex, srcImg,
                                                       fbW, fbH, hueV, warpV,
                                                       foldFreqV, flipInputUV);
          GLuint effectTex = (img == colorFBOs[renderSourceIndex].nvgImg &&
                              colorFBOs[renderSourceIndex].outTex != 0)
                                 ? colorFBOs[renderSourceIndex].outTex
                                 : srcTex;

          int kaliMode = kaliOn ? (int)kaliV : 0;
          int kaliSegments = std::abs(kaliMode);

          float absSx = std::max(fabsf(sx), 0.01f);
          float absSy = std::max(fabsf(sy), 0.01f);
          float renderScale =
              std::max(APP->window->windowRatio * getAbsoluteZoom(), 1.f);

          if (kaliMode > 0) {
            float kaliTxOff = 0.f, kaliTyOff = 0.f;
            float nvgTx = 0.f, nvgTy = 0.f;
            if (txOn || tyOn) {
              if (m->translateFirst) {
                kaliTxOff = txLocal;
                kaliTyOff = tyLocal;
              } else {
                nvgTx = txOn ? (2.f * txLocal) : 0.f;
                nvgTy = tyOn ? (2.f * tyLocal) : 0.f;
                nvgTranslate(drawVg, nvgTx, nvgTy);
              }
            }
            int flowerTargetW = flowerKaleidTargetDim(imgW, renderScale, fbW);
            int flowerTargetH =
                flowerKaleidTargetDim(mirrorH, renderScale, fbH);
            float flowerScaleX =
                (imgW > 0.f) ? ((float)flowerTargetW / imgW) : 1.f;
            float flowerScaleY =
                (mirrorH > 0.f) ? ((float)flowerTargetH / mirrorH) : 1.f;
            int flowerImg = flowerKaleidFBOs[renderSourceIndex].apply(
                drawVg, effectTex, flowerTargetW, flowerTargetH, kaliSegments,
                rotOn ? rotV : 0.f, kaliTxOff * flowerScaleX,
                kaliTyOff * flowerScaleY, flipInputUV);
            if (flowerImg >= 0) {
              if (tileOn) {
                float pcx = -(txOn && !m->translateFirst ? nvgTx : 0.f);
                float pcy = -(tyOn && !m->translateFirst ? nvgTy : 0.f);
                float dispHW = hw / absSx;
                float dispHH = hh / absSy;
                int iMin = (int)ceilf((pcx - dispHW - imgHW) / imgW) - 1;
                int iMax = (int)floorf((pcx + dispHW + imgHW) / imgW) + 1;
                int jMin = (int)ceilf((pcy - dispHH - hh) / mirrorH) - 1;
                int jMax = (int)floorf((pcy + dispHH + hh) / mirrorH) + 1;
                iMin = std::max(iMin, -20);
                iMax = std::min(iMax, 20);
                jMin = std::max(jMin, -20);
                jMax = std::min(jMax, 20);
                for (int j = jMin; j <= jMax; j++) {
                  for (int i = iMin; i <= iMax; i++) {
                    float tileX = (float)i * imgW;
                    float tileY = (float)j * mirrorH;
                    bool reverseX = reverseOuterTile(i);
                    bool reverseY = reverseOuterTile(j);
                    nvgSave(drawVg);
                    nvgTranslate(drawVg, tileX, tileY);
                    if (reverseX || reverseY) {
                      nvgScale(drawVg, reverseX ? -1.f : 1.f,
                               reverseY ? -1.f : 1.f);
                    }
                    NVGpaint p =
                        nvgImagePattern(drawVg, -imgHW, -hh, imgW, mirrorH, 0.f,
                                        flowerImg, alpha);
                    nvgBeginPath(drawVg);
                    nvgRect(drawVg, -imgHW, -hh, imgW, mirrorH);
                    nvgFillPaint(drawVg, p);
                    nvgFill(drawVg);
                    nvgRestore(drawVg);
                  }
                }
              } else {
                NVGpaint p = nvgImagePattern(drawVg, -imgHW, -hh, imgW, mirrorH,
                                             0.f, flowerImg, alpha);
                nvgBeginPath(drawVg);
                nvgRect(drawVg, -imgHW, -hh, imgW, mirrorH);
                nvgFillPaint(drawVg, p);
                nvgFill(drawVg);
              }
            }
          } else if (kaliMode < 0) {
            float kaliTxOff = 0.f, kaliTyOff = 0.f;
            float nvgTx = 0.f, nvgTy = 0.f;
            if (txOn || tyOn) {
              if (m->translateFirst) {
                kaliTxOff = txLocal;
                kaliTyOff = tyLocal;
              } else {
                nvgTx = txOn ? (2.f * txLocal) : 0.f;
                nvgTy = tyOn ? (2.f * tyLocal) : 0.f;
                nvgTranslate(drawVg, nvgTx, nvgTy);
              }
            }

            int classicTargetW = classicKaleidTargetDim(imgW, renderScale, fbW);
            int classicTargetH =
                classicKaleidTargetDim(mirrorH, renderScale, fbH);
            float classicScaleX =
                (imgW > 0.f) ? ((float)classicTargetW / imgW) : 1.f;
            float classicScaleY =
                (mirrorH > 0.f) ? ((float)classicTargetH / mirrorH) : 1.f;
            int classicImg = classicKaleidFBOs[renderSourceIndex].apply(
                drawVg, effectTex, classicTargetW, classicTargetH, kaliSegments,
                rotOn ? rotV : 0.f, kaliTxOff * classicScaleX,
                kaliTyOff * classicScaleY, flipInputUV);

            float pcx = -(txOn && !m->translateFirst ? nvgTx : 0.f);
            float pcy = -(tyOn && !m->translateFirst ? nvgTy : 0.f);
            float dispHW = hw / absSx;
            float dispHH = hh / absSy;

            if (classicImg >= 0 && tileOn) {
              int iMin = (int)ceilf((pcx - dispHW - imgHW) / imgW) - 1;
              int iMax = (int)floorf((pcx + dispHW + imgHW) / imgW) + 1;
              int jMin = (int)ceilf((pcy - dispHH - hh) / mirrorH) - 1;
              int jMax = (int)floorf((pcy + dispHH + hh) / mirrorH) + 1;
              iMin = std::max(iMin, -20);
              iMax = std::min(iMax, 20);
              jMin = std::max(jMin, -20);
              jMax = std::min(jMax, 20);
              for (int j = jMin; j <= jMax; j++) {
                for (int i = iMin; i <= iMax; i++) {
                  float tileX = (float)i * imgW;
                  float tileY = (float)j * mirrorH;
                  bool reverseX = reverseOuterTile(i);
                  bool reverseY = reverseOuterTile(j);
                  nvgSave(drawVg);
                  nvgTranslate(drawVg, tileX, tileY);
                  if (reverseX || reverseY) {
                    nvgScale(drawVg, reverseX ? -1.f : 1.f,
                             reverseY ? -1.f : 1.f);
                  }
                  NVGpaint p = nvgImagePattern(drawVg, -imgHW, -hh, imgW,
                                               mirrorH, 0.f, classicImg, alpha);
                  nvgBeginPath(drawVg);
                  nvgRect(drawVg, -imgHW, -hh, imgW, mirrorH);
                  nvgFillPaint(drawVg, p);
                  nvgFill(drawVg);
                  nvgRestore(drawVg);
                }
              }
            } else if (classicImg >= 0) {
              NVGpaint p = nvgImagePattern(drawVg, -imgHW, -hh, imgW, mirrorH,
                                           0.f, classicImg, alpha);
              nvgBeginPath(drawVg);
              nvgRect(drawVg, -imgHW, -hh, imgW, mirrorH);
              nvgFillPaint(drawVg, p);
              nvgFill(drawVg);
            }
          } else {
            // With kaleidoscope off, rotate and then translate in image space
            // so one full 0-10V sweep always traverses one wrapped image cycle.
            float cosA = rotOn ? fabsf(cosf(rotV * (float)M_PI / 180.f)) : 1.f;
            float sinA = rotOn ? fabsf(sinf(rotV * (float)M_PI / 180.f)) : 0.f;
            if (rotOn) applyRotation(drawVg, rotV);
            float txOffset = txOn ? txLocal : 0.f;
            float tyOffset = tyOn ? tyLocal : 0.f;
            if (txOn || tyOn) nvgTranslate(drawVg, txOffset, tyOffset);
            float txOffsetAbs = fabsf(txOffset);
            float tyOffsetAbs = fabsf(tyOffset);
            float rHW = ((imgW + 2.f * txOffsetAbs) * cosA +
                         (box.size.y + 2.f * tyOffsetAbs) * sinA) /
                            (2.f * absSx) +
                        4.f;
            float rHH = ((imgW + 2.f * txOffsetAbs) * sinA +
                         (box.size.y + 2.f * tyOffsetAbs) * cosA) /
                            (2.f * absSy) +
                        4.f;

            if (tileOn) {
              float pcx = -txOffset;
              float pcy = -tyOffset;
              int iMin = (int)ceilf((pcx - rHW - imgHW) / imgW) - 1;
              int iMax = (int)floorf((pcx + rHW + imgHW) / imgW) + 1;
              int jMin = (int)ceilf((pcy - rHH - hh) / mirrorH) - 1;
              int jMax = (int)floorf((pcy + rHH + hh) / mirrorH) + 1;
              iMin = std::max(iMin, -20);
              iMax = std::min(iMax, 20);
              jMin = std::max(jMin, -20);
              jMax = std::min(jMax, 20);
              for (int j = jMin; j <= jMax; j++) {
                for (int i = iMin; i <= iMax; i++) {
                  float ox = -imgHW + i * imgW;
                  float oy = -hh + j * mirrorH;
                  NVGpaint p = nvgImagePattern(drawVg, ox, oy, imgW, mirrorH,
                                               0.f, img, alpha);
                  nvgBeginPath(drawVg);
                  nvgRect(drawVg, ox, oy, imgW, mirrorH);
                  nvgFillPaint(drawVg, p);
                  nvgFill(drawVg);
                }
              }
            } else {
              // Draw to the exact image rectangle to avoid tiling and edge
              // smearing.
              NVGpaint p = nvgImagePattern(drawVg, -imgHW, -hh, imgW, mirrorH,
                                           0.f, img, alpha);
              nvgBeginPath(drawVg);
              nvgRect(drawVg, -imgHW, -hh, imgW, mirrorH);
              nvgFillPaint(drawVg, p);
              nvgFill(drawVg);
            }
          }

          nvgRestore(drawVg);
        };

        bool shaderBlend = hasSource1 && hasSource2 &&
                           portaloofBlendUsesShader(m->sourceBlendMode);
        bool shaderDrew = false;
        drawStageBackground(args.vg);
        if (shaderBlend) {
          float renderPixelRatio =
              std::max(APP->window->windowRatio * getAbsoluteZoom(), 1.f);
          PortaloofInjectedSource layerSources[2];
          bool layersOk = true;
          for (int i = 0; i < 2; i++) {
            NVGcontext* layerVg = sourceLayerFBOs[i].begin(
                args.vg, mirrorW, mirrorH, renderPixelRatio);
            if (!layerVg) {
              layersOk = false;
              break;
            }
            drawOneSource(layerVg, i, renderSources[i], 1.f, 0.f);
            sourceLayerFBOs[i].end();
            layerSources[i] = sourceLayerFBOs[i].getSource(args.vg);
            layersOk = layersOk && layerSources[i].isValid();
          }

          if (layersOk) {
            int blendImg = sourceBlendFBO.apply(
                args.vg, layerSources[0].texId, layerSources[1].texId,
                sourceLayerFBOs[0].lastW, sourceLayerFBOs[0].lastH, source2Amt,
                false, false, portaloofBlendShaderMode(m->sourceBlendMode));
            if (blendImg >= 0) {
              NVGpaint p = nvgImagePattern(args.vg, displayX, 0.f, mirrorW,
                                           mirrorH, 0.f, blendImg, baseAlpha);
              nvgBeginPath(args.vg);
              nvgRect(args.vg, displayX, 0.f, mirrorW, mirrorH);
              nvgFillPaint(args.vg, p);
              nvgFill(args.vg);
              shaderDrew = true;
            }
          }
        }
        if (!shaderDrew) {
          for (int renderSourceIndex = 0; renderSourceIndex < 2;
               renderSourceIndex++) {
            PortaloofInjectedSource currentSource =
                renderSources[renderSourceIndex];
            if (!currentSource.isValid()) continue;
            float sourceMixAlpha = 1.f;
            if (hasSource1 && hasSource2) {
              sourceMixAlpha =
                  renderSourceIndex == 0 ? (1.f - source2Amt) : source2Amt;
            }
            drawOneSource(args.vg, renderSourceIndex, currentSource,
                          baseAlpha * sourceMixAlpha, displayX);
          }
        }
        nvgRestore(args.vg);

        // Panel/control overlay is drawn once below, after all visual paths.
      }
    }

    if (layer == 1 && !hideUi) {
      // Draw the full controls panel over the visual, then redraw controls.
      // This preserves the intentional panel/display overlap without a
      // clipped SVG strip or second browser-panel pass that can show a stitch.
      drawPanelAndControlsOverlay(args, false);
    }
    if (!hideUi) ModuleWidget::drawLayer(args, layer);
    if (layer == 1) {
      if (!hideUi)
        mouseControl.drawPanelHint(
            args, math::Rect(Vec(0.f, 0.f), Vec(CONTROLS_WIDTH, box.size.y)),
            this);
      mouseControl.drawIndicator(
          args, hideUi ? Vec(RACK_GRID_WIDTH * 0.5f, 16.f) : Vec(13.f, 44.f),
          this);
      if (!hideUi) {
        bool secondaryMode = mouseControl.state.isSecondaryMode();
        std::vector<PortaloofMouseControl::ControlTab> tabs =
            secondaryMode
                ? std::vector<PortaloofMouseControl::ControlTab>{{124.f,
                                                                  "DRAG X"},
                                                                 {157.f,
                                                                  "DRAG Y"},
                                                                 {190.f,
                                                                  "WHEEL"}}
                : std::vector<PortaloofMouseControl::ControlTab>{
                      {91.f, "WHEEL"}, {256.f, "DRAG X"}, {289.f, "DRAG Y"}};
        mouseControl.drawControlTabs(args, CONTROLS_WIDTH, tabs);
      }
    }
    drawHeaderLayer(args, layer, hideUi);
  }

  PortaloofInjectedSource getSource(NVGcontext* vg,
                                    const ScreenCapture& capture,
                                    ComputerscarePortaloof* m, int index) {
    PortaloofInjectedSource out;
    if (!m || index < 0 || index >= 2) return out;
    const PortaloofSourceConfig& source = m->sources[index];
    switch (source.kind) {
      case PortaloofSourceKind::IMAGE:
        if (source.imagePath != lastImagePath[index]) {
          if (loadedNvgImg[index] >= 0) {
            nvgDeleteImage(vg, loadedNvgImg[index]);
            loadedNvgImg[index] = -1;
            loadedTexId[index] = 0;
          }
          lastImagePath[index] = source.imagePath;
          if (!lastImagePath[index].empty()) {
            loadedNvgImg[index] =
                nvgCreateImage(vg, lastImagePath[index].c_str(), 0);
            if (loadedNvgImg[index] >= 0)
              loadedTexId[index] = nvglImageHandleGL2(vg, loadedNvgImg[index]);
          }
        }
        out.nvgImg = loadedNvgImg[index];
        out.texId = loadedTexId[index];
        out.flipInputUV = true;
        return out;
      case PortaloofSourceKind::FULL_RACK:
        if (m->cropRackBorders) {
          math::Rect cropRect = portaloofRackInteriorScreenRect();
          rectSources[index].setRect(cropRect);
          return rectSources[index].render(vg, capture.nvgImg, cropRect);
        }
        out.nvgImg = capture.nvgImg;
        out.texId = capture.texId;
        out.flipInputUV = false;
        return out;
      case PortaloofSourceKind::MODULE:
        rackSources[index].setModule(source.moduleId);
        return rackSources[index].render(vg, m->id);
      case PortaloofSourceKind::RACK_RECT:
        rectSources[index].setRect(source.rect);
        return rectSources[index].renderRack(vg, source.rect);
      case PortaloofSourceKind::SCREEN_RECT:
        rectSources[index].setRect(source.rect);
        return rectSources[index].render(vg, capture.nvgImg, source.rect);
      default:
        return out;
    }
  }

  void appendContextMenu(Menu* menu) override {
    ComputerscarePortaloof* m = dynamic_cast<ComputerscarePortaloof*>(module);
    if (!m) return;

    menu->addChild(new MenuSeparator());
    menu->addChild(createMenuLabel("Sources"));
    auto appendSourceMenu = [=](Menu* menu, int sourceIndex) {
      const PortaloofSourceConfig& source = m->sources[sourceIndex];
      menu->addChild(createMenuLabel(m->getSourceMenuLabel(sourceIndex)));
      menu->addChild(createMenuItem("Clear source", "",
                                    [=]() { m->clearSource(sourceIndex); }));
      menu->addChild(createCheckMenuItem(
          "Full Rack Window", "",
          [=]() {
            return m->sources[sourceIndex].kind ==
                   PortaloofSourceKind::FULL_RACK;
          },
          [=]() { m->setSourceFullRack(sourceIndex); }));
      menu->addChild(createMenuItem("Load image...", "", [=]() {
        std::string path = computerscareOpenImageDialog(NULL);
        if (!path.empty()) m->setSourceImage(sourceIndex, path);
      }));
      menu->addChild(createMenuItem("Select rack rectangle", "", [=]() {
        if (!APP || !APP->scene) return;
        auto* overlay = new PortaloofRectSelectionOverlay();
        overlay->module = m;
        overlay->sourceIndex = sourceIndex;
        overlay->mode = PortaloofRectSelectionOverlay::RACK_RECT;
        APP->scene->addChild(overlay);
      }));
      menu->addChild(createMenuItem("Select window rectangle", "", [=]() {
        if (!APP || !APP->scene) return;
        auto* overlay = new PortaloofRectSelectionOverlay();
        overlay->module = m;
        overlay->sourceIndex = sourceIndex;
        overlay->mode = PortaloofRectSelectionOverlay::SCREEN_RECT;
        APP->scene->addChild(overlay);
      }));
      menu->addChild(createSubmenuItem("Module", "", [=](Menu* menu) {
        PortaloofRackModuleSource selector;
        selector.setModule(source.moduleId);
        menu->addChild(createMenuLabel(selector.describe(m->id)));
        for (app::ModuleWidget* mw : selector.getSelectableModules(m->id)) {
          std::string label = string::f(
              "%s (#%lld)", mw->model ? mw->model->name.c_str() : "Module",
              (long long)mw->module->id);
          menu->addChild(createCheckMenuItem(
              label, "",
              [=]() {
                return m->sources[sourceIndex].kind ==
                           PortaloofSourceKind::MODULE &&
                       m->sources[sourceIndex].moduleId == mw->module->id;
              },
              [=]() { m->setSourceModule(sourceIndex, mw->module->id); }));
        }
      }));
    };
    menu->addChild(
        createSubmenuItem(m->getSourceMenuLabel(0), "",
                          [=](Menu* menu) { appendSourceMenu(menu, 0); }));
    menu->addChild(
        createSubmenuItem(m->getSourceMenuLabel(1), "",
                          [=](Menu* menu) { appendSourceMenu(menu, 1); }));
    menu->addChild(new MenuSeparator());
    menu->addChild(createSubmenuItem(
        string::f("Blend mode: %s", portaloofBlendModeName(m->sourceBlendMode)),
        "", [=](Menu* menu) {
          static const PortaloofBlendMode modes[] = {
              PortaloofBlendMode::CROSSFADE, PortaloofBlendMode::NORMAL,
              PortaloofBlendMode::ADD,       PortaloofBlendMode::SUBTRACT,
              PortaloofBlendMode::MULTIPLY,  PortaloofBlendMode::SCREEN,
              PortaloofBlendMode::OVERLAY,   PortaloofBlendMode::DIFFERENCE,
              PortaloofBlendMode::DARKEN,    PortaloofBlendMode::LIGHTEN,
              PortaloofBlendMode::XOR};
          for (PortaloofBlendMode mode : modes) {
            menu->addChild(createCheckMenuItem(
                portaloofBlendModeName(mode), "",
                [=]() { return m->sourceBlendMode == mode; },
                [=]() { m->sourceBlendMode = mode; }));
          }
        }));
    menu->addChild(new MenuSeparator());

    menu->addChild(createMenuLabel("Color Warp"));
    menu->addChild(new MenuParamSlider(
        m->paramQuantities[ComputerscarePortaloof::INVERT_KNOB]));

    menu->addChild(new MenuSeparator());
    menu->addChild(createBoolPtrMenuItem("Minimize UI", "", &m->hideUi));
    menu->addChild(createBoolPtrMenuItem("Dim visuals with room", "",
                                         &m->dimVisualsWithRoom));
    menu->addChild(createBoolPtrMenuItem("Render as rack background", "",
                                         &m->backdropEnabled));
    menu->addChild(
        createBoolPtrMenuItem("Transform when frozen", "", &m->transformPost));
    menu->addChild(createSubmenuItem("Full Rack BG", "", [=](Menu* menu) {
      menu->addChild(createBoolPtrMenuItem("Empty module window", "",
                                           &m->emptyWindowInBgMode));
      MenuEntry* sliderSpacer = new MenuEntry;
      sliderSpacer->box.size.y = 8.f;
      menu->addChild(sliderSpacer);
      menu->addChild(new MenuParamSlider(
          m->paramQuantities[ComputerscarePortaloof::BACKDROP_ALPHA]));
      menu->addChild(new MenuParamSlider(
          m->paramQuantities[ComputerscarePortaloof::BACKDROP_DARKEN]));
      menu->addChild(new MenuParamSlider(
          m->paramQuantities[ComputerscarePortaloof::BACKDROP_BLUR]));
    }));
    menu->addChild(createSubmenuItem("Visual", "", [=](Menu* menu) {
      menu->addChild(
          createBoolPtrMenuItem("Tile empty space", "", &m->tileEmptySpace));
      menu->addChild(createBoolPtrMenuItem("Maintain aspect ratio", "",
                                           &m->maintainAspect));
      menu->addChild(createBoolPtrMenuItem("Crop Rack Window Borders", "",
                                           &m->cropRackBorders));
    }));
    menu->addChild(createSubmenuItem("Algorithm", "", [=](Menu* menu) {
      menu->addChild(createCheckMenuItem(
          "Kaleid > Translate", "", [=]() { return !m->translateFirst; },
          [=]() { m->translateFirst = false; }));
      menu->addChild(createCheckMenuItem(
          "Translate > Kaleid", "", [=]() { return m->translateFirst; },
          [=]() { m->translateFirst = true; }));
    }));
  }

  void onPathDrop(const PathDropEvent& e) override {
    if (!module || e.paths.empty()) return;
    std::string path = e.paths[0];
    if (computerscareIsSupportedImagePath(path)) {
      auto* m = dynamic_cast<ComputerscarePortaloof*>(module);
      if (m) m->setSourceImage(1, path);
      e.consume(this);
    }
  }

  void onHover(const HoverEvent& e) override {
    mouseControl.onHover(e);
    ModuleWidget::onHover(e);
  }

  void onLeave(const LeaveEvent& e) override {
    mouseControl.onLeave(e);
    ModuleWidget::onLeave(e);
  }

  void onHoverKey(const HoverKeyEvent& e) override {
    if (mouseControl.onHoverKey(this, e)) return;
    ModuleWidget::onHoverKey(e);
  }

  void onButton(const ButtonEvent& e) override {
    auto* m = dynamic_cast<ComputerscarePortaloof*>(module);
    float displayX = m && m->hideUi ? RACK_GRID_WIDTH : DISPLAY_X;
    math::Rect visualRect(
        Vec(displayX, 0.f),
        Vec(std::max(box.size.x - displayX, 1.f), box.size.y));
    if (mouseControl.onButton(this, m, e, visualRect)) return;
    ModuleWidget::onButton(e);
  }

  void onDragStart(const DragStartEvent& e) override {
    if (mouseControl.onDragStart(this, e)) return;
    ModuleWidget::onDragStart(e);
  }

  void onDragMove(const DragMoveEvent& e) override {
    auto* m = dynamic_cast<ComputerscarePortaloof*>(module);
    float displayX = m && m->hideUi ? RACK_GRID_WIDTH : DISPLAY_X;
    math::Vec displaySize(std::max(box.size.x - displayX, 1.f), box.size.y);
    if (mouseControl.onDragMove(this, m, e, displaySize)) return;
    ModuleWidget::onDragMove(e);
  }

  void onDragEnd(const DragEndEvent& e) override {
    if (mouseControl.onDragEnd(this, e)) return;
    ModuleWidget::onDragEnd(e);
  }

  void onHoverScroll(const HoverScrollEvent& e) override {
    auto* m = dynamic_cast<ComputerscarePortaloof*>(module);
    float displayX = m && m->hideUi ? RACK_GRID_WIDTH : DISPLAY_X;
    math::Rect visualRect(
        Vec(displayX, 0.f),
        Vec(std::max(box.size.x - displayX, 1.f), box.size.y));
    if (mouseControl.onHoverScroll(this, m, e, visualRect)) return;
    ModuleWidget::onHoverScroll(e);
  }

  void step() override {
    if (module) {
      ComputerscarePortaloof* m = dynamic_cast<ComputerscarePortaloof*>(module);
      updateHiddenPortLayout(m->hideUi);
      updateHiddenUiVisibility(m->hideUi);
      if (mixLeftLabel) mixLeftLabel->value = m->getMixLabel(0);
      if (mixRightLabel) mixRightLabel->value = m->getMixLabel(1);

      // Sync backdrop widget with module flag (handles reset / patch load)
      if (m->backdropEnabled && !backdropWidget) {
        auto* w = new PortaloofBackdropWidget();
        w->module = m;
        backdropWidget = w;
        if (APP->scene && APP->scene->rack) {
          auto& rc = APP->scene->rack->children;
          if (!rc.empty())
            APP->scene->rack->addChildAbove(w, rc.front());
          else
            APP->scene->rack->addChild(w);
        }
      } else if (!m->backdropEnabled && backdropWidget) {
        if (APP->scene && APP->scene->rack)
          APP->scene->rack->removeChild(backdropWidget);
        delete backdropWidget;
        backdropWidget = nullptr;
      }

      bool windowEmpty = backdropWidget && m->emptyWindowInBgMode;
      bool hideUiChanged = m->hideUi != lastHideUiForSizing;
      rightHandle->minWidth = m->hideUi ? RACK_GRID_WIDTH : CONTROLS_WIDTH;
      float visibleWidth = m->hideUi ? getHiddenWidth(m) : m->width;
      bgPanel->box.pos.x = m->hideUi ? RACK_GRID_WIDTH : DISPLAY_X;
      if (panelWidget) {
        panelWidget->minimized = m->hideUi;
        panelWidget->box.size = Vec(visibleWidth, RACK_GRID_HEIGHT);
      }

      if (!m->loadedJSON) {
        if (m->sources[1].kind == PortaloofSourceKind::IMAGE &&
            m->sources[1].imagePath.empty())
          m->sources[1].imagePath = pickRandomDocImage();
        box.size.x = visibleWidth;
        if (!windowEmpty)
          bgPanel->box.size.x = m->hideUi ? (visibleWidth - RACK_GRID_WIDTH)
                                          : (m->width - DISPLAY_X);
        else
          bgPanel->box.size.x = 0;
        rightHandle->box.pos.x = visibleWidth - rightHandle->box.size.x;
        m->loadedJSON = true;
      } else if (hideUiChanged) {
        float rightEdge = box.pos.x + box.size.x;
        box.size.x = visibleWidth;
        box.pos.x = rightEdge - box.size.x;
        if (APP->scene && APP->scene->rack)
          APP->scene->rack->requestModulePos(this, box.pos);
        rightHandle->box.pos.x = visibleWidth - rightHandle->box.size.x;
      } else if (m->hideUi && box.size.x != visibleWidth) {
        m->width = std::max(box.size.x + DISPLAY_X - RACK_GRID_WIDTH,
                            DISPLAY_X + RACK_GRID_WIDTH);
        visibleWidth = getHiddenWidth(m);
        rightHandle->box.pos.x = visibleWidth - rightHandle->box.size.x;
      } else if (!m->hideUi && box.size.x != m->width) {
        m->width = box.size.x;
        if (!windowEmpty) bgPanel->box.size.x = box.size.x - DISPLAY_X;
        rightHandle->box.pos.x = box.size.x - rightHandle->box.size.x;
      } else {
        if (box.size.x != visibleWidth) box.size.x = visibleWidth;
        // Keep panel width in sync when emptyWindowInBgMode toggles
        float desiredPanelW = windowEmpty
                                  ? 0.f
                                  : (m->hideUi ? (box.size.x - RACK_GRID_WIDTH)
                                               : (box.size.x - DISPLAY_X));
        if (bgPanel->box.size.x != desiredPanelW)
          bgPanel->box.size.x = desiredPanelW;
        rightHandle->box.pos.x = visibleWidth - rightHandle->box.size.x;
      }
      lastHideUiForSizing = m->hideUi;
    }
    ModuleWidget::step();
  }
};
