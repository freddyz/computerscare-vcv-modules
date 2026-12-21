#pragma once
// A lightweight, non-running example per browser widget. It does not create a
// generated subpatch or depend on the user's selected module set.
void Beekapoo::initializeBrowserPreview() {
  requestedWidth = 120;
  browserName = "Beekapoo";
  browserMemberCount = 3 + random::u32() % 4;
  struct Example {
    std::vector<std::string> knobs, switches, inputs, outputs;
  };
  static const std::vector<Example> examples{
      {{"Frequency", "Pulse width", "FM depth", "Fine tune", "Level"},
       {"Sync", "Sub octave"},
       {"Pitch", "FM", "PWM", "Sync"},
       {"Sine", "Triangle", "Saw", "Pulse"}},
      {{"Cutoff", "Resonance", "Drive", "FM depth", "Mix"},
       {"Bypass", "Bass boost"},
       {"Audio", "Cutoff CV", "Resonance CV"},
       {"Low pass", "Band pass", "High pass"}},
      {{"Attack", "Decay", "Sustain", "Release", "Curve"},
       {"Loop", "Retrigger"},
       {"Gate", "Trigger", "Time CV"},
       {"Envelope", "Inverted", "End of cycle"}},
      {{"Time", "Feedback", "Mix", "Tone", "Mod depth"},
       {"Freeze", "Bypass"},
       {"Audio", "Time CV", "Feedback CV"},
       {"Mix", "Wet", "Dry"}},
      {{"Level 1", "Level 2", "Level 3", "Pan", "Master"},
       {"Mute", "Invert"},
       {"Channel 1", "Channel 2", "Channel 3"},
       {"Mix", "Left", "Right"}},
      {{"Rate", "Length", "Gate length", "Swing", "Transpose"},
       {"Run", "Reverse"},
       {"Clock", "Reset", "Transpose CV"},
       {"Pitch", "Gate", "End of cycle"}}};
  std::mt19937 rng(random::u32());
  auto example = examples[rng() % examples.size()];
  std::shuffle(example.knobs.begin(), example.knobs.end(), rng);
  std::shuffle(example.switches.begin(), example.switches.end(), rng);
  auto inputNames = example.inputs, outputNames = example.outputs;
  std::shuffle(inputNames.begin(), inputNames.end(), rng);
  std::shuffle(outputNames.begin(), outputNames.end(), rng);
  int paramCount = 3 + rng() % 3, inputCount = 1 + rng() % 3,
      outputCount = 1 + rng() % 3;
  int switchCount = std::min(int(rng() % 3), paramCount - 2);
  int knobCount = paramCount - switchCount;
  std::vector<std::string> paramNames(example.knobs.begin(),
                                      example.knobs.begin() + knobCount);
  paramNames.insert(paramNames.end(), example.switches.begin(),
                    example.switches.begin() + switchCount);
  std::unique_ptr<engine::Module> demo(new engine::Module);
  demo->config(paramCount, 0, 0, 0);
  demo->model = modelComputerscareBeekapoo;
  std::vector<std::string> types;
  for (int i = 0; i < paramCount; ++i)
    types.push_back("computerscare\x1f" + paramNames[i]);
  appearance = patchIdentity(types, {});
  std::vector<widget::Widget*> knobs, ins, outs;
  std::map<widget::Widget*, std::pair<std::string, std::string>> names;
  for (int i = 0; i < paramCount; ++i) {
    app::ParamWidget* control;
    if (i >= knobCount) {
      demo->configSwitch(i, 0, 1, rng() % 2, paramNames[i], {"Off", "On"});
      auto* button = new MappedParam<ExposedSwitch>;
      button->module = demo.get();
      button->paramId = i;
      control = button;
    } else {
      demo->configParam(i, 0, 1, float(rng() % 1000) / 999, paramNames[i]);
      auto* knob = new MappedParam<ParametricKnob>;
      knob->module = demo.get();
      knob->paramId = i;
      control = knob;
    }
    controls->addChild(control);
    knobs.push_back(control);
    names[control] = {paramNames[i], ""};
  }
  browserModules.push_back(std::move(demo));
  for (int kind = 0; kind < 2; ++kind)
    for (int i = 0; i < (kind ? outputCount : inputCount); ++i) {
      auto* port = new PortFace;
      port->input = !kind;
      port->box.size = Vec(16, 16);
      controls->addChild(port);
      (kind ? outs : ins).push_back(port);
      names[port] = {kind ? outputNames[i] : inputNames[i], ""};
    }
  layoutOnlyJacks(ins, outs, knobs, names);
}
