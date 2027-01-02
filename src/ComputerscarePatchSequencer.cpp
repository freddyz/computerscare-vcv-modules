#include <array>
#include <atomic>
#include <string>

#include "Computerscare.hpp"

struct ComputerscarePatchSequencer : Module {
  static constexpr int maxSteps = 16;
  static constexpr int numInputs = 10;
  static constexpr int numOutputs = 10;

  enum ParamIds {
    STEPS_PARAM,
    MANUAL_CLOCK_PARAM,
    EDIT_PARAM,
    EDIT_PREV_PARAM,
    ENUMS(SWITCHES, 100),
    RESET_PARAM,
    NUM_PARAMS
  };
  enum InputIds {
    TRG_INPUT,
    ENUMS(INPUT_JACKS, 10),
    RANDOMIZE_INPUT,
    RESET_INPUT,
    SCAN_INPUT,
    NUM_INPUTS
  };
  enum OutputIds { OUTPUTS, NUM_OUTPUTS = OUTPUTS + 10 };
  enum LightIds { SWITCH_LIGHTS, NUM_LIGHTS = SWITCH_LIGHTS + 200 };

  rack::dsp::SchmittTrigger switch_triggers[10][10];

  rack::dsp::SchmittTrigger nextAddressRead;
  rack::dsp::SchmittTrigger nextAddressEdit;
  rack::dsp::SchmittTrigger prevAddressEdit;
  rack::dsp::SchmittTrigger clockTrigger;
  rack::dsp::SchmittTrigger randomizeTrigger;
  rack::dsp::SchmittTrigger resetTriggerInput;
  rack::dsp::SchmittTrigger resetTriggerButton;

  int address = 0;
  int editAddress = 0;
  std::atomic<int> addressPlusOne{1}, editAddressPlusOne{1};
  std::atomic<int> requestedActive{-1}, requestedEdit{-1};
  int counter = 513;
  int matrixButtonCounter = 0;

  std::atomic<int> numAddresses{2};
  bool switch_states[maxSteps][10][10] = {};

  enum Theme { CLASSIC, FAVRE };
  int theme = FAVRE;
  std::atomic<bool> clockedScan{false};
  bool onlyRandomizeActive = true;

  enum Combination {
    SUM,
    MAXIMUM,
    MINIMUM,
    AVERAGE,
    LOGIC_AND,
    LOGIC_OR,
    LOGIC_XOR,
    LOGIC_NAND,
    LOGIC_NOR,
    LOGIC_XNOR
  };
  std::atomic<int> combination{SUM};

  enum StepScope { EDIT_STEP, ACTIVE_STEP, ALL_STEPS };
  int initializationStepEnum = EDIT_STEP;
  int randomizationStepEnum = EDIT_STEP;
  int randomizationOutputBoundsEnum = 1;

  std::atomic<int> channelCountEnum{-1};

  ComputerscarePatchSequencer() {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    configParam(STEPS_PARAM, 1.f, 16.f, 2.0f, "Number of Steps");
    for (int i = 0; i < numOutputs; i++) {
      configInput(INPUT_JACKS + i, "Row " + std::to_string(i + 1));
      configOutput(OUTPUTS + i, "Column " + std::to_string(i + 1));
    }

    for (int inRow = 0; inRow < numInputs; inRow++) {
      for (int outCol = 0; outCol < numOutputs; outCol++) {
        configButton(SWITCHES + outCol * numInputs + inRow,
                     "Toggle Input Row " + std::to_string(inRow + 1) +
                         ",Output Column " + std::to_string(outCol + 1));
      }
    }
    getParamQuantity(STEPS_PARAM)->randomizeEnabled = false;

    configButton(MANUAL_CLOCK_PARAM, "Manual Scene Advance");
    configButton(RESET_PARAM, "Reset To Scene 1");

    configButton(EDIT_PARAM, "Edit Next Scene");
    configButton(EDIT_PREV_PARAM, "Edit Previous Scene");

    configInput(SCAN_INPUT, "Scan");
    configInput(TRG_INPUT, "Clock");
    configInput(RESET_INPUT, "Reset Trigger");
    configInput(RANDOMIZE_INPUT, "Randomize Trigger");
  }
  void process(const ProcessArgs& args) override;

  // Specialize the inner loops once per sample. Missing voices don't take
  // part in reductions (in particular, a missing voice isn't a zero vote).
  template <Combination mode>
  void combine(int channels) {
    for (int j = 0; j < numOutputs; ++j) {
      auto& out = outputs[OUTPUTS + j];
      if (!out.isConnected()) continue;
      float values[16] = {};
      int counts[16] = {};
      int width = 0;
      for (int i = 0; i < numInputs; ++i) {
        if (!switch_states[address][i][j]) continue;
        auto& in = inputs[INPUT_JACKS + i];
        const int n = in.getChannels();
        for (int c = 0; c < n; ++c) {
          const float v = in.getVoltage(c);
          if (mode == MAXIMUM)
            values[c] = c < width ? std::max(values[c], v) : v;
          else if (mode == MINIMUM)
            values[c] = c < width ? std::min(values[c], v) : v;
          else if (mode >= LOGIC_AND)
            values[c] += v >= 1.f ? 1.f : 0.f;
          else
            values[c] += v;
          if (mode >= AVERAGE) ++counts[c];
        }
        width = std::max(width, n);
      }
      const int n = channels < 0 ? width : channels;
      out.setChannels(n);
      for (int c = 0; c < n; ++c) {
        float v = values[c];
        if (mode == AVERAGE && counts[c]) v /= counts[c];
        if (mode >= LOGIC_AND && counts[c]) {
          const int high = int(v);
          // A-166 XOR detects a mix of high and low inputs. With one
          // source, use the gate itself so XNOR can act as an inverter.
          const bool different =
              high > 0 && (counts[c] == 1 || high < counts[c]);
          bool gate = false;
          switch (mode) {
            case LOGIC_AND:
              gate = high == counts[c];
              break;
            case LOGIC_OR:
              gate = high > 0;
              break;
            case LOGIC_XOR:
              gate = different;
              break;
            case LOGIC_NAND:
              gate = high != counts[c];
              break;
            case LOGIC_NOR:
              gate = high == 0;
              break;
            case LOGIC_XNOR:
              gate = !different;
              break;
            default:
              break;
          }
          v = gate ? 10.f : 0.f;
        }
        out.setVoltage(v, c);
      }
    }
  }

  bool matchesStep(int scope, int step) const {
    return scope == ALL_STEPS || (scope == EDIT_STEP && step == editAddress) ||
           (scope == ACTIVE_STEP && step == address);
  }

  void onRandomize() override { randomizePatchMatrix(); }

  void randomizePatchMatrix() {
    if (onlyRandomizeActive) {
      randomizeMatrixOnlyActive();
    } else {
      randomizeMatrixIncludingDisconnected();
    }
  };

  // For more advanced Module features, read Rack's engine.hpp header file
  // - toJson, fromJson: serialization of internal data
  // - onSampleRateChange: event triggered by a change of sample rate
  // - onReset, onRandomize, onCreate, onDelete: implements special behavior
  // when user clicks these from the context menu

  void randomizeMatrixOnlyActive() {
    int randomIndex;

    bool connectedInputs[10];
    bool connectedOutputs[10];
    int numConnectedInputs = 0;

    std::vector<int> connectedInputIndices;

    for (int i = 0; i < 10; i++) {
      if (inputs[INPUT_JACKS + i].isConnected()) {
        numConnectedInputs++;
        connectedInputIndices.push_back(i);
      }

      connectedInputs[i] = inputs[INPUT_JACKS + i].isConnected();
      connectedOutputs[i] = outputs[OUTPUTS + i].isConnected();
    }
    for (int k = 0; k < maxSteps; k++) {
      if (matchesStep(randomizationStepEnum, k)) {
        for (int i = 0; i < 10; i++) {
          randomIndex = numConnectedInputs > 0
                            ? connectedInputIndices[floor(random::uniform() *
                                                          numConnectedInputs)]
                            : 0;
          if (connectedOutputs[i]) {
            for (int j = 0; j < 10; j++) {
              if (j == randomIndex)
                switch_states[k][j][i] = 1;
              else
                switch_states[k][j][i] = 0;
            }
          }
        }
      }
    }
  }

  void randomizeMatrixIncludingDisconnected() {
    int randomIndex;
    for (int k = 0; k < maxSteps; k++) {
      if (matchesStep(randomizationStepEnum, k)) {
        for (int i = 0; i < 10; i++) {
          randomIndex = floor(random::uniform() * 10);

          for (int j = 0; j < 10; j++) {
            if (randomizationOutputBoundsEnum == 3) {
              switch_states[k][j][i] =
                  (j == randomIndex || random::uniform() < 0.2) ? 1 : 0;
            } else if (randomizationOutputBoundsEnum == 2) {
              switch_states[k][j][i] = random::uniform() < 0.2 ? 1 : 0;
            } else if (randomizationOutputBoundsEnum == 0) {
              switch_states[k][j][i] =
                  (j == randomIndex && random::uniform() < 0.7) ? 1 : 0;
            } else {
              switch_states[k][j][i] = j == randomIndex ? 1 : 0;
            }
          }
        }
      }
    }
  }

  void onReset(const ResetEvent& e) override {
    // Initialize only the selected matrices. Keep the sequence length.
    for (int k = 0; k < maxSteps; ++k) {
      if (!matchesStep(initializationStepEnum, k)) continue;
      for (auto& row : switch_states[k])
        for (bool& cell : row) cell = false;
    }
  }

  void dataFromJson(json_t* rootJ) override {
    const auto mode = json_integer_value(json_object_get(rootJ, "combination"));
    combination = mode >= SUM && mode <= LOGIC_XNOR ? int(mode) : SUM;
    theme = json_integer_value(json_object_get(rootJ, "theme")) == FAVRE
                ? FAVRE
                : CLASSIC;
    clockedScan = json_is_true(json_object_get(rootJ, "clockedScan"));
    // Patches saved before step-specific initialization reset the entire
    // module.
    json_t* scope = json_object_get(rootJ, "initializationStepEnum");
    initializationStepEnum = json_is_integer(scope)
                                 ? clamp((int)json_integer_value(scope),
                                         (int)EDIT_STEP, (int)ALL_STEPS)
                                 : ALL_STEPS;
    // button states
    json_t* button_statesJ = json_object_get(rootJ, "buttons");
    if (button_statesJ) {
      for (int k = 0; k < maxSteps; k++) {
        for (int i = 0; i < 10; i++) {
          for (int j = 0; j < 10; j++) {
            json_t* button_stateJ =
                json_array_get(button_statesJ, k * 100 + i * 10 + j);
            if (button_stateJ)
              switch_states[k][i][j] = !!json_integer_value(button_stateJ);
          }
        }
      }
    }
    json_t* onlyRandomizeActiveJ =
        json_object_get(rootJ, "onlyRandomizeActive");
    if (onlyRandomizeActiveJ) {
      onlyRandomizeActive = json_is_true(onlyRandomizeActiveJ);
    }

    json_t* randomizationStepEnumJ =
        json_object_get(rootJ, "randomizationStepEnum");
    if (randomizationStepEnumJ) {
      randomizationStepEnum = json_integer_value(randomizationStepEnumJ);
    }

    json_t* channelCountEnumJ = json_object_get(rootJ, "channelCountEnum");
    if (channelCountEnumJ) {
      channelCountEnum =
          clamp((int)json_integer_value(channelCountEnumJ), -1, 16);
    }

    json_t* randomizationOutputBoundsEnumJ =
        json_object_get(rootJ, "randomizationOutputBoundsEnum");
    if (randomizationOutputBoundsEnumJ) {
      randomizationOutputBoundsEnum =
          json_integer_value(randomizationOutputBoundsEnumJ);
    }
  }
  json_t* dataToJson() override {
    json_t* rootJ = json_object();
    // button states
    json_t* button_statesJ = json_array();
    for (int k = 0; k < maxSteps; k++) {
      for (int i = 0; i < 10; i++) {
        for (int j = 0; j < 10; j++) {
          json_t* button_stateJ = json_integer((int)switch_states[k][i][j]);
          json_array_append_new(button_statesJ, button_stateJ);
        }
      }
    }
    json_object_set_new(rootJ, "buttons", button_statesJ);
    json_object_set_new(rootJ, "onlyRandomizeActive",
                        json_boolean(onlyRandomizeActive));
    json_object_set_new(rootJ, "channelCountEnum",
                        json_integer(channelCountEnum));
    json_object_set_new(rootJ, "combination", json_integer(combination.load()));
    json_object_set_new(rootJ, "theme", json_integer(theme));
    json_object_set_new(rootJ, "clockedScan", json_boolean(clockedScan.load()));
    json_object_set_new(rootJ, "initializationStepEnum",
                        json_integer(initializationStepEnum));
    json_object_set_new(rootJ, "randomizationStepEnum",
                        json_integer(randomizationStepEnum));
    json_object_set_new(rootJ, "randomizationOutputBoundsEnum",
                        json_integer(randomizationOutputBoundsEnum));
    return rootJ;
  }
};

void ComputerscarePatchSequencer::process(const ProcessArgs& args) {
  int numStepsKnobPosition =
      (int)clamp(roundf(params[STEPS_PARAM].getValue()), 1.0f, 16.0f);

  if (requestedActive.load() >= 0)
    address = std::min(requestedActive.exchange(-1), numStepsKnobPosition - 1);
  if (requestedEdit.load() >= 0) editAddress = requestedEdit.exchange(-1);

  if (++matrixButtonCounter >= 16) {
    matrixButtonCounter = 0;
    for (int i = 0; i < 10; i++) {
      for (int j = 0; j < 10; j++) {
        if (switch_triggers[i][j].process(
                params[SWITCHES + j * 10 + i].getValue())) {
          switch_states[editAddress][i][j] = !switch_states[editAddress][i][j];
        }
      }
    }
  }
  if (counter > 512) {
    for (int i = 0; i < 10; i++) {
      for (int j = 0; j < 10; j++) {
        // update the green lights (step you are editing) and the red lights
        // (current active step)
        lights[SWITCH_LIGHTS + i + j * 10].value =
            (switch_states[editAddress][i][j]) ? 1.0 : 0.0;
        lights[SWITCH_LIGHTS + i + j * 10 + 100].value =
            (switch_states[address][i][j]) ? 1.0 : 0.0;
      }
    }
    counter = 0;
  }
  counter++;

  if (numStepsKnobPosition != numAddresses) {
    numAddresses = numStepsKnobPosition;
  }

  if (randomizeTrigger.process(inputs[RANDOMIZE_INPUT].getVoltage() / 2.f)) {
    randomizePatchMatrix();
  }
  if (nextAddressEdit.process(params[EDIT_PARAM].getValue())) {
    editAddress = editAddress + 1;
    editAddress = editAddress % maxSteps;
  }
  if (prevAddressEdit.process(params[EDIT_PREV_PARAM].getValue())) {
    editAddress = editAddress - 1;
    editAddress = editAddress + maxSteps;
    editAddress = editAddress % maxSteps;
  }

  const bool manual =
      nextAddressRead.process(params[MANUAL_CLOCK_PARAM].getValue());
  const bool clock =
      clockTrigger.process(inputs[TRG_INPUT].getVoltage() / 2.f) || manual;
  const bool resetButton =
      resetTriggerButton.process(params[RESET_PARAM].getValue());
  const bool reset =
      resetTriggerInput.process(inputs[RESET_INPUT].getVoltage() / 2.f) ||
      resetButton;
  const bool scanning = inputs[SCAN_INPUT].isConnected();
  const bool continuous = scanning && !clockedScan.load();
  if (reset && !continuous) {
    address = 0;
  } else if (scanning && (continuous || clock)) {
    // Wrap the negative half of a bipolar ramp around the end of the sequence.
    float volts = inputs[SCAN_INPUT].getVoltage();
    if (!std::isfinite(volts)) volts = 0.f;
    if (volts < 0.f) volts += 10.f;
    address = clamp(int(clamp(volts, 0.f, 10.f) * numStepsKnobPosition / 10.f),
                    0, numStepsKnobPosition - 1);
  } else if (clock) {
    address = (address + 1) % numStepsKnobPosition;
  }

  addressPlusOne.store(address + 1, std::memory_order_relaxed);
  editAddressPlusOne.store(editAddress + 1, std::memory_order_relaxed);

  const int channels = channelCountEnum.load();
  switch (combination.load()) {
    case MAXIMUM:
      return combine<MAXIMUM>(channels);
    case MINIMUM:
      return combine<MINIMUM>(channels);
    case AVERAGE:
      return combine<AVERAGE>(channels);
    case LOGIC_AND:
      return combine<LOGIC_AND>(channels);
    case LOGIC_OR:
      return combine<LOGIC_OR>(channels);
    case LOGIC_XOR:
      return combine<LOGIC_XOR>(channels);
    case LOGIC_NAND:
      return combine<LOGIC_NAND>(channels);
    case LOGIC_NOR:
      return combine<LOGIC_NOR>(channels);
    case LOGIC_XNOR:
      return combine<LOGIC_XNOR>(channels);
    default:
      return combine<SUM>(channels);
  }
}

////////////////////////////////////
struct FatherSonStepsKnob : MediumDotSnapKnob {
  FatherSonStepsKnob() { box.size = Vec(32, 32); }

  void draw(const DrawArgs& args) override {
    const float scale = box.size.x / sw->box.size.x;
    nvgSave(args.vg);
    nvgScale(args.vg, scale, scale);
    MediumDotSnapKnob::draw(args);
    nvgRestore(args.vg);
  }
};

struct NumberDisplayWidget3 : TransparentWidget {
  std::atomic<int>* value = nullptr;
  ComputerscarePatchSequencer* module = nullptr;
  bool onKnob = false;
  int previewValue = 16;
  std::string fontPath = "res/fonts/Segment7Standard.ttf";

  void onButton(const event::Button& e) override {
    if (!module || value == &module->numAddresses ||
        e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS)
      return;
    e.consume(this);
    const bool edit = value == &module->editAddressPlusOne;
    const int count = edit ? ComputerscarePatchSequencer::maxSteps
                           : module->numAddresses.load();
    auto* request = edit ? &module->requestedEdit : &module->requestedActive;
    auto* menu = createMenu();
    menu->addChild(createMenuLabel(edit ? "Edit step" : "Active step"));
    for (int step = 1; step <= count; ++step) {
      menu->addChild(createCheckMenuItem(
          std::to_string(step), "",
          [this, step] { return value->load() == step; },
          [request, step] { request->store(step - 1); }));
    }
  }

  void draw(const DrawArgs& args) override {
    if (onKnob) return;
    NVGcolor backgroundColor = nvgRGB(0x00, 0x00, 0x00);

    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.0, 0.0, box.size.x, box.size.y, 4.0);
    nvgFillColor(args.vg, backgroundColor);
    nvgFill(args.vg);
  }
  void drawLayer(const BGPanel::DrawArgs& args, int layer) override {
    if (layer == 1) {
      drawText(args);
    }
    Widget::drawLayer(args, layer);
  }
  void drawText(const BGPanel::DrawArgs& args) {
    std::shared_ptr<Font> font = getFont();
    if (font) {
      // text
      nvgFontSize(args.vg, onKnob ? 24 : 18);
      nvgFontFaceId(args.vg, font->handle);
      nvgTextAlign(args.vg, (onKnob ? NVG_ALIGN_CENTER : NVG_ALIGN_RIGHT) |
                                NVG_ALIGN_MIDDLE);
      nvgTextLetterSpacing(args.vg, onKnob ? 0.f : 1.5f);
      auto text = std::to_string(value ? value->load() : previewValue);
      nvgFillColor(args.vg, nvgRGB(0xC0, 0xE7, 0xDE));
      nvgText(args.vg, onKnob ? box.size.x / 2 : box.size.x - 5.f,
              box.size.y / 2 + (onKnob ? 0.f : 1.5f), text.c_str(), nullptr);
    }
  }
  std::shared_ptr<Font> getFont() {
    return APP->window->loadFont(asset::plugin(pluginInstance, fontPath));
  }
};

template <typename Base, int themeId>
struct FatherSonThemeLight : Base {
  bool previewOn = true;
  void step() override {
    using F = ComputerscarePatchSequencer;
    auto* m = static_cast<F*>(this->module);
    this->visible = m ? m->theme == themeId : themeId == F::FAVRE && previewOn;
    if (this->visible) Base::step();
  }
};
using FatherSonClassicDot =
    FatherSonThemeLight<ComputerscareSmallLight<ComputerscareRedLight>,
                        ComputerscarePatchSequencer::CLASSIC>;
using FatherSonClassicGreen =
    FatherSonThemeLight<ComputerscareHugeLight<ComputerscareGreenLight>,
                        ComputerscarePatchSequencer::CLASSIC>;
using FatherSonFavreLight =
    FatherSonThemeLight<app::ModuleLightWidget,
                        ComputerscarePatchSequencer::FAVRE>;

// Preserve Rack's normal light blending in dim rooms.
static float favreContrast() {
  return clamp(2.f * settings::rackBrightness - 1.f, 0.f, 1.f);
}

struct FatherSonEditLight : FatherSonFavreLight {
  FatherSonEditLight() {
    box.size = Vec(15.6f, 15.6f);
    bgColor = borderColor = nvgRGBA(0, 0, 0, 0);
    addBaseColor(nvgRGB(0, 132, 101));
  }
  void drawLight(const DrawArgs& args) override {
    FatherSonFavreLight::drawLight(args);
    if (color.a <= 0.f) return;
    const float strength = favreContrast();
    if (strength <= 0.f) return;
    nvgSave(args.vg);
    nvgGlobalCompositeOperation(args.vg, NVG_SOURCE_OVER);
    const float radius = box.size.x / 2.f;
    nvgBeginPath(args.vg);
    nvgCircle(args.vg, radius, radius, radius);
    auto face = nvgRGB(0, 220, 145);
    face.a = strength * color.a;
    nvgFillColor(args.vg, face);
    nvgFill(args.vg);
    nvgRestore(args.vg);
  }
};

struct FatherSonActiveLight : FatherSonFavreLight {
  std::array<Vec, 4> corners;
  FatherSonActiveLight() {
    box.size = Vec(26, 26);
    bgColor = borderColor = nvgRGBA(0, 0, 0, 0);
    addBaseColor(nvgRGB(190, 42, 33));
  }
  void drawLight(const DrawArgs& args) override {
    if (color.a <= 0.f) return;
    auto* vg = args.vg;
    nvgSave(vg);
    // Use a translucent face over the white panel. Rack draws the halo.
    nvgGlobalCompositeOperation(vg, NVG_SOURCE_OVER);
    nvgBeginPath(vg);
    nvgMoveTo(vg, corners[0].x, corners[0].y);
    for (int k = 1; k < 4; ++k) nvgLineTo(vg, corners[k].x, corners[k].y);
    nvgClosePath(vg);
    nvgCircle(vg, 13, 13, 9.f);
    nvgPathWinding(vg, NVG_HOLE);
    NVGcolor face = color;
    face.a *= .72f;
    nvgFillColor(vg, face);
    nvgFill(vg);
    nvgRestore(vg);
  }
};

struct ComputerscarePatchSequencerWidget : ModuleWidget {
  ComputerscarePatchSequencerWidget(ComputerscarePatchSequencer* module) {
    setModule(module);
    setPanel(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscarePatchSequencerPanel.svg")));

    int top_row = 70;
    int row_spacing = 26;
    int column_spacing = 26;

    int rdx = rand() % 8;
    int rdy = rand() % 8;

    for (int i = 0; i < 10; i++) {
      for (int j = 0; j < 10; j++) {
        const int index = i + j * 10;
        const int light = ComputerscarePatchSequencer::SWITCH_LIGHTS + index;
        const Vec origin(35 + column_spacing * j, top_row + row_spacing * i);
        auto* button = createParam<LEDButton>(
            Vec(33 + column_spacing * j, top_row + row_spacing * i), module,
            ComputerscarePatchSequencer::SWITCHES + index);
        // Tile the matrix with gapless hit boxes. Keep the SVG centered.
        const Vec cellSize(column_spacing, row_spacing);
        const Vec inset = cellSize.minus(button->box.size).div(2);
        button->box.size = cellSize;
        button->fb->box.pos = inset;
        addParam(button);
        auto* active = createLightCentered<FatherSonActiveLight>(
            button->box.getCenter(), module, light + 100);
        auto* edit = createLightCentered<FatherSonEditLight>(
            button->box.getCenter(), module, light);
        edit->previewOn = i == (j * 3 + 1) % 10;
        active->previewOn = j % 3 ? i == (j * 7 + 2) % 10 : edit->previewOn;
        // Fixed per-cell distortion so the shape stays put as steps change.
        unsigned seed = index + 1;
        auto extent = [&]() {
          seed = seed * 1664525u + 1013904223u;
          return 10.f + 3.f * float(seed >> 24) / 255.f;
        };
        for (int k = 0; k < 4; ++k) {
          float x = (k == 0 || k == 3) ? -extent() : extent();
          float y = k < 2 ? -extent() : extent();
          active->corners[k] = active->box.size.div(2).plus(Vec(x, y));
        }
        addChild(active);
        addChild(edit);
        addChild(createLight<FatherSonClassicGreen>(origin.plus(Vec(.4f, 2.4f)),
                                                    module, light));

        // Keep the two randomly offset dots in Classic.
        const float x = origin.x + 6.3f + rand() % 8 - 4;
        const float y = origin.y + 8.3f + rand() % 8 - 4;
        addChild(createLight<FatherSonClassicDot>(Vec(x - rdy, y + rdx), module,
                                                  light + 100));
        addChild(createLight<FatherSonClassicDot>(Vec(x + rdx, y + rdy), module,
                                                  light + 100));
      }

      addInput(createInput<JackLargePointingDown>(
          Vec(3, i * row_spacing + top_row), module,
          ComputerscarePatchSequencer::INPUT_JACKS + i));

      if (i % 2) {
        addOutput(createOutput<JackLargePointingUp>(
            Vec(33 + i * column_spacing, top_row + 10 * row_spacing), module,
            ComputerscarePatchSequencer::OUTPUTS + i));
      } else {
        addOutput(createOutput<JackLargePointingDown>(
            Vec(33 + i * column_spacing, top_row + 10 * row_spacing), module,
            ComputerscarePatchSequencer::OUTPUTS + i));
      }
    }

    // clock input
    addInput(createInput<JackLargePointingDown>(
        Vec(24, 37), module, ComputerscarePatchSequencer::TRG_INPUT));

    // reset input
    addInput(createInput<JackLargePointingDown>(
        Vec(24, 3), module, ComputerscarePatchSequencer::RESET_INPUT));

    // manual clock button
    addParam(createParam<LEDButton>(
        Vec(7, 37), module, ComputerscarePatchSequencer::MANUAL_CLOCK_PARAM));

    // reset button
    addParam(createParam<LEDButton>(Vec(7, 3), module,
                                    ComputerscarePatchSequencer::RESET_PARAM));

    // randomize input
    addInput(createInput<JackLargePointingDown>(
        Vec(270, 0), module, ComputerscarePatchSequencer::RANDOMIZE_INPUT));

    addInput(createInputCentered<JackLargePointingUp>(
        Vec(70, 41), module, ComputerscarePatchSequencer::SCAN_INPUT));

    // active step display
    NumberDisplayWidget3* display = new NumberDisplayWidget3();
    display->box.pos = Vec(96, 40);
    display->box.size = Vec(46, 20);
    display->value = module ? &module->addressPlusOne : nullptr;
    display->module = module;
    addChild(display);

    auto* stepsKnob = createParamCentered<FatherSonStepsKnob>(
        Vec(172, 52), module, ComputerscarePatchSequencer::STEPS_PARAM);
    addParam(stepsKnob);
    auto* stepsDisplay = new NumberDisplayWidget3();
    stepsDisplay->box = stepsKnob->box;
    stepsDisplay->onKnob = true;
    stepsDisplay->fontPath = "res/fonts/Oswald-Regular.ttf";
    stepsDisplay->module = module;
    stepsDisplay->value = module ? &module->numAddresses : nullptr;
    addChild(stepsDisplay);

    // editAddressNext button
    addParam(createParam<LEDButton>(Vec(227, 41), module,
                                    ComputerscarePatchSequencer::EDIT_PARAM));

    // editAddressPrevious button
    addParam(createParam<LEDButton>(
        Vec(208, 41), module, ComputerscarePatchSequencer::EDIT_PREV_PARAM));

    // currently editing step #:
    NumberDisplayWidget3* displayEdit = new NumberDisplayWidget3();
    displayEdit->box.pos = Vec(247, 40);
    displayEdit->box.size = Vec(46, 20);
    displayEdit->module = module;
    displayEdit->previewValue = 12;
    displayEdit->value = module ? &module->editAddressPlusOne : nullptr;
    addChild(displayEdit);
    fatherSon = module;
  }

  /* void fromJson(json_t *rootJ) override
   {
     ModuleWidget::fromJson(rootJ);
     json_t *button_statesJ = json_object_get(rootJ, "buttons");
     if (button_statesJ) {
       //there be legacy JSON
       fatherSon->dataFromJson(rootJ);
     }
   }*/
  void appendContextMenu(Menu* menu) override;

  ComputerscarePatchSequencer* fatherSon = nullptr;
};
struct FatherSonChannelItem : MenuItem {
  ComputerscarePatchSequencer* module;
  int channels;
  void onAction(const event::Action& e) override {
    module->channelCountEnum = channels;
  }
};

struct FatherSonChannelsItem : MenuItem {
  ComputerscarePatchSequencer* module;
  Menu* createChildMenu() override {
    Menu* menu = new Menu;
    for (int channels = -1; channels <= 16; channels++) {
      FatherSonChannelItem* item = new FatherSonChannelItem;
      if (channels < 0) {
        item->text = "Automatic";
      } else {
        item->text = string::f("%d", channels);
      }
      item->rightText = CHECKMARK(module->channelCountEnum == channels);
      item->module = module;
      item->channels = channels;
      menu->addChild(item);
    }
    return menu;
  }
};

void ComputerscarePatchSequencerWidget::appendContextMenu(Menu* menu) {
  ComputerscarePatchSequencer* patchSequencer =
      dynamic_cast<ComputerscarePatchSequencer*>(this->module);
  if (!patchSequencer) return;

  menu->addChild(new MenuSeparator);
  menu->addChild(createIndexPtrSubmenuItem("Themes", {"Classic", "Favre"},
                                           &patchSequencer->theme));

  using F = ComputerscarePatchSequencer;
  static const char* const names[] = {"Sum", "Max", "Min",  "Average", "AND",
                                      "OR",  "XOR", "NAND", "NOR",     "XNOR"};
  menu->addChild(createSubmenuItem(
      "Column operation", names[patchSequencer->combination.load()],
      [patchSequencer](ui::Menu* choices) {
        choices->addChild(createMenuLabel("Voltage"));
        for (int i = F::SUM; i <= F::LOGIC_XNOR; ++i) {
          if (i == F::LOGIC_AND) {
            choices->addChild(new MenuSeparator);
            choices->addChild(createMenuLabel("Boolean"));
          }
          choices->addChild(createCheckMenuItem(
              names[i], "",
              [=] { return patchSequencer->combination.load() == i; },
              [=] { patchSequencer->combination = i; }));
        }
      }));

  FatherSonChannelsItem* channelsItem = new FatherSonChannelsItem;
  channelsItem->text = "Output Polyphony";
  channelsItem->rightText = RIGHT_ARROW;
  channelsItem->module = patchSequencer;
  menu->addChild(channelsItem);

  menu->addChild(new MenuSeparator);
  menu->addChild(createBoolMenuItem(
      "Clocked scan", "",
      [patchSequencer] { return patchSequencer->clockedScan.load(); },
      [patchSequencer](bool enabled) {
        patchSequencer->clockedScan = enabled;
      }));
  menu->addChild(new MenuSeparator);
  const std::vector<std::string> steps = {"Edit step", "Active step",
                                          "All steps"};
  menu->addChild(
      createIndexPtrSubmenuItem("Which step to initialize", steps,
                                &patchSequencer->initializationStepEnum));
  menu->addChild(
      createIndexPtrSubmenuItem("Which step to randomize", steps,
                                &patchSequencer->randomizationStepEnum));
  menu->addChild(createIndexPtrSubmenuItem(
      "Output column randomization method",
      {"One or none", "Exactly one", "Zero or more", "One or more"},
      &patchSequencer->randomizationOutputBoundsEnum));
  menu->addChild(createSubmenuItem(
      "Randomization options", "", [patchSequencer](Menu* sub) {
        sub->addChild(
            createBoolPtrMenuItem("Only randomize active connections", "",
                                  &patchSequencer->onlyRandomizeActive));
      }));
}

Model* modelComputerscarePatchSequencer =
    createModel<ComputerscarePatchSequencer, ComputerscarePatchSequencerWidget>(
        "computerscare-fatherandson");
