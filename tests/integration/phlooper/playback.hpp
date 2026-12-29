int testPhlooper(plugin::Plugin& plugin, Context& context, const std::string& output, float scale) {
  modelPhlooperPreview->plugin = &plugin;
  {
    auto fresh=std::unique_ptr<ComputerscarePhlooper>(static_cast<ComputerscarePhlooper*>(modelPhlooperPreview->createModule()));
    if(fresh->params[ComputerscarePhlooper::MODE].getValue()!=1.f ||
       fresh->params[ComputerscarePhlooper::OFFSET].getValue()!=-1.f ||
       fresh->getParamQuantity(ComputerscarePhlooper::OFFSET)->getDisplayValue()!=-1.f)
      throw std::runtime_error("New Phlooper must default to Length % and -1% offset per loop");
  }
  checkPhlooperStorage(modelPhlooperPreview);
  checkPhlooperStoragePlayback(modelPhlooperPreview);
  if(std::getenv("PHLOOPER_DSP_BENCHMARK")){benchmarkPhlooper(modelPhlooperPreview);return 0;}
  {
    auto m = std::unique_ptr<ComputerscarePhlooper>(static_cast<ComputerscarePhlooper*>(modelPhlooperPreview->createModule()));
    m->loop.size=32; m->createdLoops=2;
    std::fill(m->loop.audio[0].get(),m->loop.audio[0].get()+64,1.f);
    std::fill(m->loop.audio[1].get(),m->loop.audio[1].get()+64,2.f);
    m->params[ComputerscarePhlooper::EXPANSION].setValue(1);
    m->expandLoops(6);
    for(int i=0;i<6;++i) if(m->loop.audio[i][0] != float(i%2+1)) throw std::runtime_error("Cycle expansion copies existing recordings");
    m->loop.audio[2][0]=9.f;
    if(m->loop.audio[0][0]!=1.f) throw std::runtime_error("Expanded recordings must be independent");
    auto* saved=m->dataToJson();
    if(json_integer_value(json_object_get(saved,"createdLoops"))!=6) throw std::runtime_error("Expansion count persists");
    json_decref(saved);
    std::puts("Phlooper expansion copies, independence and persistence passed");
    using P=ComputerscarePhlooper;
    m->params[P::COUNT].setValue(6);
    m->params[P::OFFSET].setValue(0);
    m->params[P::OUTPUT_MODE].setValue(1);
    m->params[P::MIX].setValue(1);
    m->outputs[P::OUT_L].channels=6;
    m->outputs[P::OUT_R].channels=6;
    Module::ProcessArgs gainArgs;gainArgs.sampleRate=48000;gainArgs.sampleTime=1.f/48000;gainArgs.frame=0;
    std::vector<float> reference;
    for(float gain : {1.f,.25f}) {
      m->params[P::OUTPUT_GAIN].setValue(gain);m->outputGain=gain;
      m->loop.resetHeads();
      for(int frame=0;frame<3000;++frame){
        ++gainArgs.frame;m->process(gainArgs);
        for(int ch=0;ch<6;++ch){float value=m->outputs[P::OUT_L].getVoltage(ch);
          if(gain==1.f) reference.push_back(value);
          else if(std::fabs(value-reference[frame*6+ch]*gain)>1e-5f) throw std::runtime_error("Polyphonic output gain changed waveform instead of amplitude");
        }
      }
    }
    m->params[P::MIX].setValue(0);m->params[P::OUTPUT_GAIN].setValue(1);m->outputGain=1;
    m->inputs[P::LEFT].channels=6;
    for(int ch=0;ch<6;++ch)m->inputs[P::LEFT].setVoltage(float(ch+1),ch);
    for(float gain : {1.f,.25f,2.f}) {
      m->params[P::INPUT_GAIN].setValue(gain);m->inputGain=gain;
      ++gainArgs.frame;m->process(gainArgs);
      for(int ch=0;ch<6;++ch) if(std::fabs(m->outputs[P::OUT_L].getVoltage(ch)-float(ch+1)*gain)>1e-5f) throw std::runtime_error("Polyphonic input gain is not linear");
    }
    std::puts("Phlooper six-channel input/output gain linearity checks passed");
    m->loop.size=1024;m->loop.resetHeads();
    for(int voice=0;voice<16;++voice)std::fill(m->loop.audio[voice].get(),m->loop.audio[voice].get()+2048,0.f);
    m->params[P::MODE].setValue(0);m->params[P::SPEED].setValue(0);m->params[P::OFFSET].setValue(0);m->params[P::COUNT].setValue(4);m->params[P::HOLD].setValue(0);
    m->inputs[P::SPEED_CV].channels=2;m->inputs[P::SPEED_CV].setVoltage(0,0);m->inputs[P::SPEED_CV].setVoltage(1,1);
    for(int frame=0;frame<10;++frame){++gainArgs.frame;m->process(gainArgs);}
    if(std::fabs(m->loop.head[1]-2*m->loop.head[0])>1e-5 || std::fabs(m->loop.head[2]-m->loop.head[0])>1e-5)throw std::runtime_error("Polyphonic speed CV must address matching loops, missing channels use knob");
    m->loop.resetHeads();m->inputs[P::SPEED_CV].channels=1;m->inputs[P::SPEED_CV].setVoltage(1);
    for(int frame=0;frame<10;++frame){++gainArgs.frame;m->process(gainArgs);}
    for(int voice=1;voice<4;++voice)if(m->loop.head[voice]!=m->loop.head[0])throw std::runtime_error("Mono speed CV must broadcast");
    m->loop.resetHeads();m->inputs[P::SPEED_CV].channels=2;m->inputs[P::SPEED_CV].setVoltage(0,0);m->inputs[P::SPEED_CV].setVoltage(1,1);
    m->params[P::MODE].setValue(2);++gainArgs.frame;m->process(gainArgs);
    m->params[P::HOLD].setValue(1);++gainArgs.frame;m->process(gainArgs);
    if(!m->loop.speedHold.active || std::fabs(m->loop.periods[1]-2*m->loop.periods[0])>1e-5)throw std::runtime_error("Speed Hold fits independent polyphonic pitches");
    m->inputs[P::SPEED_CV].setVoltage(-1,1);++gainArgs.frame;m->process(gainArgs);
    if(std::fabs(m->loop.periods[1]-.5*m->loop.periods[0])>1e-5 || std::fabs(phlooper::Engine::wrapPhase(m->loop.head[1]/m->loop.periods[1]-m->loop.speedHold.phases[1])-phlooper::Engine::wrapPhase(m->loop.head[0]/m->loop.periods[0]-m->loop.speedHold.phases[0]))>1e-5)throw std::runtime_error("Poly speed CV responds while held without losing shared repeat timing");
    auto* heldJson=m->dataToJson();auto restored=std::unique_ptr<P>(static_cast<P*>(modelPhlooperPreview->createModule()));restored->dataFromJson(heldJson);json_decref(heldJson);
    if(!restored->loop.speedHold.active || restored->loop.speedHold.controlScales[1]!=2.)throw std::runtime_error("Held polyphonic speed state persists");
    std::puts("Polyphonic speed, mono broadcast, missing channels, live Speed Hold and persistence checks passed");


  }
  // Keep the module alive until its widget and cached graphics are destroyed.
  auto* module = static_cast<ComputerscarePhlooper*>(
      modelPhlooperPreview->createModule());
  context.engine->addModule(module);
  auto widget = std::unique_ptr<ComputerscarePhlooperWidget>(
      new ComputerscarePhlooperWidget(module));
  // Momentary monitoring restores the exact mix, including repeated key events
  // and release after a modifier was pressed while W was held.
  {
    float original = module->params[ComputerscarePhlooper::MIX].getValue();
    module->params[ComputerscarePhlooper::MIX].setValue(.37f);
    auto key = [&](int action, int mods = 0) {
      event::HoverKey e;
      e.key = GLFW_KEY_W; e.action = action; e.mods = mods;
      widget->onHoverKey(e);
    };
    key(GLFW_PRESS, RACK_MOD_CTRL);
    if (module->params[ComputerscarePhlooper::MIX].getValue() != .37f)
      throw std::runtime_error("Modified W must leave Out mix unchanged");
    key(GLFW_PRESS);
    key(GLFW_REPEAT);
    if (module->params[ComputerscarePhlooper::MIX].getValue() != 0.f)
      throw std::runtime_error("Held W must monitor at zero Out mix");
    key(GLFW_RELEASE, RACK_MOD_CTRL);
    if (module->params[ComputerscarePhlooper::MIX].getValue() != .37f || widget->monitorKeyHeld)
      throw std::runtime_error("W release must restore the exact previous Out mix");
    key(GLFW_PRESS);
    widget->releaseMonitorKey();
    if (module->params[ComputerscarePhlooper::MIX].getValue() != .37f)
      throw std::runtime_error("W release outside the module must restore Out mix");
    module->params[ComputerscarePhlooper::MIX].setValue(original);
    std::puts("Phlooper momentary W monitoring and mix restoration checks passed");
  }
  PhlooperPlayback playback(widget.get(), output, scale);
  auto& frame = playback.frame;
  auto save = [&](const char* name) { playback.save(name); };
  playback.record();
  {
    float previousMode=module->params[ComputerscarePhlooper::MODE].getValue();
    module->params[ComputerscarePhlooper::MODE].setValue(0.f);
    save("02-length-ms-label");
    module->params[ComputerscarePhlooper::MODE].setValue(previousMode);
  }
  {
    using P=ComputerscarePhlooper;
    int size=module->loop.size;int created=module->createdLoops;
    std::array<std::vector<float>,16> before;
    for(int v=0;v<16;++v) before[v].assign(module->loop.audio[v].get(),module->loop.audio[v].get()+size*2);
    module->clockMarkCount.store(2);module->clockMarks[0].store(0);module->clockMarks[1].store(size/4.f);module->recordedBeatFrames.store(size/4.f);
    module->params[P::START].setValue(.2f);module->params[P::LENGTH].setValue(.6f);
    module->params[P::LOOP_MUTE].setValue(1);module->params[P::HOLD].setValue(1);
    module->onReset({});
    if(module->params[P::HOLD].getValue()!=0)
      throw std::runtime_error("Initialize did not reset Hold: default="+std::to_string(module->getParamQuantity(P::HOLD)->getDefaultValue()));
    for(auto* quantity:module->paramQuantities)quantity->setImmediateValue(quantity->getValue());
    simulate(*module,.001f,frame);
    if(module->loop.size!=size || module->frames.load()!=size || module->createdLoops!=created)
      throw std::runtime_error("Initialize must preserve recording length and created loops");
    for(int v=0;v<16;++v)if(!std::equal(before[v].begin(),before[v].end(),module->loop.audio[v].get()))
      throw std::runtime_error("Initialize changed stored loop audio");
    if(module->clockMarkCount.load()!=2 || module->recordedBeatFrames.load()!=size/4.f || module->params[P::START].getValue()!=0 || module->params[P::LENGTH].getValue()!=1 || module->params[P::LOOP_MUTE].getValue()!=0 || module->recording.load())
      throw std::runtime_error("Initialize must reset controls but preserve beat markers");
    module->params[P::COUNT].setValue(4);
    save("22-initialized-audio-preserved");
    module->clockMarkCount.store(0);module->recordedBeatFrames.store(0);
    auto initial=std::unique_ptr<P>(static_cast<P*>(modelPhlooperPreview->createModule()));
    initial->inputs[P::LEFT].channels=1;initial->params[P::RECORD].setValue(1);
    simulate(*initial,.02f,frame);
    int captured=initial->loop.captured;
    std::vector<float> capture(initial->loop.audio[0].get(),initial->loop.audio[0].get()+captured*2);
    initial->onReset({});simulate(*initial,.001f,frame);
    if(initial->loop.initial || initial->loop.size!=captured || !std::equal(capture.begin(),capture.end(),initial->loop.audio[0].get()))
      throw std::runtime_error("Initialize must finalize and preserve an in-progress first recording");
    std::puts("Phlooper Initialize preserves all sixteen audio loops and beat markers while resetting controls");
  }

  {
    using P=ComputerscarePhlooper;
    float mode=module->params[P::MODE].getValue(), offset=module->params[P::OFFSET].getValue();
    module->params[P::MODE].setValue(2);
    auto* quantity=module->getParamQuantity(P::OFFSET);
    quantity->setDisplayValue(25);
    quantity->setImmediateValue(quantity->getValue());
    if (quantity->getDisplayValue()!=25 || module->offsetFor(1,2,false)!=25)
      throw std::runtime_error("Speed offset must reach +25 percent in tooltip and DSP");
    quantity->setDisplayValue(-25);
    quantity->setImmediateValue(quantity->getValue());
    if (quantity->getDisplayValue()!=-25 || module->offsetFor(1,2,false)!=-25)
      throw std::runtime_error("Speed offset must reach -25 percent");
    quantity->setDisplayValue(25);
    quantity->setImmediateValue(quantity->getValue());
    widget->step(); simulate(*module,.05f,frame);
    bool tips=settings::tooltips;settings::tooltips=true;
    auto* knob=widget->getParam(P::OFFSET);knob->createTooltip();
    auto* tip=APP->scene->children.back();APP->scene->removeChild(tip);widget->addChild(tip);tip->step();tip->box.pos=Vec(94,202);
    capture(widget.get(),output+"/19-speed-offset-25.png",scale,false);
    widget->removeChild(tip);APP->scene->addChild(tip);knob->destroyTooltip();settings::tooltips=tips;
    module->params[P::SPEED_OFFSET_CURVE].setValue(1);
    module->params[P::OFFSET].setValue(-8); // -10% per preceding loop
    module->params[P::COUNT].setValue(8);
    widget->step();simulate(*module,.2f,frame);
    for(int voice=0;voice<8;++voice)
      if(std::abs(1.f+module->offsetFor(voice,2,false)/100.f-std::pow(.9f,voice))>2e-6f)
        throw std::runtime_error("Multiplicative per-loop speed ratio is incorrect");
    auto* saved=module->toJson();
    bool curveSaved=false;size_t paramIndex;json_t* parameter;
    json_array_foreach(json_object_get(saved,"params"),paramIndex,parameter)
      if(json_integer_value(json_object_get(parameter,"id"))==P::SPEED_OFFSET_CURVE)
        curveSaved=json_number_value(json_object_get(parameter,"value"))==1;
    json_decref(saved);
    if(!curveSaved)throw std::runtime_error("Speed offset curve must persist in patch state");
    save("21-multiplicative-speed-offset");
    if (std::getenv("PHLOOPER_MENU_PREVIEW")) {
      PhlooperChoice* choice=nullptr;
      for(auto* child:widget->children)if(auto* candidate=dynamic_cast<PhlooperChoice*>(child))
        if(candidate->param==P::MODE)choice=candidate;
      if(!choice)throw std::runtime_error("Missing phase-mode dropdown");
      event::Button click;click.button=GLFW_MOUSE_BUTTON_LEFT;click.action=GLFW_PRESS;click.mods=0;
      choice->onButton(click);
      auto* overlay=choice->activeMenuOverlay.get();
      if(!overlay)throw std::runtime_error("Phase-mode dropdown did not open");
      overlay->parent->removeChild(overlay);
      widget::Widget shell;shell.box.size=widget->box.size;shell.addChild(widget.get());shell.addChild(overlay);
      overlay->box=Rect(Vec(),shell.box.size);
      for(auto* child:overlay->children)if(auto* menu=dynamic_cast<ui::Menu*>(child)) {
        menu->step();menu->box.pos=Vec(10,58);shell.box.size.x=std::max(shell.box.size.x,menu->box.size.x+20);
      }
      overlay->box.size=shell.box.size;
      capture(&shell,output+"/23-mode-menu.png",scale,false);
      shell.removeChild(widget.get());shell.removeChild(overlay);APP->scene->addChild(overlay);overlay->requestDelete();
      choice->activeMenuOverlay=nullptr;
    }

    module->params[P::SPEED_OFFSET_CURVE].setValue(0);
    module->params[P::COUNT].setValue(4);
    module->params[P::MODE].setValue(mode);module->params[P::OFFSET].setValue(offset);
  }

  if (std::getenv("PHLOOPER_UNCLOCKED_BEATS")) {
    float oldOffset = module->params[ComputerscarePhlooper::OFFSET].getValue();
    module->params[ComputerscarePhlooper::MODE].setValue(3.f);
    module->params[ComputerscarePhlooper::OFFSET].setValue(-4.5f);
    simulate(*module, .1f, frame);
    if (std::abs(module->loop.periods[1] - module->loop.size * .975) > 1.f)
      throw std::runtime_error("Unclocked -1/10 offset must shorten loop 2 by 1/40 of the recording");
    save("18-unclocked-four-beats");
    module->params[ComputerscarePhlooper::LENGTH].setValue(.523f);
    simulate(*module, .01f, frame);
    double base = module->loop.periods[0];
    module->params[ComputerscarePhlooper::OFFSET].setValue(-5.f);
    simulate(*module, .01f, frame);
    if (module->loop.periods[0] != base ||
        std::abs(module->snappedMainValue(ComputerscarePhlooper::LENGTH) * module->loop.size - base) > 1.f)
      throw std::runtime_error("Offset moved the main Length or its tooltip");
    auto* state = module->dataToJson();
    auto restored = std::unique_ptr<ComputerscarePhlooper>(static_cast<ComputerscarePhlooper*>(modelPhlooperPreview->createModule()));
    for (int i=0;i<ComputerscarePhlooper::PARAMS;++i) restored->params[i].setValue(module->params[i].getValue());
    restored->dataFromJson(state); json_decref(state);
    restored->loop.size = module->loop.size;
    for (int i=0;i<16;++i) std::copy(module->loop.audio[i].get(), module->loop.audio[i].get()+module->loop.size*2, restored->loop.audio[i].get());
    simulate(*restored, .01f, frame);
    if (restored->loop.periods[0] != base)
      throw std::runtime_error("Stable beat length did not survive patch serialization");
    save("20-offset-eighth-stable-length");
    module->params[ComputerscarePhlooper::LENGTH].setValue(1.f);

    module->params[ComputerscarePhlooper::MODE].setValue(0.f);
    module->params[ComputerscarePhlooper::OFFSET].setValue(oldOffset);
    save("19-unclocked-time-no-marks");
  }

  playback.sixteenLoops();
  if (std::getenv("PHLOOPER_SELECTOR_CHECKS")) {
    auto overlay = std::unique_ptr<ui::MenuOverlay>(new ui::MenuOverlay);
    PhlooperChoice* count = nullptr;
    PhlooperChoice* expansion = nullptr;
    for (auto* parent : widget->children)
      for (auto* child : parent->children)
        if (auto* choice = dynamic_cast<PhlooperChoice*>(child)) {
          if (choice->param == ComputerscarePhlooper::COUNT) count = choice;
          if (choice->param == ComputerscarePhlooper::EXPANSION) expansion = choice;
        }
    if (!count || !expansion) throw std::runtime_error("Missing separate loop selector buttons");
    count->activeMenuOverlay = overlay.get();
    save("16-count-pressed");
    count->activeMenuOverlay = nullptr;
    expansion->activeMenuOverlay = overlay.get();
    save("17-expansion-pressed");
    expansion->activeMenuOverlay = nullptr;
  }

  playback.zoomAndOverdub();
  module->params[ComputerscarePhlooper::LOOP_SOLO + 1].setValue(0.f);
  module->params[ComputerscarePhlooper::LOOP_MUTE + 2].setValue(0.f);
  module->params[ComputerscarePhlooper::START].setValue(.08f);
  module->params[ComputerscarePhlooper::LENGTH].setValue(.8f);
  module->params[ComputerscarePhlooper::COUNT].setValue(3.f);
  module->params[ComputerscarePhlooper::CLOCK_RATIO].setValue(3.f);
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].channels = 1;
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(0.f);
  simulate(*module,.01f,frame);
  module->params[ComputerscarePhlooper::RECORD].setValue(1.f);
  for(int pulse=0;pulse<6;++pulse) {
    module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(10.f);
    simulate(*module,.001f,frame);
    module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(0.f);
    simulate(*module,.249f,frame);
  }
  module->params[ComputerscarePhlooper::RECORD].setValue(0.f);
  simulate(*module,.001f,frame);
  capture(widget.get(),output+"/08-clock-queued-stop.png",scale);
  if (!module->queuedRecord.load() || module->clockMarkCount.load()<10)
    throw std::runtime_error("Clock recording must publish queued stop and recorded pulse markers");
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(10.f);
  simulate(*module,.001f,frame);
  if (module->recording.load() || module->queuedRecord.load())
    throw std::runtime_error("Clock edge must finish the queued overdub");
  module->resetRequest = true;
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(0.f);
  module->params[ComputerscarePhlooper::CLOCK_RATIO].setValue(-1.f);
  simulate(*module,.01f,frame);
  module->params[ComputerscarePhlooper::RECORD].setValue(1.f);
  simulate(*module,.01f,frame);
  if (module->loop.initial) throw std::runtime_error("Initial recording started before its clock");
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(10.f);
  simulate(*module,.001f,frame);
  if (!module->loop.initial) throw std::runtime_error("First divided clock must start initial recording");
  module->params[ComputerscarePhlooper::RECORD].setValue(0.f);
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(0.f);
  simulate(*module,.249f,frame);
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(10.f);
  simulate(*module,.001f,frame);
  if (!module->loop.initial) throw std::runtime_error("Divided clock stopped initial recording too early");
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(0.f);
  simulate(*module,.249f,frame);
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].setVoltage(10.f);
  simulate(*module,.001f,frame);
  if (module->loop.initial || std::abs(module->loop.size-24000)>2)
    throw std::runtime_error("Divided clock must finish a precisely half-second initial recording");
  if (std::abs(module->recordedBeatFrames.load()-24000.f)>2.f)
    throw std::runtime_error("Recorded beats must retain the divided clock interval");
  module->params[ComputerscarePhlooper::MODE].setValue(3.f);
  module->params[ComputerscarePhlooper::OFFSET].setValue(11.f);
  module->params[ComputerscarePhlooper::COUNT].setValue(3.f);
  module->params[ComputerscarePhlooper::LENGTH].setValue(.625f);
  module->inputs[ComputerscarePhlooper::WRITE_CLOCK].channels=0;
  simulate(*module,.05f,frame);
  if (std::abs(module->loop.periods[1]-22500.)>2.)
    throw std::runtime_error("Beat mode must offset playback by 5/16 of the recorded beat: " + std::to_string(module->loop.periods[1]) + " size=" + std::to_string(module->loop.size) + " beat=" + std::to_string(module->recordedBeatFrames.load()) + " hold=" + std::to_string(module->params[ComputerscarePhlooper::HOLD].getValue()) + " offset=" + std::to_string(module->offsetFor(1,3,false)));
  save("09-recorded-beats");
  double retainedBeatLength = module->loop.periods[0];
  module->params[ComputerscarePhlooper::OFFSET].setValue(-4.f);
  simulate(*module,.05f,frame);
  if (std::abs(module->loop.periods[0] - retainedBeatLength) > 1. ||
      std::abs(module->loop.periods[1] - (retainedBeatLength - module->recordedBeatFrames.load()/12.)) > 2.)
    throw std::runtime_error("Minus 1/12 must shorten loop two by one twelfth of a clock-mark division");
  save("10-minus-twelfth-beat");
  module->params[ComputerscarePhlooper::OFFSET].setValue(6.5f);
  module->params[ComputerscarePhlooper::START].setValue(.17f);
  module->params[ComputerscarePhlooper::LENGTH].setValue(.57f);
  simulate(*module,.05f,frame);
  save("11-odd-beat-grid");
  if (std::abs(module->loop.sourceStart(0)-4080.)>1.)
    throw std::runtime_error("Beat quantization must leave Start freely positioned at the knob value");

  if (std::abs(module->getParamQuantity(ComputerscarePhlooper::LENGTH)->getDisplayValue() -
               module->loop.periods[0] / module->recordedBeatFrames.load()) > .01f)
    throw std::runtime_error("Length tooltip must report the same snapped length used by playback");



  auto* lengthKnob = widget->getParam(ComputerscarePhlooper::LENGTH);
  auto* lengthQuantity = module->getParamQuantity(ComputerscarePhlooper::LENGTH);
  std::string formattedLength = lengthQuantity->getDisplayValueString();
  lengthQuantity->setDisplayValueString(formattedLength);
  if (lengthQuantity->getDisplayValueString() != formattedLength)
    throw std::runtime_error("Beat Length fractions must round-trip through the value editor");
  bool showTooltips = settings::tooltips;
  settings::tooltips = true;
  lengthKnob->createTooltip();
  auto* tooltip = APP->scene->children.back();
  APP->scene->removeChild(tooltip);
  widget->addChild(tooltip);
  tooltip->step();
  tooltip->box.pos = Vec(98, 205);
  capture(widget.get(), output+"/12-beat-length-tooltip.png", scale, false);
  widget->removeChild(tooltip);
  APP->scene->addChild(tooltip);
  lengthKnob->destroyTooltip();
  settings::tooltips = showTooltips;
  PhlooperView* loopView = nullptr;
  for (auto* child : widget->children)
    if (auto* candidate = dynamic_cast<PhlooperView*>(child)) loopView = candidate;
  if (!loopView) throw std::runtime_error("Phlooper loop-point view is missing");
  loopView->rememberDrag(1, false);
  auto dragBase = loopView->dragRegion;
  float grid = std::abs(phlooper::beatValue(module->params[ComputerscarePhlooper::OFFSET].getValue())) *
               module->recordedBeatFrames.load() / module->frames.load();
  auto snapped = phlooper::dragLoopPointOnGrid({dragBase.x,dragBase.y},false,
                  grid*.7f,48.f/module->frames.load(),
                  float(phlooper::capacity)/module->frames.load(),grid,
                  loopView->requestedRegion(1,false,1).x);
  loopView->applyRegion({snapped.start,snapped.end});
  simulate(*module,.01f,frame);
  auto actual = loopView->requestedRegion(1);
  if (std::abs(actual.y-snapped.end)>1e-5 || std::abs(actual.x-dragBase.x)>1e-5)
    throw std::runtime_error("Snapped handle edits must preserve the other point and reach playback");
  loopView->dragVoice=-1;
  save("13-snapped-custom-handle");
  std::puts("Phlooper clocked initial recording, overdub, queued indicators and waveform marker checks passed");
  module->params[ComputerscarePhlooper::STOP].setValue(1);
  module->inputs[ComputerscarePhlooper::RESTART_TRIG].channels=3;
  for(int ch=0;ch<3;++ch)module->inputs[ComputerscarePhlooper::RESTART_TRIG].setVoltage(0,ch);
  simulate(*module,.001f,frame);
  unsigned blink=module->startBlink[1].load();
  module->inputs[ComputerscarePhlooper::RESTART_TRIG].setVoltage(10,1);
  simulate(*module,.001f,frame);widget->step();
  if(module->startBlink[1].load()!=blink+1 || loopView->startFlash(1)<.8f)throw std::runtime_error("Restart trigger must flash its loop's start bracket");
  simulate(*module,.001f,frame);
  if(module->startBlink[1].load()!=blink+1)throw std::runtime_error("Held restart gate must not repeatedly flash");
  module->compactUi=true;widget->step();capture(widget.get(),output+"/15-start-bracket-blink.png",scale);
  module->compactUi=false;widget->step();
  loopView->startBlinkTime[1]-=1.;
  if(loopView->startFlash(1)!=0)throw std::runtime_error("Bracket flash must fade back to its normal color");
  checkMaxVisual(widget.get(),module->compactUi,output+"/14-max-visual.png",scale);
  widget.reset();

  // Context destroys graphics before terminating GLFW. No settings are saved.
  return 0;
}
