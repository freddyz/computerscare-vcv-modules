#pragma once
void simulate(ComputerscarePhlooper& module, float seconds, int64_t& frame) {
  engine::Module::ProcessArgs args;
  args.sampleRate = 48000.f;
  args.sampleTime = 1.f / args.sampleRate;
  for (int i = 0; i < int(seconds * args.sampleRate); ++i) {
    args.frame = frame++;
    float t = args.frame * args.sampleTime;
    // A pulsing stereo tone with changing dynamics makes waveform detail clear.
    float envelope =
        .08f + .7f * std::pow(.5f + .5f * std::sin(2.f * M_PI * 2.f * t), 4.f);
    module.inputs[ComputerscarePhlooper::LEFT].setVoltage(
        4.f * envelope *
        (std::sin(2.f * M_PI * 110.f * t) +
         .25f * std::sin(2.f * M_PI * 331.f * t)));
    module.inputs[ComputerscarePhlooper::RIGHT].setVoltage(
        4.f * envelope * std::sin(2.f * M_PI * 165.f * t));
    module.process(args);
  }
}


struct PhlooperPlayback {
  ComputerscarePhlooper* module;
  ComputerscarePhlooperWidget* widget;
  std::string output;
  float scale;
  int64_t frame = 0;

  PhlooperPlayback(ComputerscarePhlooperWidget* panel, const std::string& dir, float zoom)
      : module(static_cast<ComputerscarePhlooper*>(panel->module)),
        widget(panel), output(dir), scale(zoom) {}

  void save(const char* name) {
    // A full sixteen-loop waveform cache takes about 0.69 audio seconds.
    if (module->frames.load() > 0) {
      widget->step();
      simulate(*module, .75f, frame);
    }
    capture(widget, output + "/" + name + ".png", scale);
  }

  void record() {
    save("01-empty");
    // No cables exist in this offline runner: establish connection state
    // directly.
    module->inputs[ComputerscarePhlooper::LEFT].channels = 1;
    module->inputs[ComputerscarePhlooper::RIGHT].channels = 1;
    module->params[ComputerscarePhlooper::RECORD].setValue(1.f);
    simulate(*module, 2.f, frame);
    module->params[ComputerscarePhlooper::RECORD].setValue(0.f);
    module->params[ComputerscarePhlooper::COUNT].setValue(4.f);
    simulate(*module, .7f, frame);
    // Waveform cache is populated over audio ticks for the requested viewport.
    widget->step();
    simulate(*module, .1f, frame);
    save("02-playing-four-loops");
  }

  void sixteenLoops() {
    module->params[ComputerscarePhlooper::COUNT].setValue(16.f);
    module->params[ComputerscarePhlooper::START].setValue(.2f);
    module->params[ComputerscarePhlooper::LENGTH].setValue(.45f);
    simulate(*module, .2f, frame);
    save("03-sixteen-loops");
  }

  void zoomAndOverdub() {
    module->params[ComputerscarePhlooper::COUNT].setValue(4.f);
    module->params[ComputerscarePhlooper::LENGTH].setValue(.12f);
    module->params[ComputerscarePhlooper::ZOOM].setValue(1.f);
    widget->step();
    simulate(*module, .2f, frame);
    widget->step();
    simulate(*module, .2f, frame);
    save("04-zoomed-region");
    module->params[ComputerscarePhlooper::RECORD].setValue(1.f);
    simulate(*module, .12f, frame);
    save("05-overdubbing");
    module->params[ComputerscarePhlooper::RECORD].setValue(0.f);
    module->params[ComputerscarePhlooper::MUTE].setValue(1.f);
    module->params[ComputerscarePhlooper::SHOW_TRANSPORT].setValue(0.f);
    simulate(*module, .12f, frame);
    save("06-muted-controls-hidden");
    module->params[ComputerscarePhlooper::MUTE].setValue(0.f);
    module->params[ComputerscarePhlooper::ZOOM].setValue(0.f);
    module->params[ComputerscarePhlooper::SHOW_TRANSPORT].setValue(1.f);
    module->params[ComputerscarePhlooper::LOOP_SOLO + 1].setValue(1.f);
    module->params[ComputerscarePhlooper::LOOP_MUTE + 2].setValue(1.f);
    save("07-mute-solo-backgrounds");
  }
};
