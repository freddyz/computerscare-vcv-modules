#include "Computerscare.hpp"
#include "components/WarpedButton.hpp"
#include "dtpulse.hpp"

namespace {
struct ScalePreset {
  const char* name;
  const char* intervals;
};
constexpr ScalePreset scales[] = {
    {"Major", "221222"},
    {"Natural Minor", "212212"},
    {"Major Pentatonic", "2232"},
    {"Minor Pentatonic", "3223"},
    {"Blues", "32113"},
    {"Chromatic", "11111111111"},
    {"Harmonic Minor", "212213"},
    {"Whole-Tone", "22222"},
    {"Whole-Half Diminished", "2121212"},
    {"Major Triad", "43"},
    {"Minor Triad", "34"},
    {"Diminished Triad", "33"},
    {"Major 7 Tetrachord", "434"},
    {"Dominant 7 Tetrachord", "433"},
    {"Minor 7 Tetrachord", "343"},
    {"Minor 7 b5 Tetrachord", "334"},
};
// Preserve the original knob positions. A 2 V source ramp gives a 1 V
// span at the default position (1) and a 10 V span at full scale (2).
struct ScaleQuantity : ParamQuantity {
  static float gain(float position) {
    return std::copysign((std::pow(9.f, std::abs(position)) - 1.f) / 16.f,
                         position);
  }
  float getDisplayValue() override { return gain(getValue()); }
  void setDisplayValue(float value) override {
    setValue(std::copysign(std::log1p(16.f * std::abs(value)) / std::log(9.f),
                           value));
  }
};

struct MegaHorse : ComputerscarePolyModule {
  enum {
    BPM,
    RATIO,
    POLY,
    GATE,
    VARY,
    GAIN,
    OFFSET,
    QUANT,
    SCALE,
    ENUMS(MAIN, 3),
    ENUMS(TRIM, 3),
    ENUMS(SPREAD, 3),
    ENUMS(EXTRA_CONTROLS, 12),
    PARAMS
  };
  enum { CLOCK, ENUMS(CV, 3), INPUTS };
  enum { CLOCK_OUT, RHYTHM, ENUMS(LAYER, 15), OUTPUTS };
  // Keep the original three parameter IDs for Motif.
  static int control(int layer, int param) {
    return layer == 0 ? param
                      : EXTRA_CONTROLS + 3 * (layer - 1) + (param - GAIN);
  }
  struct Voice {
    int step[5] = {};
    dsp::PulseGenerator gate, eoc[5];
  };
  Voice voices[16];
  float gainPosition[5] = {}, span[5] = {};
  dsp::SchmittTrigger edge;
  dsp::PulseGenerator clockPulse;
  double phase = 0, elapsed = 0;
  float period = .5f;
  bool measured = false;
  int subdivision = 0, division = 0;
  std::vector<Quantizer> quantizers;

  MegaHorse() {
    config(PARAMS, INPUTS, OUTPUTS, 0);
    configParam(BPM, 20, 300, 120, "Internal tempo", " BPM");
    configSwitch(RATIO, -7, 7, 0, "Clock output",
                 {"/8", "/7", "/6", "/5", "/4", "/3", "/2", "x1", "x2", "x3",
                  "x4", "x5", "x6", "x7", "x8"});
    auto poly =
        configSwitch(POLY, 0, 16, 0, "Polyphony", polyChannelLabels(true));
    poly->randomizeEnabled = false;
    poly->resetEnabled = false;
    polyChannels = 1;
    configParam(GATE, 0, 1, .5, "Gate length", "%", 0, 100);
    configParam(VARY, 0, 1, 0, "Gate length variation", "%", 0, 100);
    std::vector<std::string> labels;
    for (auto s : scales) {
      labels.push_back(s.name);
      quantizers.emplace_back(s.intervals, 12, 0);
    }
    configSwitch(SCALE, 0, labels.size() - 1, 0, "Shared scale", labels);
    configInput(CLOCK, "External clock");
    configOutput(CLOCK_OUT, "Clock");
    configOutput(RHYTHM, "Motif rhythm");
    configParam(MAIN, 0, 10, 0, "Pattern");
    configParam(MAIN + 1, 2, 64, 8, "Length")->snapEnabled = true;
    configParam(MAIN + 2, 0, 1, .5, "Density", "%", 0, 100);
    for (int i = 0; i < 3; i++) {
      std::string name = paramQuantities[MAIN + i]->name;
      configInput(CV + i, name + " CV");
      configParam(TRIM + i, -1, 1, 0, name + " CV trim");
      configParam(SPREAD + i, -1, 1, 0, name + " poly spread");
    }
    const std::string names[] = {"Motif", "Phrase", "Section", "Movement",
                                 "Work"};
    for (int i = 0; i < 5; i++) {
      configParam<ScaleQuantity>(control(i, GAIN), -2, 2, 1,
                                 names[i] + " CV scale");
      configParam(control(i, OFFSET), -10, 10, 0, names[i] + " CV offset",
                  " V");
      configSwitch(control(i, QUANT), 0, 1, 0, "Quantize " + names[i],
                   {"Off", "On"});
      configOutput(LAYER + i * 3, names[i] + " CV1");
      configOutput(LAYER + i * 3 + 1, names[i] + " CV2");
      configOutput(LAYER + i * 3 + 2, names[i] + " end of cycle");
    }
  }
  bool tick(float dt) {
    bool external = inputs[CLOCK].isConnected();
    elapsed += dt;
    bool advance = false;
    if (external) {
      advance = edge.process(inputs[CLOCK].getVoltage());
      if (advance) {
        if (measured)
          period = elapsed;
        else
          period = 60.f / params[BPM].getValue();
        measured = true;
        elapsed = 0;
      }
    } else {
      measured = false;
      edge.reset();
      period = 60.f / params[BPM].getValue();
      phase += dt / period;
      advance = phase >= 1;
      if (advance) phase -= 1;
      elapsed = phase * period;
    }
    int ratio = std::round(params[RATIO].getValue());
    if (advance) {
      subdivision = 1;
      if (ratio >= 0 || division == 0) clockPulse.trigger();
      division = (division + 1) % std::max(1, 1 - ratio);
    } else if (subdivision > 0 && subdivision <= ratio &&
               elapsed >= period * subdivision / (ratio + 1)) {
      clockPulse.trigger();
      subdivision++;
    }
    outputs[CLOCK_OUT].setVoltage(clockPulse.process(dt) ? 10 : 0);
    return advance;
  }
  void checkPoly() override {
    polyChannelsKnobSetting = std::round(params[POLY].getValue());
    int channels = polyChannelsKnobSetting;
    if (!channels) {
      channels = 1;
      for (auto& input : inputs)
        channels = std::max(channels, input.getChannels());
    }
    polyChannels = channels;
  }
  void process(const ProcessArgs& args) override {
    bool advance = tick(args.sampleTime);
    checkPoly();
    for (int i = RHYTHM; i < OUTPUTS; i++) outputs[i].setChannels(polyChannels);
    for (int i = 0; i < 5; ++i) {
      float position = params[control(i, GAIN)].getValue();
      if (position != gainPosition[i]) {
        gainPosition[i] = position;
        span[i] = 2.f * ScaleQuantity::gain(position);
      }
    }
    for (int c = 0; c < polyChannels; c++) {
      auto& v = voices[c];
      int length =
          clamp((int)std::round(params[MAIN + 1].getValue() +
                                6.2f * inputs[CV + 1].getPolyVoltage(c) *
                                    params[TRIM + 1].getValue() +
                                c * params[SPREAD + 1].getValue()),
                2, 64);
      if (advance) {
        float base = params[GATE].getValue();
        float fraction =
            base * (1 + params[VARY].getValue() * (2 * random::uniform() - 1));
        v.gate.reset();
        v.gate.trigger(std::max(.001f, period * std::min(.95f, fraction)));
      }
      outputs[RHYTHM].setVoltage(v.gate.process(args.sampleTime) ? 10 : 0, c);
      // Temporary counter cascade. Each wrap advances the next layer.
      bool carry = advance;
      for (int i = 0; i < 5; i++) {
        if (carry) {
          carry = ++v.step[i] >= length;
          if (carry) {
            v.step[i] = 0;
            v.eoc[i].trigger();
          }
        }
        float cv = params[control(i, OFFSET)].getValue() +
                   span[i] * std::min(v.step[i], length - 1) / (length - 1);
        if (params[control(i, QUANT)].getValue() > .5f) {
          // A tiny negative offset can round the fractional part up to 1.
          float octave = std::floor(cv);
          auto& scale = quantizers[std::round(params[SCALE].getValue())];
          cv = octave +
               scale.findEvenSpacingImpure(std::min(cv - octave, .99999994f));
        }
        int out = LAYER + 3 * i;
        outputs[out].setVoltage(cv, c);
        outputs[out + 1].setVoltage(cv, c);
        outputs[out + 2].setVoltage(v.eoc[i].process(args.sampleTime) ? 10 : 0,
                                    c);
      }
    }
  }
};

struct LengthKnob : MediumDotSnapKnob {
  SmallLetterDisplay digits;
  LengthKnob() {
    digits.box.size = box.size;
    digits.textAlign = NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE;
    digits.textColor = COLOR_COMPUTERSCARE_LIGHT_GREEN;
    digits.fontSize = 21;
    digits.letterSpacing = .5f;
    digits.breakRowWidth = box.size.x;
    digits.textOffset = Vec(-6.f, box.size.y * .5f - 11.f);
  }
  void draw(const DrawArgs& args) override {
    MediumDotSnapKnob::draw(args);
    auto* q = getParamQuantity();
    digits.value = std::to_string(q ? (int)std::round(q->getValue()) : 8);
    digits.draw(args);
  }
};

struct QuantButton : app::Switch {
  struct Face : computerscare::WarpedButton {
    bool pressed = false;
    std::string label() override { return "Quant"; }
    bool isPressed() override { return pressed; }
    bool fitLabel() const override { return true; }
  } face;

  QuantButton() {
    box.size = Vec(38, 21);
    face.configure(box.size.x, box.size.y, 3.f, 2.f, 1.2f, 71);
    face.faceColor = nvgRGB(36, 201, 166);
    face.centerLabel = true;
    face.textSize = 14.f;
  }
  void draw(const DrawArgs& args) override {
    auto* q = getParamQuantity();
    face.pressed = q && q->getValue() > .5f;
    face.draw(args);
  }
};

struct MegaHorseWidget : ModuleWidget {
  using M = MegaHorse;
  MegaHorseWidget(M* m) {
    setModule(m);
    box.size = Vec(345, 380);
    auto panel = new ComputerscareSVGPanel();
    panel->box.size = box.size;
    panel->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareMegaHorsePanel.svg")));
    addChild(panel);
    auto knob = [&](float x, float y, int id) {
      addParam(createParamCentered<SmallKnob>(Vec(x, y), m, id));
    };
    auto output = [&](float x, float y, int id) {
      addOutput(createOutputCentered<JackSmallPointingUp>(Vec(x, y), m, id));
    };
    knob(21, 72, M::BPM);
    addInput(
        createInputCentered<JackSmallPointingDown>(Vec(52, 72), m, M::CLOCK));
    addParam(createParamCentered<SmallDotSnapKnob>(Vec(83, 72), m, M::RATIO));
    output(114, 72, M::CLOCK_OUT);
    for (int i = 0; i < 3; i++) {
      float y = 136 + i * 65;
      if (i == 1)
        addParam(createParamCentered<LengthKnob>(Vec(26, y), m, M::MAIN + i));
      else
        addParam(createParamCentered<SmoothKnob>(Vec(26, y), m, M::MAIN + i));
      knob(59, y, M::TRIM + i);
      addInput(
          createInputCentered<JackSmallPointingDown>(Vec(86, y), m, M::CV + i));
      addParam(
          createParamCentered<ScrambleKnob>(Vec(116, y), m, M::SPREAD + i));
    }
    knob(26, 337, M::GATE);
    knob(68, 337, M::VARY);
    output(110, 337, M::RHYTHM);
    addChild(new PolyOutputChannelsWidget(Vec(252, 5), m, M::POLY));
    for (int i = 0; i < 5; i++) {
      float y = 78 + 65 * i;
      knob(157, y, M::control(i, M::GAIN));
      knob(190, y, M::control(i, M::OFFSET));
      addParam(createParamCentered<QuantButton>(Vec(225, y), m,
                                                M::control(i, M::QUANT)));
      for (int j = 0; j < 3; j++) output(259 + 31 * j, y, M::LAYER + 3 * i + j);
    }
  }
  void appendContextMenu(Menu* menu) override {
    auto m = getModule<M>();
    if (!m) return;
    auto q = m->getParamQuantity(M::SCALE);
    menu->addChild(new MenuSeparator);
    menu->addChild(createSubmenuItem(
        "Shared scale", q->getDisplayValueString(), [q](Menu* sub) {
          int i = 0;
          for (auto s : scales) {
            sub->addChild(createCheckMenuItem(
                s.name, "", [q, i] { return q->getValue() == i; },
                [q, i] { q->setValue(i); }));
            i++;
          }
        }));
  }
};
}  // namespace
Model* modelComputerscareMegaHorse =
    createModel<MegaHorse, MegaHorseWidget>("computerscare-mega-horse");
