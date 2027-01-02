#include <atomic>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>

#include "Computerscare.hpp"
#include "FormulaField.hpp"
#include "dtpulse.hpp"

struct ComputerscareLaundrySoup;
struct LaundryTextField;
struct LaundryTF2;
using LaundrySmallDisplay = FormulaStepDisplay<ComputerscareLaundrySoup>;
struct ComputerscareLaundrySoupWidget;

const int numFields = 6;

std::string randomFormula() {
  std::string mainlookup =
      "111111111111111111111111112222333333344444444444444445556667778888888888"
      "888999";
  std::string string = "";
  std::string randchar = "";
  std::vector<std::string> atLookup = {"4",  "8",  "12", "16", "24",  "32",
                                       "36", "48", "60", "64", "120", "128"};
  int length = 0;

  length = floor(random::uniform() * 12) + 1;
  string = "";
  for (int j = 0; j < length; j++) {
    randchar = mainlookup[floor(random::uniform() * mainlookup.size())];
    string = string + randchar;
    if (random::uniform() < 0.2) {
      string += "?";
    }
  }
  if (random::uniform() < 0.5) {
    if (random::uniform() < 0.8) {
      string = "[" +
               string.insert(floor(random::uniform() * (string.size() - 1) + 1),
                             ",") +
               "]";
    }
    string += "@" + atLookup[floor(random::uniform() * atLookup.size())];
  }
  return string;
}

struct ComputerscareLaundrySoup : Module {
  enum ParamIds {
    MANUAL_CLOCK_PARAM,
    MANUAL_RESET_PARAM,
    INDIVIDUAL_RESET_PARAM,
    NUM_PARAMS = INDIVIDUAL_RESET_PARAM + numFields
  };
  enum InputIds {
    GLOBAL_CLOCK_INPUT,
    GLOBAL_RESET_INPUT,
    CLOCK_INPUT,
    RESET_INPUT = CLOCK_INPUT + numFields,
    NUM_INPUTS = RESET_INPUT + numFields
  };
  enum OutputIds {
    TRG_OUTPUT,
    FIRST_STEP_OUTPUT = TRG_OUTPUT + numFields,
    NUM_OUTPUTS = FIRST_STEP_OUTPUT + numFields
  };
  enum LightIds { SWITCH_LIGHTS, NUM_LIGHTS };

  rack::dsp::SchmittTrigger globalClockTrigger;
  rack::dsp::SchmittTrigger globalResetTriggerInput;

  rack::dsp::SchmittTrigger globalManualClockTrigger;
  rack::dsp::SchmittTrigger globalManualResetTrigger;

  rack::dsp::SchmittTrigger clockTriggers[numFields];
  rack::dsp::SchmittTrigger resetTriggers[numFields];

  LaundryTF2* textFields[numFields];
  LaundrySmallDisplay* smallLetterDisplays[numFields];

  std::string currentFormula[numFields];
  computerscare::FormulaText formulas[numFields];
  std::string upcomingFormula[numFields];

  rack::dsp::SchmittTrigger manualResetTriggers[numFields];

  LaundryPoly laundryPoly[numFields];

  int checkCounter = 0;
  int checkCounterLimit = 10000;

  int channelCountEnum[numFields] = {};
  int channelCount[numFields] = {};

  enum OutputMode { FOLLOW_CLOCK, TOGGLE, TRIGGER };
  std::atomic<int> outputMode[numFields]{};
  std::atomic<bool> invert[numFields]{};
  int lastMode[numFields] = {};
  struct Voice {
    bool high = false;
    dsp::PulseGenerator pulse;
  };
  Voice voices[numFields][16];
  bool activePolyStep[numFields][16] = {{false}};

  bool shouldChange[numFields] = {false};
  bool changeImminent[numFields] = {false};
  std::atomic<bool> inError[numFields]{};
  std::atomic<bool> holdOnError{true};
  // Saving can run concurrently with playback. Publish only committed rows.
  std::shared_ptr<const std::string> lastValid[numFields];

  bool jsonLoaded = false;
  bool defaultsPending = false;
  int sampleCounter = 0;

  ComputerscareLaundrySoup() {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    for (int i = 0; i < numFields; i++) {
      inError[i] = false;

      setNextAbsoluteSequence(i);
      checkIfShouldChange(i);
      resetOneOfThem(i);

      std::string rowi = std::to_string(i + 1);

      configButton(INDIVIDUAL_RESET_PARAM + i, "Reset Row " + rowi);

      configInput(CLOCK_INPUT + i, "Row " + rowi + " Clock");
      configInput(RESET_INPUT + i, "Row " + rowi + " Reset");

      configOutput(TRG_OUTPUT + i, "Row " + rowi + " Trigger");
      configOutput(FIRST_STEP_OUTPUT + i, "Row " + rowi + " End of Cycle");

      LaundryPoly lp = LaundryPoly(currentFormula[i]);
      laundryPoly[i] = lp;
      channelCountEnum[i] = -1;
      channelCount[i] = 1;
    }

    configButton(MANUAL_CLOCK_PARAM, "Manual Clock Advance");
    configButton(MANUAL_RESET_PARAM, "Manual Reset");

    configInput(GLOBAL_CLOCK_INPUT, "Global Clock");
    configInput(GLOBAL_RESET_INPUT, "Global Reset");
  }
  json_t* dataToJson() override {
    json_t* rootJ = json_object();

    const bool hold = holdOnError.load();
    json_object_set_new(rootJ, "holdOnError", json_boolean(hold));
    auto* fallback = json_object();
    auto* modes = json_array();
    auto* inverted = json_array();
    json_object_set_new(rootJ, "outputMode", modes);
    json_object_set_new(rootJ, "invert", inverted);
    json_t* sequencesJ = json_array();
    json_t* channelCountJ = json_array();
    for (int i = 0; i < numFields; i++) {
      json_array_append_new(modes, json_integer(outputMode[i].load()));
      json_array_append_new(inverted, json_boolean(invert[i].load()));
      const auto text = formulas[i].read().text;
      json_t* sequenceJ = json_string(text.c_str());
      auto playing = std::atomic_load(&lastValid[i]);
      if (hold && playing && text != *playing)
        json_object_set_new(fallback, std::to_string(i).c_str(),
                            json_string(playing->c_str()));
      json_array_append_new(sequencesJ, sequenceJ);
      json_t* channelJ = json_integer(channelCountEnum[i]);
      json_array_append_new(channelCountJ, channelJ);
    }
    if (json_object_size(fallback))
      json_object_set_new(rootJ, "lastValid", fallback);
    else
      json_decref(fallback);
    json_object_set_new(rootJ, "sequences", sequencesJ);
    json_object_set_new(rootJ, "channelCount", channelCountJ);

    return rootJ;
  }

  void fromJson(json_t* rootJ) override {
    // A patch with no module data also predates the error policy.
    holdOnError = false;
    Module::fromJson(rootJ);
  }
  void dataFromJson(json_t* rootJ) override {
    defaultsPending = false;
    holdOnError = json_is_true(json_object_get(rootJ, "holdOnError"));
    auto* fallback = json_object_get(rootJ, "lastValid");
    auto rowValue = [rootJ](const char* key, int row) {
      auto* value = json_object_get(rootJ, key);
      return json_is_array(value) ? json_array_get(value, row) : value;
    };
    for (int i = 0; i < numFields; ++i) {
      auto mode = json_integer_value(rowValue("outputMode", i));
      outputMode[i] =
          mode >= FOLLOW_CLOCK && mode <= TRIGGER ? int(mode) : FOLLOW_CLOCK;
      invert[i] = json_is_true(rowValue("invert", i));
    }
    // Restoring a playing pattern below immediately resolves its polyphony.
    int count;
    json_t* channelCountEnumJ = json_object_get(rootJ, "channelCount");
    if (channelCountEnumJ) {
      for (int i = 0; i < numFields; i++) {
        json_t* countJ = json_array_get(channelCountEnumJ, i);
        if (countJ) {
          count = json_integer_value(countJ);
          channelCountEnum[i] = count >= -1 && count <= 16 ? count : -1;
        }
      }
    }
    auto* sequences = json_object_get(rootJ, "sequences");
    if (!sequences)
      sequences = json_object_get(json_object_get(rootJ, "data"), "sequences");
    for (int i = 0; i < numFields; ++i) {
      auto* value = json_array_get(sequences, i);
      if (!json_is_string(value)) continue;
      std::string text = json_string_value(value);
      formulas[i].load(text);
      auto* playing = json_string_value(
          json_object_get(fallback, std::to_string(i).c_str()));
      // A valid edit always wins over a snapshot from before the next clock.
      if (holdOnError && playing && !validFormula(text) &&
          validFormula(playing)) {
        upcomingFormula[i] = playing;
        setAbsoluteSequenceFromQueue(i);
        shouldChange[i] = false;
        inError[i] = true;
      }
    }
    jsonLoaded = true;
  }
  void process(const ProcessArgs& args) override;

  void onAdd(const AddEvent&) override {
    if (jsonLoaded || defaultsPending) return;
    for (int i = 0; i < numFields; ++i)
      formulas[i].initialize(i < numFields - 1 ? std::to_string(i + 1)
                                               : randomFormula());
    defaultsPending = true;
  }

  static bool validFormula(const std::string& text) {
    return matchParens(text) && !LaundryPoly(text).inError;
  }

  void checkTextField(int channel) {
    std::string textFieldValue;
    if (!formulas[channel].take(textFieldValue)) return;
    const bool hold = holdOnError.load();
    // Legacy rows accept the parser's one-pulse fallback, but still reject
    // unmatched brackets as they always have.
    const bool valid =
        hold ? validFormula(textFieldValue) : matchParens(textFieldValue);
    if (!valid) {
      inError[channel] = true;
      if (hold) {
        shouldChange[channel] = false;
        // Enabling the option can find a legacy fallback already playing.
        if (laundryPoly[channel].inError) {
          auto previous = std::atomic_load(&lastValid[channel]);
          if (previous) {
            upcomingFormula[channel] = *previous;
            shouldChange[channel] = true;
          }
        }
      }
      return;
    }
    inError[channel] = false;
    if (textFieldValue == currentFormula[channel]) {
      shouldChange[channel] = false;
      upcomingFormula[channel] = currentFormula[channel];
      return;
    }
    if (textFieldValue == upcomingFormula[channel] && shouldChange[channel])
      return;
    upcomingFormula[channel] = textFieldValue;
    setNextAbsoluteSequence(channel);
  }

  void onRandomize() override { randomizeAllFields(); }
  void randomizeAllFields() {
    for (int i = 0; i < numFields; i++) {
      randomizeAField(i);
    }
  }

  void randomizeAField(int i) { formulas[i].load(randomFormula()); }

  void setNextAbsoluteSequence(int index) { shouldChange[index] = true; }
  void checkChannelCount(int index) {
    int oldWidth = channelCount[index];
    if (channelCountEnum[index] == -1) {
      if (currentFormula[index].find("#") != std::string::npos) {
        channelCount[index] = 16;
      } else {
        size_t n = std::count(currentFormula[index].begin(),
                              currentFormula[index].end(), ';');
        channelCount[index] = std::min((int)n + 1, 16);
      }
    } else {
      channelCount[index] = channelCountEnum[index];
    }
    for (int ch = channelCount[index]; ch < oldWidth; ++ch)
      voices[index][ch] = Voice{};
  }
  void setAbsoluteSequenceFromQueue(int index) {
    laundryPoly[index] = LaundryPoly(upcomingFormula[index]);
    currentFormula[index] = upcomingFormula[index];
    checkChannelCount(index);
    if (!laundryPoly[index].inError)
      std::atomic_store(&lastValid[index], std::make_shared<const std::string>(
                                               currentFormula[index]));
  }
  void checkIfShouldChange(int index) {
    // An undo can arrive between the periodic text check and the cycle
    // boundary.
    if (shouldChange[index] && formulas[index].pending) {
      checkTextField(index);
      if (formulas[index].pending) return;
    }
    if (shouldChange[index]) {
      setAbsoluteSequenceFromQueue(index);
      shouldChange[index] = false;
    }
  }

  /*
  lets say the sequence "332" is entered in the 0th (first)
  numSteps[0] would then be 8 (3 + 3 + 2)
  absoluteSequences[0] would be the vector (1,0,0,1,0,0,1,0)
  absoluteStep[0] would run from 0 to 7

  332-4 (332 offset by 4)

  */
  void incrementInternalStep(int i) {
    for (int ch = 0; ch < 16; ch++) {
      laundryPoly[i].lss[ch].incrementAndCheck();
      if (laundryPoly[i].lss[laundryPoly[i].maxIndex].readHead == 0) {
        this->setChangeImminent(i, false);
      }
    }
  }
  std::string getDisplayString(int index) {
    LaundryPoly loopy = this->laundryPoly[index];

    std::string lhs = std::to_string(loopy.lss[loopy.maxIndex].readHead + 1);
    std::string rhs = std::to_string(loopy.lss[loopy.maxIndex].numSteps);

    padTo(lhs, 3, ' ');
    padTo(rhs, 3, ' ');

    std::string val = lhs + "\n" + rhs;

    return val;
  }
  void setChangeImminent(int i, bool value) { changeImminent[i] = value; }
  void resetOneOfThem(int i) {
    for (int ch = 0; ch < 16; ch++) {
      laundryPoly[i].lss[ch].readHead = -1;
      voices[i][ch] = Voice{};
    }
  }
};

void ComputerscareLaundrySoup::process(const ProcessArgs& args) {
  bool globalGateIn = globalClockTrigger.isHigh();
  bool atFirstStep = false;
  bool atFirstStepPoly[16] = {};
  bool clocked =
      globalClockTrigger.process(inputs[GLOBAL_CLOCK_INPUT].getVoltage());
  bool currentTriggerIsHigh = false;
  bool currentTriggerClocked = false;

  bool globalManualResetClicked =
      globalManualResetTrigger.process(params[MANUAL_RESET_PARAM].getValue());
  bool globalManualClockClicked =
      globalManualClockTrigger.process(params[MANUAL_CLOCK_PARAM].getValue());

  bool globalResetTriggered = globalResetTriggerInput.process(
      inputs[GLOBAL_RESET_INPUT].getVoltage() / 2.f);
  bool currentResetActive = false;
  bool currentResetTriggered = false;
  bool currentManualResetClicked;

  int numOutputChannels;
  sampleCounter++;
  if (sampleCounter > 10000) {
    sampleCounter = 0;
  }

  if ((defaultsPending && holdOnError) || checkCounter > checkCounterLimit) {
    for (int i = 0; i < numFields; ++i) {
      checkTextField(i);
      checkChannelCount(i);
      if (defaultsPending) checkIfShouldChange(i);
    }
    defaultsPending = false;
    jsonLoaded = true;
    checkCounter = 0;
  }
  checkCounter++;

  for (int i = 0; i < numFields; i++) {
    const int mode = outputMode[i].load();
    const bool inverted = invert[i].load();
    if (mode != lastMode[i]) {
      for (auto& voice : voices[i]) voice = Voice{};
      lastMode[i] = mode;
    }
    numOutputChannels = channelCount[i];
    currentResetActive = inputs[RESET_INPUT + i].isConnected();
    currentResetTriggered =
        resetTriggers[i].process(inputs[RESET_INPUT + i].getVoltage() / 2.f);
    currentTriggerIsHigh = clockTriggers[i].isHigh();
    currentTriggerClocked =
        clockTriggers[i].process(inputs[CLOCK_INPUT + i].getVoltage());

    currentManualResetClicked = manualResetTriggers[i].process(
        params[INDIVIDUAL_RESET_PARAM + i].getValue());

    const bool local = inputs[CLOCK_INPUT + i].isConnected();
    const bool gate = local ? currentTriggerIsHigh : globalGateIn;
    const bool advance =
        globalManualClockClicked ||
        (local ? currentTriggerClocked
               : inputs[GLOBAL_CLOCK_INPUT].isConnected() && clocked);
    if (laundryPoly[i].maxSteps > 0) {
      if (advance) {
        incrementInternalStep(i);
        for (int ch = 0; ch < numOutputChannels; ch++) {
          activePolyStep[i][ch] = laundryPoly[i].lss[ch].peekWorkingStep() == 1;
          if (!activePolyStep[i][ch]) continue;
          auto& voice = voices[i][ch];
          if (mode == TOGGLE) voice.high = !voice.high;
          if (mode == TRIGGER) voice.pulse.trigger(1e-3f);
        }
        if (laundryPoly[i].maxChannelAtLastStep()) checkIfShouldChange(i);
      }

      for (int ch = 0; ch < numOutputChannels; ch++) {
        atFirstStepPoly[ch] = (this->laundryPoly[i].lss[ch].readHead == 0);
      }

      atFirstStep =
          (this->laundryPoly[i].lss[this->laundryPoly[i].maxIndex].readHead ==
           0);
      if (globalManualResetClicked || currentManualResetClicked) {
        setChangeImminent(i, true);
        checkIfShouldChange(i);
        resetOneOfThem(i);
      }
      if ((currentResetActive && currentResetTriggered) ||
          (!currentResetActive && globalResetTriggered)) {
        setChangeImminent(i, false);
        checkIfShouldChange(i);
        resetOneOfThem(i);

      } else {
        if (atFirstStep && !currentResetActive &&
            !inputs[GLOBAL_RESET_INPUT].isConnected()) {
          // checkIfShouldChange(i);
          // not sure why this was commented out but i think its important :)
        }
      }
    }
    outputs[TRG_OUTPUT + i].setChannels(numOutputChannels);
    outputs[FIRST_STEP_OUTPUT + i].setChannels(numOutputChannels);
    for (int ch = 0; ch < numOutputChannels; ch++) {
      auto& voice = voices[i][ch];
      bool high = gate && activePolyStep[i][ch];
      if (mode == TOGGLE) high = voice.high;
      if (mode == TRIGGER) high = voice.pulse.process(args.sampleTime);
      outputs[TRG_OUTPUT + i].setVoltage(high != inverted ? 10.f : 0.f, ch);
      outputs[FIRST_STEP_OUTPUT + i].setVoltage(
          gate && atFirstStepPoly[ch] ? 10.f : 0.f, ch);
    }
  }
}

struct LaundryTF2 : computerscare::FormulaField<ComputerscareLaundrySoup> {
  explicit LaundryTF2(int row) : FormulaField(row) {}
  void draw(const DrawArgs& args) override {
    if (module) inError = module->inError[rowIndex];
    ComputerscareTextField::draw(args);
  }
};

// Each submenu edits either one row or the whole bank.
struct LaundryRows {
  int begin, end;
  template <class T>
  bool matches(T* settings, int value) const {
    for (int i = begin; i < end; ++i)
      if (settings[i] != value) return false;
    return true;
  }
  template <class T>
  void set(T* settings, int value) const {
    for (int i = begin; i < end; ++i) settings[i] = value;
  }
};

struct ComputerscareLaundrySoupWidget : ModuleWidget {
  double verticalSpacing = 18.4;
  int verticalStart = 22;
  ComputerscareLaundrySoupWidget(ComputerscareLaundrySoup* module) {
    setModule(module);
    setPanel(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareLaundrySoupPanel.svg")));

    // global clock input
    addInput(createInput<JackLargePointingDown>(
        mm2px(Vec(2, 0)), module,
        ComputerscareLaundrySoup::GLOBAL_CLOCK_INPUT));

    // global reset input
    addInput(createInput<JackLargePointingDown>(
        mm2px(Vec(12, 0)), module,
        ComputerscareLaundrySoup::GLOBAL_RESET_INPUT));

    // momentary clock and reset buttons
    addParam(createParam<ComputerscareClockButton>(
        mm2px(Vec(2, 8)), module,
        ComputerscareLaundrySoup::MANUAL_CLOCK_PARAM));
    addParam(createParam<ComputerscareResetButton>(
        mm2px(Vec(12, 8)), module,
        ComputerscareLaundrySoup::MANUAL_RESET_PARAM));

    for (int i = 0; i < numFields; i++) {
      // first-step output
      addOutput(createOutput<JackLargeOutlinePointingUp>(
          mm2px(Vec(42, verticalStart + verticalSpacing * i - 11)), module,
          ComputerscareLaundrySoup::FIRST_STEP_OUTPUT + i));

      // individual output
      addOutput(createOutput<JackLargeOutlinePointingUp>(
          mm2px(Vec(54, verticalStart + verticalSpacing * i - 11)), module,
          ComputerscareLaundrySoup::TRG_OUTPUT + i));

      // individual clock input
      addInput(createInput<JackLargePointingDown>(
          mm2px(Vec(2, verticalStart + verticalSpacing * i - 10)), module,
          ComputerscareLaundrySoup::CLOCK_INPUT + i));

      // individual reset input
      addInput(createInput<JackLargePointingDown>(
          mm2px(Vec(12, verticalStart + verticalSpacing * i - 10)), module,
          ComputerscareLaundrySoup::RESET_INPUT + i));

      textFieldTemp = new LaundryTF2(i);
      textFieldTemp->box.pos =
          mm2px(Vec(1, verticalStart + verticalSpacing * i));
      textFieldTemp->module = module;
      textFieldTemp->box.size = mm2px(Vec(64, 7));
      textFieldTemp->multiline = false;
      textFieldTemp->color = nvgRGB(0xC0, 0xE7, 0xDE);
      textFieldTemp->sync();

      laundryTextFields[i] = textFieldTemp;
      addChild(textFieldTemp);

      // active / total steps display
      smallLetterDisplay = new LaundrySmallDisplay(i);
      smallLetterDisplay->box.pos =
          mm2px(Vec(22, verticalStart - 9.2 + verticalSpacing * i));
      if (!module) {
        textFieldTemp->text = randomFormula();
        const LaundrySoupSequence preview(textFieldTemp->text);
        int count = preview.numSteps;
        if (preview.inError || count <= 0) {
          count = i + 1;
          textFieldTemp->text = std::to_string(count);
        }
        smallLetterDisplay->value = std::to_string(1 + random::u32() % count) +
                                    "\n" + std::to_string(count);
      }
      smallLetterDisplay->module = module;
      addChild(smallLetterDisplay);
      laundrySmallDisplays[i] = smallLetterDisplay;

      addParam(smallLetterDisplay->createResetButton());
    }
    laundry = module;
  }

  void appendContextMenu(Menu* menu) override {
    ComputerscareLaundrySoup* module =
        dynamic_cast<ComputerscareLaundrySoup*>(this->laundry);
    if (!module) return;

    menu->addChild(new MenuSeparator);
    menu->addChild(
        createSubmenuItem("Compatibility", "", [module](Menu* compatibility) {
          compatibility->addChild(createBoolMenuItem(
              "Keep last valid pattern on error", "",
              [module] { return module->holdOnError.load(); },
              [module](bool enabled) {
                module->holdOnError = enabled;
                for (auto& row : module->formulas) row.pending = true;
              }));
        }));

    static const char* modes[] = {"Follow Clock", "Gate Toggle",
                                  "Trigger (1 ms)"};
    for (bool poly : {false, true}) {
      menu->addChild(new MenuSeparator);
      menu->addChild(createSubmenuItem(
          poly ? "Set Channel Polyphony" : "Output Mode", "",
          [module, poly](Menu* channels) {
            for (int row = -1; row < numFields; ++row) {
              if (row == 0) channels->addChild(new MenuSeparator);
              LaundryRows rows{row < 0 ? 0 : row,
                               row < 0 ? numFields : row + 1};
              auto label =
                  row < 0 ? "All Channels" : string::f("Channel %d", row + 1);
              auto polyName = [](int n) -> std::string {
                return n < 0 ? "Automatic" : std::to_string(n);
              };
              std::string status;
              if (row >= 0) {
                status = poly ? polyName(module->channelCountEnum[row])
                              : modes[module->outputMode[row].load()];
                if (!poly && module->invert[row]) status += " (inverted)";
              }
              auto addChoices = [=](Menu* sub) {
                if (poly) {
                  for (int n = -1; n <= 16; ++n)
                    sub->addChild(createCheckMenuItem(
                        polyName(n), "",
                        [=] {
                          return rows.matches(module->channelCountEnum, n);
                        },
                        [=] { rows.set(module->channelCountEnum, n); }));
                  return;
                }
                for (int i = 0; i < 3; ++i)
                  sub->addChild(createCheckMenuItem(
                      modes[i], "",
                      [=] { return rows.matches(module->outputMode, i); },
                      [=] { rows.set(module->outputMode, i); }));
                sub->addChild(new MenuSeparator);
                sub->addChild(createCheckMenuItem(
                    "Invert", "",
                    [=] { return rows.matches(module->invert, true); },
                    [=] {
                      rows.set(module->invert,
                               !rows.matches(module->invert, true));
                    }));
              };
              if (!poly && row < 0) {
                channels->addChild(createMenuLabel("Set all channels:"));
                addChoices(channels);
              } else
                channels->addChild(
                    createSubmenuItem(label, status, addChoices));
            }
          }));
    }
  }
  /*This is a deprecated method, but since I used ModuleWidget::toJson to save
     the custom sequences, old patches have "sequences" at the root of the JSON
     serialization.  Module::dataFromJSON does not provide the root object, just
     the "data" key, so this is the only way to get the sequences from patches
     prior to v1.2

      */
  /* void fromJson(json_t *rootJ) override
   {

     std::string val;
     ModuleWidget::fromJson(rootJ);

     json_t *seqJLegacy = json_object_get(rootJ, "sequences");
     if (seqJLegacy) {
       for (int i = 0; i < numFields; i++) {
         json_t *sequenceJ = json_array_get(seqJLegacy, i);
         if (sequenceJ) {
           val = json_string_value(sequenceJ);
           laundry->formulas[i].load(val);
         }

       }
       laundry->jsonLoaded = true;
     }


   }*/
  ComputerscareLaundrySoup* laundry;

  LaundryTF2* textFieldTemp;
  LaundryTF2* laundryTextFields[numFields];
  LaundrySmallDisplay* smallLetterDisplay;
  LaundrySmallDisplay* laundrySmallDisplays[numFields];
};

Model* modelComputerscareLaundrySoup =
    createModel<ComputerscareLaundrySoup, ComputerscareLaundrySoupWidget>(
        "computerscare-laundry-soup");
