#include <array>
#include <atomic>
#include <iomanip>
#include <sstream>
#include <string>

#include "Computerscare.hpp"
#include "FormulaField.hpp"
#include "dtpulse.hpp"

const int numChannels = 4;
namespace {
constexpr int peasDivisors[] = {1, 2, 5, 10, 20, 100};
std::string rangeLabel(int d) {
  return d == 1 ? "×1" : "÷" + std::to_string(d);
}
}  // namespace

struct ComputerscareOhPeas : Module {
  enum ParamIds {
    GLOBAL_TRANSPOSE,
    NUM_DIVISIONS,
    SCALE_TRIM,
    SCALE_VAL = SCALE_TRIM + numChannels,
    OFFSET_TRIM = SCALE_VAL + numChannels,
    OFFSET_VAL = OFFSET_TRIM + numChannels,
    NUM_PARAMS = OFFSET_VAL + numChannels

  };
  enum InputIds {
    CHANNEL_INPUT,
    SCALE_CV = CHANNEL_INPUT + numChannels,
    OFFSET_CV = SCALE_CV + numChannels,
    NUM_INPUTS = OFFSET_CV + numChannels
  };
  enum OutputIds {
    SCALED_OUTPUT,
    QUANTIZED_OUTPUT = SCALED_OUTPUT + numChannels,
    NUM_OUTPUTS = QUANTIZED_OUTPUT + numChannels
  };
  enum LightIds { BLINK_LIGHT, NUM_LIGHTS };

  int numDivisions = 12;
  int globalTranspose = 0;
  bool evenQuantizeMode = true;
  using Ranges = std::array<int, NUM_PARAMS - SCALE_TRIM>;
  std::atomic<int> divisors[NUM_PARAMS - SCALE_TRIM];
  Ranges ranges() const {
    Ranges result;
    for (size_t i = 0; i < result.size(); ++i) result[i] = divisors[i].load();
    return result;
  }
  void applyRanges(const Ranges& values) {
    for (size_t i = 0; i < values.size(); ++i) {
      divisors[i] = values[i];
      auto* quantity = getParamQuantity(SCALE_TRIM + i);
      quantity->displayMultiplier = 1.f / values[i];
      quantity->description = "Scale: " + rangeLabel(values[i]);
    }
  }
  float effective(int id) {
    return params[id].getValue() / divisors[id - SCALE_TRIM].load();
  }
  std::atomic<bool> mixMode{false};
  bool unipolarGainMode[numChannels] = {};

  int checkCounter = 9999;
  int checkPeriod = 1000;
  computerscare::FormulaText formulas[1];
  std::string audioFormula = "221222";

  std::string numDivisionsString = "";
  SmallLetterDisplay* numDivisionsDisplay = nullptr;
  SmallLetterDisplay* globalTransposeDisplay = nullptr;

  Quantizer quant;

  ComputerscareOhPeas() {
    formulas[0].load("221222");
    enum InputIds {
      CHANNEL_INPUT,
      SCALE_CV = CHANNEL_INPUT + numChannels,
      OFFSET_CV = SCALE_CV + numChannels,
      NUM_INPUTS = OFFSET_CV + numChannels
    };
    enum OutputIds {
      SCALED_OUTPUT,
      QUANTIZED_OUTPUT = SCALED_OUTPUT + numChannels,
      NUM_OUTPUTS = QUANTIZED_OUTPUT + numChannels
    };

    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    configParam(GLOBAL_TRANSPOSE, -1.f, 1.f, 0.0f, "Global Transpose");
    configParam(NUM_DIVISIONS, 1.f, 24.f, 12.0f, "Number of Divisions");
    for (int i = 0; i < numChannels; i++) {
      std::string chi = "Column " + std::to_string(i + 1);
      configParam(SCALE_TRIM + i, -1.f, 1.f, 0.0f, chi + " Scale CV Amount");
      configParam(SCALE_VAL + i, -2.f, 2.f, 1.0f, chi + " Scale Value");
      configParam(OFFSET_TRIM + i, -1.f, 1.f, 0.0f, chi + " Offset CV Amount");
      configParam(OFFSET_VAL + i, -10.f, 10.f, 0.0f, chi + " Offset Value");

      configInput(CHANNEL_INPUT + i, chi);
      configInput(SCALE_CV + i, chi + " Scale");
      configInput(OFFSET_CV + i, chi + " Offset");

      configOutput(SCALED_OUTPUT + i, chi + " Non-Quantized");
      configOutput(QUANTIZED_OUTPUT + i, chi + " Quantized");
    }
    Ranges defaults;
    defaults.fill(1);
    applyRanges(defaults);
  }
  void process(const ProcessArgs& args) override;

  json_t* dataToJson() override {
    json_t* rootJ = json_object();

    json_object_set_new(rootJ, "mixMode", json_boolean(mixMode.load()));
    auto* rangeJ = json_array();
    for (int d : ranges()) json_array_append_new(rangeJ, json_integer(d));
    json_object_set_new(rootJ, "rangeDivisors", rangeJ);
    json_t* sequenceJ = json_string(formulas[0].read().text.c_str());
    json_object_set_new(rootJ, "sequences", sequenceJ);
    json_t* unipolarGainModeJ = json_array();
    for (int i = 0; i < numChannels; i++) {
      json_array_append_new(unipolarGainModeJ,
                            json_boolean(unipolarGainMode[i]));
    }
    json_object_set_new(rootJ, "unipolarGainMode", unipolarGainModeJ);

    return rootJ;
  }

  void dataFromJson(json_t* rootJ) override {
    mixMode = json_is_true(json_object_get(rootJ, "mixMode"));
    Ranges restored;
    auto* rangeJ = json_object_get(rootJ, "rangeDivisors");
    for (size_t i = 0; i < restored.size(); ++i) {
      auto d = json_integer_value(json_array_get(rangeJ, i));
      restored[i] = 1;
      for (int allowed : peasDivisors)
        if (allowed == d) restored[i] = allowed;
    }
    applyRanges(restored);
    json_t* textJ = json_object_get(rootJ, "sequences");
    if (json_is_string(textJ)) formulas[0].load(json_string_value(textJ));

    json_t* unipolarGainModeJ = json_object_get(rootJ, "unipolarGainMode");
    if (unipolarGainModeJ) {
      for (int i = 0; i < numChannels; i++) {
        json_t* channelJ = json_array_get(unipolarGainModeJ, i);
        if (channelJ) {
          unipolarGainMode[i] = json_boolean_value(channelJ);
        }
      }
    }
  }

  void setQuant() {
    this->quant = Quantizer(audioFormula.c_str(), this->numDivisions,
                            this->globalTranspose);
  }
  void checkForChange() {
    if (formulas[0].take(audioFormula)) setQuant();
  }
  // For more advanced Module features, read Rack's engine.hpp header file
  // - toJson, fromJson: serialization of internal data
  // - onSampleRateChange: event triggered by a change of sample rate
  // - onReset, onRandomize, onCreate, onDelete: implements special behavior
  // when user clicks these from the context menu
};

void ComputerscareOhPeas::process(const ProcessArgs& args) {
  if (checkCounter > checkPeriod) {
    checkForChange();
    checkCounter = 0;
  }
  checkCounter++;

  int numDivisionsKnobValue = floor(params[NUM_DIVISIONS].getValue());
  int iTranspose =
      floor(numDivisionsKnobValue * params[GLOBAL_TRANSPOSE].getValue());

  if (numDivisionsKnobValue != numDivisions) {
    // what a hack!!!
    if (numDivisionsKnobValue != 0) {
      numDivisions = numDivisionsKnobValue;
      setQuant();
    }
  }
  if (iTranspose != globalTranspose) {
    globalTranspose = iTranspose;
    setQuant();
  }
  const bool mix = mixMode.load();
  int first = 0;
  for (int last = 0; last < numChannels; ++last) {
    auto& raw = outputs[SCALED_OUTPUT + last];
    auto& pitched = outputs[QUANTIZED_OUTPUT + last];
    if (!raw.isConnected() && !pitched.isConnected()) continue;
    if (!mix) first = last;

    // Either jack ends the group. A mono column (including just an offset)
    // contributes to every voice. Shorter poly columns stop at their width.
    int width = 1;
    for (int i = first; i <= last; ++i)
      width = std::max(width, inputs[CHANNEL_INPUT + i].getChannels());
    raw.setChannels(width);
    pitched.setChannels(width);
    float sum[PORT_MAX_CHANNELS] = {};
    bool allUnipolar = true;
    for (int i = first; i <= last; ++i) {
      auto& input = inputs[CHANNEL_INPUT + i];
      int voices = std::max(1, input.getChannels());
      bool unipolar = unipolarGainMode[i];
      allUnipolar &= unipolar;
      float scale = effective(SCALE_VAL + i),
            scaleTrim = effective(SCALE_TRIM + i);
      float base = effective(OFFSET_VAL + i),
            offsetTrim = effective(OFFSET_TRIM + i);
      for (int ch = 0; ch < voices; ++ch) {
        float gain =
            scaleTrim * inputs[SCALE_CV + i].getPolyVoltage(ch) + scale;
        if (unipolar) gain = std::max(gain, 0.f);
        float offset =
            offsetTrim * inputs[OFFSET_CV + i].getPolyVoltage(ch) + base;
        float value = gain * input.getVoltage(ch) + offset;
        // Keep the original post-quantizer clamp for isolated columns.
        if (first != last && unipolar) value = std::max(value, 0.f);
        if (voices == 1) {
          for (int v = 0; v < width; ++v) sum[v] += value;
        } else
          sum[ch] += value;
      }
    }
    for (int ch = 0; ch < width; ++ch) {
      float q = quant.quantizeEven(sum[ch], iTranspose);
      raw.setVoltage(allUnipolar ? std::max(sum[ch], 0.f) : sum[ch], ch);
      pitched.setVoltage(allUnipolar ? std::max(q, 0.f) : q, ch);
    }
    first = last + 1;
  }
}

struct SetQuantizationModeMenuItem : MenuItem {
  ComputerscareOhPeas* peas = nullptr;

  bool mode = true;
  SetQuantizationModeMenuItem(bool evenMode) { mode = evenMode; }
  void doAction() { peas->evenQuantizeMode = mode; }
  void step() override {
    rightText = CHECKMARK(peas->evenQuantizeMode == mode);
    MenuItem::step();
  }
};
namespace {
using Peas = ComputerscareOhPeas;
using PeasRanges = Peas::Ranges;

template <typename Value, void (Peas::*Apply)(const Value&)>
struct PeasChange : history::ModuleAction {
  Value before, after;
  void apply(const Value& value) {
    if (auto* m = dynamic_cast<Peas*>(APP->engine->getModule(moduleId)))
      (m->*Apply)(value);
  }
  void undo() override { apply(before); }
  void redo() override { apply(after); }
  static void record(Peas* m, const char* label, const Value& oldValue,
                     const Value& newValue) {
    if (oldValue == newValue) return;
    auto* change = new PeasChange;
    change->name = label;
    change->moduleId = m->id;
    change->before = oldValue;
    change->after = newValue;
    (m->*Apply)(newValue);
    APP->history->push(change);
  }
};
using PeasRangeChange = PeasChange<PeasRanges, &Peas::applyRanges>;

struct PeasRangeGroup {
  int start, step, count;
  PeasRanges withRange(Peas* m, int d) const {
    auto result = m->ranges();
    for (int i = 0; i < count; i++) result[start + i * step] = d;
    return result;
  }
  std::string label(Peas* m) const {
    auto values = m->ranges();
    int d = values[start];
    for (int i = 1; i < count; i++)
      if (values[start + i * step] != d) return "Mixed";
    return rangeLabel(d);
  }
  void append(Menu* menu, Peas* m) const {
    auto group = *this;
    for (int d : peasDivisors)
      menu->addChild(createCheckMenuItem(
          rangeLabel(d), "",
          [=] { return m->ranges() == group.withRange(m, d); },
          [=] {
            PeasRangeChange::record(m, "change Oh Peas knob range", m->ranges(),
                                    group.withRange(m, d));
          }));
  }
};
template <class Base>
struct PeasKnob : Base {
  void appendContextMenu(Menu* menu) override {
    Base::appendContextMenu(menu);
    auto* m = dynamic_cast<Peas*>(this->module);
    if (!m) return;
    PeasRangeGroup group{this->paramId - Peas::SCALE_TRIM, 1, 1};
    menu->addChild(new MenuSeparator);
    menu->addChild(createSubmenuItem("Range", group.label(m),
                                     [=](Menu* sub) { group.append(sub, m); }));
  }
};
void peasRangeMenus(Menu* menu, Peas* m) {
  menu->addChild(createSubmenuItem("Range Presets", "", [m](Menu* sub) {
    struct Preset {
      const char* name;
      int scaleCV, scale, offsetCV, offset;
    };
    static const Preset presets[] = {{"Standard", 1, 1, 1, 1},
                                     {"Gate → Pitch", 10, 20, 10, 10},
                                     {"Pitch Modulation", 100, 1, 100, 100},
                                     {"10 V VCA", 10, 10, 1, 1}};
    for (auto preset : presets) {
      PeasRanges values;
      const int rows[] = {preset.scaleCV, preset.scale, preset.offsetCV,
                          preset.offset};
      for (size_t i = 0; i < values.size(); i++)
        values[i] = rows[i / numChannels];
      sub->addChild(createCheckMenuItem(
          preset.name, "", [=] { return m->ranges() == values; },
          [=] {
            PeasRangeChange::record(m, "apply Oh Peas range preset",
                                    m->ranges(), values);
          }));
    }
  }));
  for (bool byRow : {true, false}) {
    menu->addChild(createSubmenuItem(
        byRow ? "Set Knob" : "Set Channel", "", [=](Menu* sub) {
          static const char* rows[] = {"Range CV", "Range", "Offset CV",
                                       "Offset"};
          for (int i = 0; i < 4; i++) {
            PeasRangeGroup group{byRow ? i * numChannels : i,
                                 byRow ? 1 : numChannels, 4};
            sub->addChild(createSubmenuItem(
                byRow ? rows[i] : "Channel " + std::to_string(i + 1),
                group.label(m),
                [=](Menu* choices) { group.append(choices, m); }));
          }
        }));
  }
}
}  // namespace
using PeasTF2 = computerscare::FormulaField<ComputerscareOhPeas>;
struct PeasSmallDisplay : SmallLetterDisplay {
  ComputerscareOhPeas* module = nullptr;
  int type = 0;
  PeasSmallDisplay(int t) {
    type = t;
    SmallLetterDisplay();
  };
  void draw(const DrawArgs& args) {
    // this->setNumDivisionsString();
    if (module) {
      if (type == 0) {
        std::string transposeString = (module->globalTranspose > 0 ? "+" : "") +
                                      std::to_string(module->globalTranspose);
        value = transposeString;
      } else {
        std::string numDivisionsDisplay = std::to_string(module->numDivisions);
        value = numDivisionsDisplay;
      }

    } else {
      value = std::to_string((random::u32() % 24) + 1);
    }
    SmallLetterDisplay::draw(args);
  }
};

void quantizationModeMenuItemAdd(ComputerscareOhPeas* peas, Menu* menu,
                                 bool evenMode, std::string label) {
  SetQuantizationModeMenuItem* menuItem =
      new SetQuantizationModeMenuItem(evenMode);
  menuItem->text = label;
  menuItem->peas = peas;
  menu->addChild(menuItem);
}
// Like Sloly Pit's route blocks, keep the skew fixed while patching.
struct PeasMixBlocks : widget::TransparentWidget {
  ComputerscareOhPeas* peas = nullptr;
  Vec centers[Peas::NUM_OUTPUTS];

  template <class Visit>
  void forEachMix(Visit visit) {
    if (!peas || !peas->mixMode.load()) return;
    int first = 0;
    for (int last = 0; last < numChannels; ++last) {
      if (!peas->outputs[Peas::SCALED_OUTPUT + last].isConnected() &&
          !peas->outputs[Peas::QUANTIZED_OUTPUT + last].isConnected())
        continue;
      if (last > first) visit(first, last);
      first = last + 1;
    }
  }
  void draw(const DrawArgs& args) override {
    forEachMix([&](int first, int last) {
      auto* vg = args.vg;
      // Leave the printed Quantized label clear between the two rows.
      for (int row : {Peas::SCALED_OUTPUT, Peas::QUANTIZED_OUTPUT}) {
        const Vec a = centers[row + first];
        const Vec b = centers[row + last];
        const bool raw = row == Peas::SCALED_OUTPUT;
        const float top = a.y - (raw ? 17.f : 12.f);
        const float bottom = a.y + (raw ? 15.f : 11.f);
        nvgBeginPath(vg);
        nvgMoveTo(vg, a.x - 14.5f, top);
        nvgLineTo(vg, b.x + 12.f, top + (raw ? 1.5f : -1.f));
        nvgLineTo(vg, b.x + 14.5f, bottom - 1.f);
        nvgLineTo(vg, a.x - 12.5f, bottom);
        nvgClosePath(vg);
        nvgFillColor(vg, first ? nvgRGBA(0x24, 0x86, 0x73, 0xc8)
                               : nvgRGBA(0x24, 0xc9, 0xa6, 0xb0));
        nvgFill(vg);
      }
    });
  }
};
struct ComputerscareOhPeasWidget : ModuleWidget {
  float randAmt = 0.f;

  ComputerscareOhPeasWidget(ComputerscareOhPeas* module) {
    setModule(module);
    // setPanel(APP->window->loadSvg(asset::plugin(pluginInstance,
    // "res/panels/ComputerscareOhPeasPanel.svg")));
    box.size = Vec(9 * 15, 380);
    {
      ComputerscareSVGPanel* panel = new ComputerscareSVGPanel();
      panel->box.size = box.size;
      panel->setBackground(APP->window->loadSvg(asset::plugin(
          pluginInstance, "res/panels/ComputerscareOhPeasPanel.svg")));

      // module->panelRef = panel;

      addChild(panel);
    }
    auto* blocks = new PeasMixBlocks;
    blocks->peas = module;
    blocks->box.size = box.size;
    addChild(blocks);
    double x = 1;
    double y = 7;
    // double dy = 18.4;
    double dx = 9.95;
    double xx;
    double yy = 18;
    addParam(createParam<MediumSnapKnob>(mm2px(Vec(11, yy - 2)), module,
                                         ComputerscareOhPeas::NUM_DIVISIONS));

    addParam(createParam<SmoothKnob>(mm2px(Vec(21, yy - 2)), module,
                                     ComputerscareOhPeas::GLOBAL_TRANSPOSE));

    textFieldTemp = createWidget<PeasTF2>(mm2px(Vec(x, y + 24)));
    textFieldTemp->module = module;
    if (module)
      textFieldTemp->sync();
    else
      textFieldTemp->text = "2212221";
    textFieldTemp->box.size = mm2px(Vec(44, 7));
    textFieldTemp->multiline = false;
    textFieldTemp->color = nvgRGB(0xC0, 0xE7, 0xDE);
    addChild(textFieldTemp);

    ndd = new PeasSmallDisplay(1);
    ndd->module = module;
    ndd->box.pos = mm2px(Vec(2, yy));
    ndd->box.size = mm2px(Vec(9, 7));
    ndd->value = "";
    ndd->baseColor = COLOR_COMPUTERSCARE_LIGHT_GREEN;
    addChild(ndd);

    transposeDisplay = new PeasSmallDisplay(0);
    transposeDisplay->module = module;

    transposeDisplay->box.pos = mm2px(Vec(30, yy));
    transposeDisplay->box.size = mm2px(Vec(11, 7));
    transposeDisplay->letterSpacing = 2.f;
    transposeDisplay->value = "";
    transposeDisplay->baseColor = COLOR_COMPUTERSCARE_LIGHT_GREEN;
    addChild(transposeDisplay);

    for (int i = 0; i < numChannels; i++) {
      xx = x + dx * i + randAmt * (2 * random::uniform() - .5);
      y += randAmt * (random::uniform() - .5);
      addInput(createInput<JackLargePointingDown>(
          mm2px(Vec(xx, y - 0.8)), module,
          ComputerscareOhPeas::CHANNEL_INPUT + i));

      addParam(createParam<PeasKnob<SmallKnob>>(
          mm2px(Vec(xx + 2, y + 34)), module,
          ComputerscareOhPeas::SCALE_TRIM + i));

      addInput(createInput<JackLargePointingDown>(
          mm2px(Vec(xx, y + 40)), module, ComputerscareOhPeas::SCALE_CV + i));

      addParam(createParam<PeasKnob<SmoothKnob>>(
          mm2px(Vec(xx, y + 50)), module, ComputerscareOhPeas::SCALE_VAL + i));

      addParam(createParam<PeasKnob<ComputerscareDotKnob>>(
          mm2px(Vec(xx + 2, y + 64)), module,
          ComputerscareOhPeas::OFFSET_TRIM + i));

      addInput(createInput<JackLargePointingDown>(
          mm2px(Vec(xx, y + 70)), module, ComputerscareOhPeas::OFFSET_CV + i));

      addParam(createParam<PeasKnob<SmoothKnob>>(
          mm2px(Vec(xx, y + 80)), module, ComputerscareOhPeas::OFFSET_VAL + i));

      auto* raw = createOutput<JackLargeOutlinePointingUp>(
          mm2px(Vec(xx, y + 93)), module,
          ComputerscareOhPeas::SCALED_OUTPUT + i);
      addOutput(raw);

      auto* pitched = createOutput<JackLargePointingDown>(
          mm2px(Vec(xx + 1, y + 108)), module,
          ComputerscareOhPeas::QUANTIZED_OUTPUT + i);
      addOutput(pitched);
      blocks->centers[Peas::SCALED_OUTPUT + i] = raw->box.getCenter();
      blocks->centers[Peas::QUANTIZED_OUTPUT + i] = pitched->box.getCenter();
    }
    peas = module;
  }

  ComputerscareOhPeas* peas = nullptr;
  PeasTF2* textFieldTemp = nullptr;
  SmallLetterDisplay* trimPlusMinus = nullptr;
  PeasSmallDisplay* ndd = nullptr;
  PeasSmallDisplay* transposeDisplay = nullptr;
  void scaleItemAdd(ComputerscareOhPeas* peas, Menu* menu, std::string scale,
                    std::string label);
  void appendContextMenu(Menu* menu) override;
};
struct SetScaleMenuItem : MenuItem {
  ComputerscareOhPeas* peas = nullptr;
  ComputerscareOhPeasWidget* peasWidget = nullptr;
  std::string scale = "221222";
  SetScaleMenuItem(std::string scaleInput) { scale = scaleInput; }

  void onAction(const event::Action& e) override {
    peasWidget->textFieldTemp->replaceFormula(scale);
  }
};
struct SetGainModeMenuItem : MenuItem {
  ComputerscareOhPeas* peas = nullptr;
  int channel = 0;
  bool enabled = false;

  void onAction(const event::Action& e) override {
    peas->unipolarGainMode[channel] = enabled;
  }

  void step() override {
    rightText = CHECKMARK(peas->unipolarGainMode[channel] == enabled);
    MenuItem::step();
  }
};
struct SetAllGainModesMenuItem : MenuItem {
  ComputerscareOhPeas* peas = nullptr;
  bool enabled = false;

  void onAction(const event::Action& e) override {
    for (int i = 0; i < numChannels; i++) {
      peas->unipolarGainMode[i] = enabled;
    }
  }
};
void ComputerscareOhPeasWidget::scaleItemAdd(ComputerscareOhPeas* peas,
                                             Menu* menu, std::string scale,
                                             std::string label) {
  SetScaleMenuItem* menuItem = new SetScaleMenuItem(scale);
  menuItem->text = label;
  menuItem->peas = peas;
  menuItem->peasWidget = this;
  menu->addChild(menuItem);
}
void ComputerscareOhPeasWidget::appendContextMenu(Menu* menu) {
  ComputerscareOhPeas* peas = dynamic_cast<ComputerscareOhPeas*>(this->module);
  if (!peas) return;

  MenuLabel* spacerLabel = new MenuLabel();
  menu->addChild(spacerLabel);

  menu->addChild(createCheckMenuItem(
      "Mix Mode", "", [peas] { return peas->mixMode.load(); },
      [peas] { peas->mixMode = !peas->mixMode.load(); }));
  menu->addChild(createSubmenuItem("Gain Mode", "", [=](Menu* submenu) {
    auto* allBipolarItem = new SetAllGainModesMenuItem();
    allBipolarItem->text = "Set All To Bipolar";
    allBipolarItem->peas = peas;
    allBipolarItem->enabled = false;
    submenu->addChild(allBipolarItem);

    auto* allUnipolarItem = new SetAllGainModesMenuItem();
    allUnipolarItem->text = "Set All To Unipolar";
    allUnipolarItem->peas = peas;
    allUnipolarItem->enabled = true;
    submenu->addChild(allUnipolarItem);

    submenu->addChild(new MenuSeparator());

    for (int i = 0; i < numChannels; i++) {
      submenu->addChild(construct<MenuLabel>(
          &MenuLabel::text, "Column " + std::to_string(i + 1)));

      auto* normalItem = new SetGainModeMenuItem();
      normalItem->text = "Bipolar";
      normalItem->peas = peas;
      normalItem->channel = i;
      normalItem->enabled = false;
      submenu->addChild(normalItem);

      auto* vcaItem = new SetGainModeMenuItem();
      vcaItem->text = "VCA Mode (Unipolar Gain)";
      vcaItem->peas = peas;
      vcaItem->channel = i;
      vcaItem->enabled = true;
      submenu->addChild(vcaItem);

      if (i < numChannels - 1) {
        submenu->addChild(new MenuSeparator());
      }
    }
  }));

  menu->addChild(new MenuSeparator);
  peasRangeMenus(menu, peas);
  menu->addChild(new MenuSeparator);
  menu->addChild(createSubmenuItem("Scale Presets", "", [=](Menu* submenu) {
    scaleItemAdd(peas, submenu, "221222", "Major");
    scaleItemAdd(peas, submenu, "212212", "Natural Minor");
    scaleItemAdd(peas, submenu, "2232", "Major Pentatonic");
    scaleItemAdd(peas, submenu, "3223", "Minor Pentatonic");
    scaleItemAdd(peas, submenu, "32113", "Blues");
    scaleItemAdd(peas, submenu, "11111111111", "Chromatic");
    scaleItemAdd(peas, submenu, "212213", "Harmonic Minor");
    scaleItemAdd(peas, submenu, "22222", "Whole-Tone");
    scaleItemAdd(peas, submenu, "2121212", "Whole-Half Diminished");
    submenu->addChild(new MenuSeparator());
    scaleItemAdd(peas, submenu, "43", "Major Triad");
    scaleItemAdd(peas, submenu, "34", "Minor Triad");
    scaleItemAdd(peas, submenu, "33", "Diminished Triad");
    scaleItemAdd(peas, submenu, "434", "Major 7 Tetrachord");
    scaleItemAdd(peas, submenu, "433", "Dominant 7 Tetrachord");
    scaleItemAdd(peas, submenu, "343", "Minor 7 Tetrachord");
    scaleItemAdd(peas, submenu, "334", "Minor 7 b5 Tetrachord");
  }));
}

// Specify the Module and ModuleWidget subclass, human-readable
// author name for categorization per plugin, module slug (should never
// change), human-readable module name, and any number of tags
// (found in `include/tags.hpp`) separated by commas.

// Model *modelComputerscareDebug = createModel<ComputerscareDebug,
// ComputerscareDebugWidget>("computerscare-debug");

Model* modelComputerscareOhPeas =
    createModel<ComputerscareOhPeas, ComputerscareOhPeasWidget>(
        "computerscare-ohpeas");
