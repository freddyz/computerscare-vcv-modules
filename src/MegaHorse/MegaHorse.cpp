#include "Computerscare.hpp"
#include "ComputerscareTypeface.hpp"
#include "ModuleHistory.hpp"
#include "Rate.hpp"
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

// Store the displayed ratio so adding intermediate speeds preserves patches.
struct RateQuantity : SwitchQuantity {
  std::atomic<int> preset{megahorse::Basic};

  void configure(int index) {
    auto& set = megahorse::sets[index];
    minValue = -set.unity;
    maxValue = set.unity;
    labels.clear();
    for (auto r : set.rates) labels.push_back(r.label());
    preset.store(index);
  }
  megahorse::Ratio speed(float value) const {
    auto& set = megahorse::sets[preset.load()];
    return set.rates[set.unity +
                     clamp(int(std::round(value)), -set.unity, set.unity)];
  }
  void choose(int index) {
    auto old = speed(getValue());
    auto& set = megahorse::sets[index];
    int position = set.nearest(old) - set.unity;
    configure(index);
    setImmediateValue(position);
  }
  void reset() override {
    configure(megahorse::Basic);
    SwitchQuantity::reset();
  }
  json_t* toJson() override {
    auto* root = SwitchQuantity::toJson();
    json_object_set_new(root, "set",
                        json_string(megahorse::sets[preset.load()].name));
    json_object_set_new(root, "ratio",
                        json_string(getDisplayValueString().c_str()));
    return root;
  }
  void fromJson(json_t* root) override {
    const char* name = json_string_value(json_object_get(root, "set"));
    int index = megahorse::Ratios;
    for (int i = 0; name && i < megahorse::setCount; i++)
      if (std::string(name) == megahorse::sets[i].name) index = i;
    configure(index);
    const char* label = json_string_value(json_object_get(root, "ratio"));
    if (!name && !label) {
      // The first prototype stored only a 23-position switch index.
      static const char* original[] = {"/16", "/12", "/8",  "/6",  "/5",  "/4",
                                       "/3",  "/2",  "2/3", "3/4", "4/5", "x1",
                                       "5/4", "4/3", "3/2", "x2",  "x3",  "x4",
                                       "x5",  "x6",  "x8",  "x12", "x16"};
      int i = std::round(json_number_value(json_object_get(root, "value")));
      if (i >= 0 && i < 23) label = original[i];
    }
    if (label)
      setDisplayValueString(label);
    else
      SwitchQuantity::fromJson(root);
  }
};
struct MegaHorse : ComputerscarePolyModule {
  static constexpr int lanes = 4;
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
    ENUMS(RATE, lanes),
    ENUMS(SECOND_CV, 3 * lanes),
    ENUMS(CHANNEL, 11 * (lanes - 1)),
    ENUMS(LANE_SCALE, lanes - 1),
    PARAMS
  };
  enum {
    CLOCK,
    ENUMS(CV, 3),
    ENUMS(LANE_CLOCK, lanes),
    ENUMS(MOD, 3 * (lanes - 1)),
    INPUTS
  };
  enum {
    CLOCK_OUT,
    RHYTHM,
    ENUMS(LAYER, 15),
    ENUMS(EXTRA_RHYTHM, lanes - 1),
    OUTPUTS
  };

  // Preserve the prototype's IDs for the shared controls, first lane and
  // first four CV pairs. Leave the retired fifth layer's IDs unused.
  static int laneParam(int lane, int id) {
    if (!lane) return id;
    return CHANNEL + 11 * (lane - 1) +
           (id == GATE || id == VARY ? id - GATE : 2 + id - MAIN);
  }
  static int cvParam(int lane, int cv, int id) {
    if (cv) return SECOND_CV + lane * 3 + id - GAIN;
    return lane ? EXTRA_CONTROLS + (lane - 1) * 3 + id - GAIN : id;
  }
  static int modInput(int lane, int i) {
    return lane ? MOD + 3 * (lane - 1) + i : CV + i;
  }
  static int rhythm(int lane) {
    return lane ? EXTRA_RHYTHM + lane - 1 : RHYTHM;
  }

  struct Beat {
    bool edge;
    double phase;
    double period;
  };
  struct InputClock {
    dsp::SchmittTrigger trigger;
    double elapsed = 0, period = 0;
    bool started = false;

    Beat process(float voltage, double dt, double fallback) {
      elapsed += dt;
      bool edge = trigger.process(voltage, .1f, 1.f);
      if (edge) {
        period = started ? elapsed : fallback;
        elapsed = 0;
        started = true;
      }
      return {edge, started ? elapsed / period : 0.,
              started ? period : fallback};
    }
  };
  struct Voice {
    int step = 0;
    dsp::PulseGenerator gate, eoc;
  };
  struct Lane {
    InputClock input;
    megahorse::RateClock clock;
    Voice voices[16];
    uint64_t inputBeats = 0;
    bool patched = false;
    float gainPosition[2] = {}, span[2] = {};
  };
  Lane lane[lanes];
  RateQuantity* rateKnobs[lanes];
  static int scaleId(int l) { return l == 0 ? SCALE : LANE_SCALE + l - 1; }
  void paramsFromJson(json_t* root) override {
    ComputerscarePolyModule::paramsFromJson(root);
    // Older patches have only the original shared scale.
    size_t i;
    json_t* item;
    bool sharedScale = true;
    json_array_foreach(root, i, item) {
      int id = json_integer_value(json_object_get(item, "id"));
      if (id == LANE_SCALE) sharedScale = false;
      // Rack restores only numeric values, skipping ParamQuantity::fromJson.
      if (id >= RATE && id < RATE + lanes) rateKnobs[id - RATE]->fromJson(item);
    }
    if (!sharedScale) return;
    for (int l = 1; l < lanes; ++l)
      params[scaleId(l)].setValue(params[SCALE].getValue());
  }
  InputClock master;
  double phase = 0;
  bool patched = false;
  uint64_t masterBeats = 0;
  megahorse::RateClock outputClock;
  dsp::PulseGenerator clockPulse;
  std::vector<Quantizer> quantizers;

  MegaHorse() {
    config(PARAMS, INPUTS, OUTPUTS, 0);
    configParam(BPM, 20, 300, 120, "Internal tempo", " BPM");
    std::vector<std::string> outputRates;
    for (int i = 16; i >= 2; --i)
      outputRates.push_back("/" + std::to_string(i));
    for (int i = 1; i <= 16; ++i)
      outputRates.push_back("x" + std::to_string(i));
    configSwitch(RATIO, -15, 15, 0, "Clock output rate", outputRates);
    auto poly =
        configSwitch(POLY, 0, 16, 0, "Polyphony", polyChannelLabels(true));
    poly->randomizeEnabled = false;
    poly->resetEnabled = false;
    polyChannels = 1;
    std::vector<std::string> labels;
    for (auto s : scales) {
      labels.push_back(s.name);
      quantizers.emplace_back(s.intervals, 12, 0);
    }
    configInput(CLOCK, "Master clock");
    configOutput(CLOCK_OUT, "Clock");
    for (int l = 0; l < lanes; ++l) {
      std::string name = "Lane " + std::to_string(l + 1) + " ";
      configInput(LANE_CLOCK + l, name + "clock (defaults to master)");
      configSwitch(scaleId(l), 0, labels.size() - 1, 0,
                   name + "quantizer scale", labels)
          ->randomizeEnabled = false;
      auto n = megahorse::sets[megahorse::Basic].unity;
      rateKnobs[l] =
          configSwitch<RateQuantity>(RATE + l, -n, n, 0, name + "rate");
      rateKnobs[l]->configure(megahorse::Basic);
      configParam(laneParam(l, GATE), 0, 1, .5, name + "gate length", "%", 0,
                  100);
      configParam(laneParam(l, VARY), 0, 1, .5f, name + "gate length variation",
                  "%", 0, 100);
      configParam(laneParam(l, MAIN), 0, 10, 0, name + "pattern");
      configParam(laneParam(l, MAIN + 1), 2, 64, 8, name + "length")
          ->snapEnabled = true;
      configParam(laneParam(l, MAIN + 2), 0, 1, .5, name + "density", "%", 0,
                  100);
      for (int i = 0; i < 3; i++) {
        auto label = paramQuantities[laneParam(l, MAIN + i)]->name;
        configInput(modInput(l, i), label + " CV");
        configParam(laneParam(l, TRIM + i), -1, 1, 0, label + " CV trim");
        configParam(laneParam(l, SPREAD + i), -1, 1, 0, label + " poly spread");
      }
      for (int i = 0; i < 2; i++) {
        auto cv = name + "CV" + std::to_string(i + 1);
        configParam<ScaleQuantity>(cvParam(l, i, GAIN), -2, 2, 1,
                                   cv + " scale");
        configParam(cvParam(l, i, OFFSET), -10, 10, 0, cv + " offset", " V");
        configSwitch(cvParam(l, i, QUANT), 0, 1, 0, cv + " quantize",
                     {"Off", "On"});
        configOutput(LAYER + 3 * l + i, cv);
      }
      configOutput(LAYER + 3 * l + 2, name + "end of cycle");
      configOutput(rhythm(l), name + "rhythm");
    }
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
    checkPoly();
    const double dt = args.sampleTime;
    const double period = 60. / params[BPM].getValue();
    phase += dt / period;
    bool tick = phase >= 1;
    if (tick) phase -= 1;
    Beat beat{tick, phase, period};
    bool changed = patched != inputs[CLOCK].isConnected();
    if (changed) {
      patched = !patched;
      master = InputClock{};
    }
    if (patched) beat = master.process(inputs[CLOCK].getVoltage(), dt, period);
    int ratio = std::round(params[RATIO].getValue());
    if (changed) {
      outputClock = {};
      masterBeats = 0;
    }
    const auto beatIndex = masterBeats;
    if (beat.edge) ++masterBeats;
    if (outputClock.process(beat.edge, beat.phase,
                            {std::max(1, 1 + ratio), std::max(1, 1 - ratio)},
                            beatIndex))
      clockPulse.trigger();
    outputs[CLOCK_OUT].setVoltage(clockPulse.process(args.sampleTime) ? 10 : 0);
    for (int l = 0; l < lanes; l++) {
      auto& state = lane[l];
      auto& scale = quantizers[std::round(params[scaleId(l)].getValue())];
      auto& input = inputs[LANE_CLOCK + l];
      bool sourceChanged = state.patched != input.isConnected();
      if (sourceChanged) {
        state.patched = input.isConnected();
        state.input = InputClock{};
      }
      Beat source = state.patched
                        ? state.input.process(input.getVoltage(), dt, period)
                        : beat;
      auto speed = rateKnobs[l]->speed(params[RATE + l].getValue());
      if (sourceChanged || (!state.patched && changed)) {
        state.clock = {};
        state.inputBeats = 0;
      }
      auto sourceIndex = state.patched ? state.inputBeats : beatIndex;
      if (state.patched && source.edge) ++state.inputBeats;
      bool advance =
          state.clock.process(source.edge, source.phase, speed, sourceIndex);
      float stepTime = source.period * speed.beats / speed.ticks;
      int out = LAYER + 3 * l;
      outputs[rhythm(l)].setChannels(polyChannels);
      outputs[out + 2].setChannels(polyChannels);
      float offset[2];
      bool quant[2];
      for (int i = 0; i < 2; i++) {
        outputs[out + i].setChannels(polyChannels);
        float position = params[cvParam(l, i, GAIN)].getValue();
        if (position != state.gainPosition[i]) {
          state.gainPosition[i] = position;
          state.span[i] = 2.f * ScaleQuantity::gain(position);
        }
        offset[i] = params[cvParam(l, i, OFFSET)].getValue();
        quant[i] = params[cvParam(l, i, QUANT)].getValue() > .5f;
      }
      for (int c = 0; c < polyChannels; c++) {
        auto& v = state.voices[c];
        int length = clamp(
            (int)std::round(params[laneParam(l, MAIN + 1)].getValue() +
                            6.2f * inputs[modInput(l, 1)].getPolyVoltage(c) *
                                params[laneParam(l, TRIM + 1)].getValue() +
                            c * params[laneParam(l, SPREAD + 1)].getValue()),
            2, 64);
        if (advance) {
          if (++v.step >= length) {
            v.step = 0;
            v.eoc.trigger();
          }
          float fraction = params[laneParam(l, GATE)].getValue();
          float vary = params[laneParam(l, VARY)].getValue();
          if (vary > 0) fraction *= 1 + vary * (2 * random::uniform() - 1);
          v.gate.reset();
          v.gate.trigger(std::max(.001f, stepTime * std::min(.95f, fraction)));
        }
        outputs[rhythm(l)].setVoltage(v.gate.process(args.sampleTime) ? 10 : 0,
                                      c);
        outputs[out + 2].setVoltage(v.eoc.process(args.sampleTime) ? 10 : 0, c);
        const float ramp = float(std::min(v.step, length - 1)) / (length - 1);
        for (int i = 0; i < 2; i++) {
          float cv = offset[i] + state.span[i] * ramp;
          if (quant[i]) {
            float octave = std::floor(cv);
            cv = octave +
                 scale.findEvenSpacingImpure(std::min(cv - octave, .99999994f));
          }
          outputs[out + i].setVoltage(cv, c);
        }
      }
    }
  }
};

struct LengthKnob : MediumDotSnapKnob {
  computerscare::type::Text digits;
  virtual std::string readout(ParamQuantity* q) {
    return std::to_string(q ? (int)std::round(q->getValue()) : 8);
  }
  void draw(const DrawArgs& args) override {
    MediumDotSnapKnob::draw(args);
    const auto& value = digits.get(readout(getParamQuantity()), paramId);
    auto vg = args.vg;
    nvgSave(vg);
    nvgFontFaceId(
        vg, computerscare::type::handle(computerscare::type::Face::Display));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
    nvgTextLetterSpacing(vg, 0);
    float bounds[4];
    nvgFontSize(vg, 18);
    nvgTextBounds(vg, 0, 0, value.c_str(), nullptr, bounds);
    float size =
        18.f * std::min(1.f, 20.f / std::max(1.f, bounds[2] - bounds[0]));
    nvgFontSize(vg, size);
    nvgTextBounds(vg, 0, 0, value.c_str(), nullptr, bounds);
    auto center = box.size * .5f;
    nvgFillColor(vg, COLOR_COMPUTERSCARE_LIGHT_GREEN);
    nvgText(vg, center.x - (bounds[0] + bounds[2]) * .5f,
            center.y + 1 - (bounds[1] + bounds[3]) * .5f, value.c_str(),
            nullptr);
    nvgRestore(vg);
  }
};

struct RateKnob : LengthKnob {
  std::string readout(ParamQuantity* q) override {
    return q ? q->getDisplayValueString() : "x1";
  }
};

struct QuantButton : app::Switch {
  struct Face : computerscare::WarpedButton {
    bool pressed = false;
    std::shared_ptr<window::Font> labelFont() override {
      return computerscare::type::font(computerscare::type::Face::Display);
    }
    std::string displayLabel() override {
      return computerscare::type::alternates(label(), shapeSeed);
    }
    std::string label() override { return "Quant"; }
    bool isPressed() override { return pressed; }
    bool fitLabel() const override { return true; }
  } face;

  QuantButton() {
    box.size = Vec(28, 20);
    face.configure(box.size.x, box.size.y, 3.f, 2.f, 1.2f, 71);
    face.faceColor = nvgRGB(36, 201, 166);
    face.centerLabel = true;
    face.fitPadding = .35f;
    face.textInset = 0.f;
    face.labelHeightScale = 1.45f;
    face.textSize = 19.f;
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
    box.size = Vec(40 + 57.5f * M::lanes, 380);
    auto panel = new ComputerscareSVGPanel();
    panel->box.size = box.size;
    panel->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareMegaHorsePanel.svg")));
    addChild(panel);
    auto knob = [&](float x, float y, int id) {
      addParam(createParamCentered<SmallKnob>(Vec(x, y), m, id));
    };
    auto output = [&](float x, float y, int id) {
      addOutput(createOutputCentered<JackLargePointingUp>(Vec(x, y), m, id));
    };
    knob(99, 24, M::BPM);
    addInput(
        createInputCentered<JackSmallPointingDown>(Vec(124, 24), m, M::CLOCK));
    addParam(createParamCentered<SmallDotSnapKnob>(Vec(148, 24), m, M::RATIO));
    output(190, 19, M::CLOCK_OUT);
    addChild(new PolyOutputChannelsWidget(Vec(207, 5), m, M::POLY));
    for (int l = 0; l < M::lanes; ++l) {
      const float x = 67 + 57.5f * l;
      const float left = x - 14.f, right = x + 14.f;
      addInput(createInputCentered<JackSmallPointingDown>(Vec(left, 56), m,
                                                          M::LANE_CLOCK + l));
      addParam(
          createParamCentered<RateKnob>(Vec(right - 1, 56), m, M::RATE + l));
      for (int i = 0; i < 3; i++) {
        float y = 87 + i * 47;
        int main = M::laneParam(l, M::MAIN + i);
        if (i == 1)
          addParam(createParamCentered<LengthKnob>(Vec(left + 1, y), m, main));
        else
          addParam(createParamCentered<SmoothKnob>(Vec(left + 1, y), m, main));
        knob(right, y - 1, M::laneParam(l, M::TRIM + i));
        addInput(createInputCentered<JackSmallPointingDown>(
            Vec(left + 1, y + 22), m, M::modInput(l, i)));
        addParam(createParamCentered<ScrambleKnob>(
            Vec(right, y + 21), m, M::laneParam(l, M::SPREAD + i)));
      }
      addParam(createParamCentered<DarkSmallKnob>(Vec(left, 226), m,
                                                  M::laneParam(l, M::GATE)));
      knob(right, 226, M::laneParam(l, M::VARY));
      for (int i = 0; i < 2; i++) {
        float y = 253 + 53 * i;
        knob(left, y + 1, M::cvParam(l, i, M::GAIN));
        addParam(createParamCentered<DarkSmallKnob>(
            Vec(right, y - 3), m, M::cvParam(l, i, M::OFFSET)));
        addParam(createParamCentered<QuantButton>(Vec(x - 14, y + 22), m,
                                                  M::cvParam(l, i, M::QUANT)));
        output(right, y + 22, M::LAYER + 3 * l + i);
      }
      output(left, 360, M::rhythm(l));
      output(right, 360, M::LAYER + 3 * l + 2);
    }
  }
  static void addChoices(Menu* menu, M* m, bool rate) {
    std::string title = rate ? "Rate sets" : "Quantizer scales";
    menu->addChild(createSubmenuItem(title, "", [m, rate, title](Menu* sub) {
      auto current = [m, rate](int l) {
        return rate ? m->rateKnobs[l]->preset.load()
                    : int(std::round(m->params[M::scaleId(l)].getValue()));
      };
      auto name = [rate](int i) -> std::string {
        if (i < 0) return "Mixed";
        return rate ? megahorse::sets[i].name : scales[i].name;
      };
      for (int lane = -1; lane < M::lanes; ++lane) {
        if (lane == 0) sub->addChild(new MenuSeparator);
        int first = lane < 0 ? 0 : lane, end = lane < 0 ? M::lanes : lane + 1;
        auto selected = [=]() {
          int index = current(first);
          for (int l = first + 1; l < end; ++l)
            if (current(l) != index) return -1;
          return index;
        };
        std::string label =
            lane < 0 ? "All channels" : "Channel " + std::to_string(lane + 1);
        sub->addChild(
            createSubmenuItem(label, name(selected()), [=](Menu* choices) {
              int count =
                  rate ? megahorse::setCount : int(m->quantizers.size());
              for (int i = 0; i < count; i++) {
                choices->addChild(createCheckMenuItem(
                    name(i), "", [=] { return selected() == i; },
                    [=] {
                      if (selected() == i) return;
                      auto* change = new computerscare::ModuleChange;
                      change->moduleId = m->id;
                      change->name = title + " - " + label;
                      change->oldModuleJ = m->toJson();
                      for (int l = first; l < end; ++l) {
                        if (rate)
                          m->rateKnobs[l]->choose(i);
                        else
                          m->getParamQuantity(M::scaleId(l))
                              ->setImmediateValue(i);
                      }
                      change->newModuleJ = m->toJson();
                      APP->history->push(change);
                    }));
              }
            }));
      }
    }));
  }
  void appendContextMenu(Menu* menu) override {
    auto m = getModule<M>();
    if (!m) return;
    menu->addChild(new MenuSeparator);
    addChoices(menu, m, true);
    addChoices(menu, m, false);
  }
};
}  // namespace
Model* modelComputerscareMegaHorse =
    createModel<MegaHorse, MegaHorseWidget>("computerscare-mega-horse");
