void benchmarkEditor(widget::Widget* widget, widget::FramebufferWidget* framebuffer, float scale) {
  std::vector<double> samples;
  for(int batch=0;batch<5;++batch){
    glFinish();auto start=std::chrono::steady_clock::now();
    for(int frame=0;frame<20;++frame){widget->step();framebuffer->render(math::Vec(scale,scale));}
    glFinish();samples.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/20.);
  }
  std::sort(samples.begin(),samples.end());
  std::printf("Blunch editor benchmark: %.3f ms/frame median (step + native render, 16 rows)\n",samples[2]);
}

void renderBlunchControls(plugin::Plugin& plugin, const std::string& output,
                          float scale) {
  auto require = [](bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
  };
  modelBlunchPreview->plugin = &plugin;
  checkBlunchRepeatSequences(modelBlunchPreview);
  checkBlunchTransportSave(modelBlunchPreview);
  checkBlunchSettings(modelBlunchPreview, output, scale);
  checkBlunchScanning(modelBlunchPreview);
  checkBlunchTimeBake(modelBlunchPreview,output,scale);
  checkBlunchGates(modelBlunchPreview);
  checkBlunchRowSelection(modelBlunchPreview,[&](app::ModuleWidget* widget){capture(widget,output+"/all-line-advance-off.png",scale);});
  checkBlunchLineMenus(modelBlunchPreview, output, scale);
  checkBlunchFormulaLayers(modelBlunchPreview);
  checkBlunchThreadHandoff(modelBlunchPreview);
  checkBlunchSeedBoundaries(modelBlunchPreview);
  checkBlunchSkipProbability(modelBlunchPreview);
  checkBlunchRandomModes(modelBlunchPreview,[&](app::ModuleWidget* widget){capture(widget,output+"/11-random-modes.png",scale);});
  checkBlunchChannelSync(modelBlunchPreview);
  auto* module =
      static_cast<ComputerscareBlunch*>(modelBlunchPreview->createModule());
  module->params[ComputerscareBlunch::LIVE_APPLY_PARAM].setValue(0);
  module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_IMMEDIATE);
  require(module->playbackDisplayStyle == 1, "New modules default to Minimal blinkers");
  require(module->params[ComputerscareBlunch::POLY_CHANNELS_PARAM].getValue() == 0.f,
          "New modules default to automatic polyphony");
  {
    auto draft = std::unique_ptr<ComputerscareBlunch>(
        static_cast<ComputerscareBlunch*>(modelBlunchPreview->createModule()));
    draft->params[ComputerscareBlunch::LIVE_APPLY_PARAM].setValue(0);
    for (int ch = 0; ch < 2; ++ch) {
      draft->runningLineTexts[ch].clear();
      draft->sequenceEditorStates[ch].text = "120bpm";
      require(draft->commitLineForChannel(ch, 0, true), "pending test baseline compiles");
      draft->focusedChannel = ch;
      draft->sequenceEditorStates[ch].text = "140bpm";
      draft->inspectFocusedLine(0, false);
      require(draft->channelHasPendingFormula(ch), "edited formula marks channel pending");
      for (int loop = 0; loop < 3; ++loop) draft->moveToNextLine(false);
      require(draft->sequencers[ch].activeLineText == "120bpm",
              "looping never submits edited text automatically");
    }
    draft->sequenceEditorStates[0].text = "120bpm";
    draft->focusedChannel = 0;
    draft->inspectFocusedLine(0, false);
    require(!draft->channelHasPendingFormula(0), "reverting an edit clears pending");
    draft->sequenceEditorStates[0].text = "140bpm";
    draft->inspectFocusedLine(0, false);
    draft->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_CLOCK);
    for (int ch = 0; ch < 2; ++ch) {
      draft->focusedChannel = ch;
      require(draft->executeLine(0, true), "submitted drafts queue independently");
      require(draft->sequencers[ch].activeLineText == "120bpm", "Wait keeps old formula until boundary");
    }
    draft->focusedChannel = 1;
    blunchProcessingChannel = 0;
    require(draft->activatePendingLineAtBoundary(ComputerscareBlunch::WAIT_BOUNDARY_CLOCK, true),
            "queued channel activates even while another channel is focused");
    require(!draft->channelHasPendingFormula(0) && draft->channelHasPendingFormula(1),
            "activation clears only its own pending indicator");
    blunchProcessingChannel = 1;
    require(draft->activatePendingLineAtBoundary(ComputerscareBlunch::WAIT_BOUNDARY_CLOCK, true),
            "second channel retains its queued formula");
    blunchProcessingChannel = -1;
    draft->focusedChannel = 0;
    draft->runningLineTexts[0].clear();
    draft->sequenceEditorStates[0].text = "120bpm\n90bpm";
    draft->commitLine(0, true);
    draft->sequenceEditorStates[0].text = "120bpm\n150bpm";
    draft->moveToNextLine(false);
    require(draft->sequencers[0].activeLineText == "90bpm" && draft->channelHasPendingFormula(0),
            "page advance retains the submitted version of edited lines");
    draft->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_IMMEDIATE);
    draft->executeLine(1, true);
    require(draft->sequencers[0].activeLineText == "150bpm" && !draft->channelHasPendingFormula(0),
            "explicit submit applies edits and clears pending");
  }
  APP->engine->addModule(module);
  auto widget = std::unique_ptr<ComputerscareBlunchWidget>(
      static_cast<ComputerscareBlunchWidget*>(
          modelBlunchPreview->createModuleWidget(module)));
  const char* formulas[] = {"120bpm",  "[300 400]ms",   "(.5 .7 (.3 .4))s",
                            "90bpm@4", "{100|140}bpm",  "250ms ~250ms",
                            "2hz",     "[110 130]bpm@2"};
  for (int ch = 0; ch < 16; ++ch) {
    module->runningLineTexts[ch].clear();
    module->sequenceEditorStates[ch].text = formulas[ch % 8];
    if (ch == 1) module->sequenceEditorStates[ch].text += "\n180bpm";
    require(module->commitLineForChannel(ch, 0, true),
            "preview formula must compile");
    module->sequencers[ch].running = true;
  }
  {
    auto line = getLineInfo(module->sequenceEditorStates[0].text, 0);
    auto displaySequence = module->sequencers[0];
    displaySequence.activeClockDisplayPulse = 1.f;
    for (int style = 0; style < 5; ++style) for (bool bars : {false, true}) {
      std::vector<ComputerscareTextHighlight> highlights;
      addBlunchSequencerHighlights(highlights, displaySequence, line, line, true, style, bars);
      require(!highlights.empty(), "Blinker style retains the active token");
      if (style == 3)
        for (const auto& highlight : highlights)
          require(!highlight.hasBorder && !highlight.hasForeground && !highlight.hasBackground,
                  "Off removes blinkers while leaving Bars independent");
      require((highlights.front().backgroundDistortion > 0.f) == (style <= 1 || style == 4),
              "Full and Minimal share the polygon geometry");
      require(highlights.front().hasBorder == (style == 0 || style == 4) &&
                  highlights.front().hasForeground == (style == 2),
              "Bars do not change the chosen blinker style");
      bool hasBars = false;
      for (const auto& highlight : highlights) hasBars |= highlight.hasProgress;
      require(hasBars == bars, "Bars switch works with every blinker style");
    }
  }
  {
    auto sequence = module->sequencers[0];
    sequence.activeClockDisplayPulse = 0.f;
    auto line = getLineInfo(module->sequenceEditorStates[0].text, 0);
    std::vector<ComputerscareTextHighlight> highlights;
    addBlunchSequencerHighlights(highlights, sequence, line, line, true, 4, false);
    for (const auto& highlight : highlights)
      require(!highlight.hasBorder && !highlight.hasBackground && !highlight.hasForeground,
              "Border blinker disappears between triggers");
  }
  module->params[ComputerscareBlunch::POLY_CHANNELS_PARAM].setValue(8.f);
  module->returnToChannelsView();
  widget->step();
  auto* editor = static_cast<BlunchTextEditor*>(widget->editor);
  // The preview scene can retain Rack's startup menus; dismiss them before
  // testing panel focus rather than intentionally deferring focus to a menu.
  for (auto* child : APP->scene->children)
    if (auto* overlay = dynamic_cast<ui::MenuOverlay*>(child))
      overlay->requestDelete();
  APP->event->setSelectedWidget(editor);
  auto key = [&](int code, int mods = 0) {
    widget::EventContext context;
    widget::Widget::SelectKeyEvent event;
    event.context=&context;event.key=code;event.mods=mods;event.action=GLFW_PRESS;
    editor->onSelectKey(event);widget->step();
  };
  {
    auto pressTransport = [&](BlunchChannelTransport* button) {
      widget::EventContext context;
      widget::Widget::ButtonEvent event;
      event.context = &context;
      event.button = GLFW_MOUSE_BUTTON_LEFT;
      event.action = GLFW_PRESS;
      button->onButton(event);
      event.action = GLFW_RELEASE;
      button->onButton(event);
      module->processControlRequests();
      widget->step();
    };
    module->params[ComputerscareBlunch::POLY_CHANNELS_PARAM].setValue(16.f);
    module->controlSelection.selectOnly(14);
    module->focusControlRow();widget->step();
    pressTransport(widget->channelStop);
    require(widget->channelPlay->tooltipText() == "Channel 15: stopped" &&
                widget->channelStop->tooltipText() == "Stop channel 15",
            "Transport tooltips identify the focused channel and playback state");
    require(!module->sequencers[14].running && module->sequencers[1].running &&
                !widget->channelPlay->isPressed(),
            "Stop button affects only the focused channel and clears Play state");
    pressTransport(widget->channelPlay);
    require(module->sequencers[14].running && widget->channelPlay->isPressed(),
            "Play button starts the focused channel and reflects playback");
    require(widget->channelPlay->tooltipText() == "Channel 15: playing",
            "Play tooltip follows the channel playback state");
    capture(widget.get(), output + "/02-playing-transport.png", scale);
    require(module->sequencers[14].activeHighlightEnd >
                module->sequencers[14].activeHighlightBegin &&
                module->sequencers[14].clockStartHighPending,
            "Play immediately restores the first highlight and schedules its trigger");
    engine::Module::ProcessArgs startArgs;
    startArgs.sampleRate = 48000.f;
    startArgs.sampleTime = 1.f / 48000.f;
    bool firstTrigger = false;
    for (int i = 0; i < 8; ++i) {
      startArgs.frame = i;
      module->process(startArgs);
      firstTrigger |= module->sequencers[14].activeClockOutputHigh;
    }
    require(firstTrigger && module->sequencers[14].activeClockDisplayPulse > .9f,
            "Play emits its initial trigger and display blink without waiting a beat");
    pressTransport(widget->channelPlay);
    require(module->sequencers[14].running,
            "Play button keeps an already playing selection running");
    pressTransport(widget->channelPlay);
    module->params[ComputerscareBlunch::POLY_CHANNELS_PARAM].setValue(8.f);
  }
  module->controlSelection.selectOnly(1);module->focusControlRow();widget->step();
  auto allText=module->channelsEditorState.text;
  key(GLFW_KEY_ENTER);key(GLFW_KEY_KP_ENTER);
  require(module->showingChannelsView()&&module->channelsEditorState.text==allText,"Enter in All edit view neither navigates nor inserts rows");
  key(GLFW_KEY_TAB);require(module->showingSequenceView(),"Tab opens channel in edit mode");
  key(GLFW_KEY_TAB);require(module->showingChannelsView(),"Tab returns to All in edit mode");
  key(GLFW_KEY_TAB);
  key(GLFW_KEY_ESCAPE);require(module->showingChannelsView(),"Escape returns to All in edit mode");
  {
    auto restored = std::unique_ptr<ComputerscareBlunch>(
        static_cast<ComputerscareBlunch*>(modelBlunchPreview->createModule()));
    auto data =
        std::unique_ptr<json_t, void (*)(json_t*)>(json_object(), json_decref);
    json_t* texts = json_array();
    for (int ch = 0; ch < 16; ++ch)
      json_array_append_new(texts, json_string(""));
    json_object_set_new(data.get(), "channelTexts", texts);
    restored->dataFromJson(data.get());
    for (const auto& seq : restored->sequencers)
      require(seq.activeProgram.empty(),
              "restored blank channels do not play startup examples");
    json_array_set_new(texts, 0, json_string("2"));
    json_object_set_new(data.get(), "defaultNumberUnit", json_string("s"));
    restored->dataFromJson(data.get());
    require(std::fabs(restored->sequencers[0].activeClockSpec.periodSeconds -
                      2.f) < .001f,
            "saved default unit applies before restored programs compile");
    json_array_set_new(texts, 0, json_string("not-a-formula"));
    restored->dataFromJson(data.get());
    require(restored->sequencers[0].activeProgram.empty(),
            "invalid restored formula does not retain a previous program");
  }
  // Physical row spacing stays fixed while the glyph height changes.
  // Compare mouse/caret boundaries with actual rendered glyph advances, not
  // another unscaled layout. Long lines expose cumulative spacing errors.
  {
    auto savedStyle = editor->style;
    auto savedText = editor->text;
    editor->style.lineWrapping = false;
    editor->text = "120bpm 300ms 4hz 120bpm 300ms 4hz 120bpm 300ms";
    auto font = APP->window->loadFont(asset::system(editor->style.fontPath));
    NVGcontext* vg = APP->window->vg;
    for (float width : {0.f, .23f, -.19f}) {
      for (float height : {0.f, .069f, .3f}) {
        editor->style.fontWidthOffset = width;
        editor->style.fontHeightOffset = height;
        float sx = 1.f + width, sy = 1.f + height;
        nvgSave(vg);
        nvgResetTransform(vg);
        float zoom = editor->getAbsoluteZoom();
        nvgScale(vg, zoom * sx, zoom * sy);
        nvgFontFaceId(vg, font->handle);
        nvgFontSize(vg, editor->style.fontSize);
        nvgTextLetterSpacing(vg, editor->style.letterSpacing);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
        auto rendered = ComputerscareTextEditorLayout::build(
            vg, editor->text, Vec(10000.f, editor->box.size.y / sy), editor->style);
        const auto& row = rendered.rows.front();
        NVGglyphPosition glyphs[128];
        int count = nvgTextGlyphPositions(vg, row.x, row.y,
                                        editor->text.c_str(), nullptr, glyphs, 128);
        nvgRestore(vg);
        for (int g = 1; g < count; ++g) {
          int offset = glyphs[g].str - editor->text.c_str();
          Vec mouse(glyphs[g].x * sx, (row.top + row.bottom) * .5f * sy);
          require(editor->getTextPosition(mouse) == offset,
                  "mouse caret matches rendered glyphs across font scales and long lines");
        }
      }
    }
    editor->style = savedStyle;
    editor->text = savedText;
  }
  auto layout = [&]() {
    auto font = APP->window->loadFont(asset::system(editor->style.fontPath));
    nvgFontFaceId(APP->window->vg, font->handle);
    nvgFontSize(APP->window->vg, editor->style.fontSize);
    float sy = std::max(.5f, 1.f + editor->style.fontHeightOffset);
    return ComputerscareTextEditorLayout::build(
        APP->window->vg, editor->text,
        Vec(editor->box.size.x, editor->box.size.y / sy), editor->style);
  };
  auto normal = layout();
  float normalHeight = normal.metrics.lineHeight *
                       std::max(.5f, 1.f + editor->style.fontHeightOffset);
  require(normal.rows.size() == 16 &&
              normal.rows.back().bottom *
                      std::max(.5f, 1.f + editor->style.fontHeightOffset) <=
                  editor->box.size.y,
          "all sixteen rows fit at the default spacing");
  module->params[ComputerscareBlunch::EDITOR_FONT_HEIGHT_PARAM].setValue(.3f);
  widget->step();
  auto tall = layout();
  require(std::fabs(tall.metrics.lineHeight *
                        std::max(.5f, 1.f + editor->style.fontHeightOffset) -
                    normalHeight) < .001f,
          "text height does not change row spacing");
  module->params[ComputerscareBlunch::EDITOR_FONT_HEIGHT_PARAM].setValue(0.f);
  module->params[ComputerscareBlunch::EDITOR_LINE_HEIGHT_PARAM].setValue(.75f);
  widget->step();
  auto spacedRows = layout();
  float scaleY = std::max(.5f, 1.f + editor->style.fontHeightOffset);
  require(std::fabs(spacedRows.metrics.lineHeight * scaleY - normalHeight) < .001f,
          "Steady line height ignores the spacing slider");
  module->params[ComputerscareBlunch::EDITOR_LINE_HEIGHT_PARAM].setValue(0.f);
  module->editorFitLines = false;
  widget->step();
  auto natural = layout();
  module->params[ComputerscareBlunch::EDITOR_LINE_HEIGHT_PARAM].setValue(.5f);
  widget->step();
  require(std::fabs(layout().metrics.lineHeight - natural.metrics.lineHeight * 1.5f) < .001f,
          "Line height adjusts text-sized rows when steady height is off");
  module->params[ComputerscareBlunch::EDITOR_LINE_HEIGHT_PARAM].setValue(0.f);
  widget->step();
  {
    auto saved = std::unique_ptr<json_t, void(*)(json_t*)>(module->dataToJson(), json_decref);
    auto restored = std::unique_ptr<ComputerscareBlunch>(
        static_cast<ComputerscareBlunch*>(modelBlunchPreview->createModule()));
    restored->dataFromJson(saved.get());
    require(!restored->editorFitLines, "Fit lines preference survives patch saving");
  }
  module->params[ComputerscareBlunch::EDITOR_FONT_SIZE_PARAM].setValue(20.f);
  widget->step();
  require(layout().metrics.lineHeight > natural.metrics.lineHeight,
          "Unfitted rows follow font size");
  module->params[ComputerscareBlunch::EDITOR_FONT_SIZE_PARAM].setValue(14.f);
  module->params[ComputerscareBlunch::EDITOR_FONT_HEIGHT_PARAM].setValue(.3f);
  widget->step();
  auto naturalTall = layout();
  require(naturalTall.metrics.lineHeight * (1.f + editor->style.fontHeightOffset) >
              natural.metrics.lineHeight * (1.f + BLUNCH_FONT_HEIGHT_BASE),
          "Unfitted rows follow text height");
  module->params[ComputerscareBlunch::EDITOR_FONT_HEIGHT_PARAM].setValue(0.f);
  module->editorFitLines = true;
  widget->step();
  // Hit testing must agree with the displayed, independently spaced rows.
  auto click = [&](int row, int mods) {
    auto rows = layout();
    float sy = std::max(.5f, 1.f + editor->style.fontHeightOffset);
    widget::Widget::ButtonEvent event;
    event.action = GLFW_PRESS;
    event.button = GLFW_MOUSE_BUTTON_LEFT;
    event.mods = mods;
    event.pos =
        Vec(10.f, (rows.rows[row].top + rows.metrics.lineHeight * .5f) * sy);
    editor->onButton(event);
    widget->step();
  };
  unsigned selected=module->controlSelection.targets();
  click(6, GLFW_MOD_CONTROL);
  require(module->controlSelection.targets() == (selected | (1u << 6)),
          "modifier click adds clicked channel");
  click(6, GLFW_MOD_CONTROL);
  require(module->controlSelection.targets() == selected,
          "modifier click removes clicked channel");
  click(4, 0);
  require(module->controlSelection.targets() == (1u << 4),
          "plain click replaces selection");
  module->controlSelection.selectOnly(1);
  module->controlSelection.moveTo(3, true);
  module->controlSelection.moveTo(14, false);
  module->controlSelection.toggleFocused();
  module->focusControlRow();
  widget->step();
  require(editor->getCursorLine() == module->controlSelection.focus,
          "focus border follows the control cursor after a programmatic move");
  capture(widget.get(), output + "/01-editor-selection.png", scale, true,
          std::getenv("BLUNCH_EDITOR_BENCHMARK") ? benchmarkEditor : nullptr);
  module->sequenceEditorStates[0].text = "140bpm";
  module->sequenceEditorStates[2].text = "100bpm";
  module->refreshChannelsEditorState();
  widget->step();
  require(module->channelHasPendingFormula(0) && module->channelHasPendingFormula(2),
          "All view marks pending edits on multiple channels");
  require(!widget->channelPlay->pending(),
          "other channels' pending edits do not affect the focused Play button");
  module->controlSelection.selectOnly(0);
  module->focusControlRow();
  widget->step();
  require(widget->channelPlay->tooltipText() == "Apply / start channel 1 [Mod+Enter]" &&
              widget->channelCancel->tooltipText() == "Discard Draft for channel 1 (Shift: discard Next too)",
          "pending tooltips describe the action and target channel");
  require(widget->channelPlay->pending() && !widget->channelPlay->isPressed(),
          "Play stays raised for its channel's pending formula while playback continues");
  require(widget->channelCancel->visible &&
              widget->channelCancel->box.pos.x > widget->channelStop->box.pos.x,
          "Cancel is always present to the right of Stop");
  capture(widget.get(), output + "/03-pending-formulas.png", scale);
  widget::Widget::ButtonEvent pendingClick;
  pendingClick.button = GLFW_MOUSE_BUTTON_LEFT;
  pendingClick.action = GLFW_PRESS;
  module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_IMMEDIATE);
  widget->channelPlay->onButton(pendingClick);
  require(module->sequencers[0].activeLineText == "140bpm" &&
              !module->channelHasPendingFormula(0),
          "Play submits pending text instead of stopping the old formula");
  module->sequenceEditorStates[0].text = "150bpm";
  module->refreshChannelsEditorState();
  widget->step();
  widget->channelCancel->onButton(pendingClick);
  pendingClick.action = GLFW_RELEASE;
  widget->channelCancel->onButton(pendingClick);
  widget->step();
  require(module->sequenceEditorStates[0].text == "140bpm" &&
              module->sequencers[0].activeLineText == "140bpm" &&
              !module->channelHasPendingFormula(0) &&
              module->channelHasPendingFormula(2),
          "Cancel restores only its channel's submitted text without interrupting playback");
  require(widget->channelCancel->tooltipText() == "Channel 1: no changes",
          "Cancel tooltip updates after reverting");
  require(widget->channelCancel->visible && !widget->channelPlay->pending(),
          "Cancel remains visible when no changes are pending");

  module->focusedChannel = 1;
  module->editorViewMode = BlunchEditorViewMode::Sequence;
  module->selectedLine = 0;
  module->selectedLineDirty = true;
  module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_PAGE);
  module->sequenceEditorStates[1].text = "4hz\n5hz";
  require(module->executePage(), "UI page staging compiles");
  module->sequenceEditorStates[1].text = "6hz\n5hz";
  module->sequenceEditorStates[1].dirty = true;
  module->editorViewDirty = true;
  widget->step();
  capture(widget.get(), output + "/04-draft-channel.png", scale);
  auto layerKey = [&](int key, int action = GLFW_PRESS, int mods = 0) {
    widget::Widget::SelectKeyEvent e;
    e.key = key; e.action = action; e.mods = mods;
    editor->onSelectKey(e);
    widget->step();
  };
  module->setFormulaLayer(ComputerscareBlunch::FormulaLayer((module->formulaLayer + 1) % 3));
  widget->step();
  require(module->visibleLayer() == ComputerscareBlunch::NEXT && editor->readOnly &&
              editor->text == "4hz\n5hz" && module->sequenceEditorStates[1].text == "6hz\n5hz",
          "Next view is read-only and preserves newer Draft text");
  require(widget->channelLabel->viewIndicator()=="Next", "Header identifies the read-only Next view");
  capture(widget.get(), output + "/05-next-channel.png", scale);
  layerKey(GLFW_KEY_F7);
  require(module->visibleLayer() == ComputerscareBlunch::NOW && editor->text != "4hz\n5hz",
          "F7 cycles Next to Now");
  layerKey(GLFW_KEY_F7, GLFW_RELEASE);
  require(module->visibleLayer() == ComputerscareBlunch::NOW,
          "F7 release leaves the selected layer unchanged");
  layerKey(GLFW_KEY_F7);
  require(module->visibleLayer() == ComputerscareBlunch::DRAFT, "F7 cycles Now back to Draft");
  layerKey(GLFW_KEY_F7);
  require(module->visibleLayer() == ComputerscareBlunch::NEXT && editor->text == "4hz\n5hz", "F7 cycles Draft to Next without losing edits");
  std::string nextBeforeUndo = editor->text;
  layerKey(GLFW_KEY_Z, GLFW_PRESS, RACK_MOD_CTRL);
  require(editor->text == nextBeforeUndo, "Undo cannot modify read-only Next");
  module->setFormulaLayer(ComputerscareBlunch::FormulaLayer((module->formulaLayer + 1) % 3));
  widget->step();
  require(widget->channelLabel->viewIndicator()=="Now", "Header identifies the read-only Now view");
  capture(widget.get(), output + "/06-now-channel.png", scale);
  module->setFormulaLayer(ComputerscareBlunch::FormulaLayer((module->formulaLayer + 1) % 3));
  widget->step();
  require(widget->channelLabel->viewIndicator().empty(), "Draft has no header indicator");
  require(module->visibleLayer() == ComputerscareBlunch::DRAFT && !editor->readOnly &&
              editor->text == "6hz\n5hz", "Cycling views restores editable Draft");
  module->setFormulaLayer(ComputerscareBlunch::FormulaLayer((module->formulaLayer + 1) % 3));
  widget->step();
  widget::Widget::SelectTextEvent draftTyping;
  draftTyping.codepoint = '7';
  editor->onSelectText(draftTyping);
  widget->step();
  require(module->visibleLayer() == ComputerscareBlunch::DRAFT &&
              module->pendingFormulas[1].lines.at(0).text == "4hz" &&
              module->sequenceEditorStates[1].text != "6hz\n5hz",
          "Typing in Next returns to Draft without overwriting the queue");
  editor->undo();
  widget->step();
  require(module->sequenceEditorStates[1].text == "6hz\n5hz",
          "Draft undo survives switching between layer views");
  layerKey(GLFW_KEY_ENTER, GLFW_PRESS, RACK_MOD_CTRL | GLFW_MOD_SHIFT);
  require(module->pendingFormulas[1].page && module->pendingFormulas[1].lines.at(0).text == "6hz",
          "Ctrl/Cmd+Shift+Enter stages a whole page through the real editor");
  module->sequenceEditorStates[1].text = "7hz\n5hz";
  module->sequenceEditorStates[1].dirty = true;
  widget->step();
  layerKey(GLFW_KEY_ESCAPE);
  require(module->showingSequenceView() && editor->state == &module->sequenceEditorStates[1] &&
              module->sequenceEditorStates[1].text == "6hz\n5hz" && module->channelHasNext(1),
          "First Escape discards only Draft and keeps the channel editor open");
  layerKey(GLFW_KEY_ESCAPE);
  require(module->showingSequenceView() && !module->pendingFormulas[1].lines.count(0) &&
              module->pendingFormulas[1].lines.count(1),
          "Second Escape unstages only the focused line");
  layerKey(GLFW_KEY_ESCAPE);
  require(module->showingChannelsView() && module->pendingFormulas[1].lines.count(1),
          "Escape from an unchanged line returns to All without discarding other lines");
  // A readable mixed-state page for visual review: both, queued, draft,
  // unchanged/running, and another draft.
  module->focusedChannel = 1;
  module->editorViewMode = BlunchEditorViewMode::Sequence;
  module->setFormulaLayer(ComputerscareBlunch::DRAFT);
  module->runningLineTexts[1].clear();
  module->pendingFormulas[1] = ComputerscareBlunch::PendingFormula{};
  module->sequenceEditorStates[1].text = "120bpm\n250ms\n2hz\n[300 400]ms\n90bpm@4";
  require(module->commitLineForChannel(1, 3, true), "mixed-state preview baseline compiles");
  module->sequencers[1].running = true;
  module->sequenceEditorStates[1].text = "130bpm\n300ms\n2hz\n[300 400]ms\n90bpm@4";
  module->executePage();
  module->sequenceEditorStates[1].text = "140bpm\n300ms\n2.5hz\n[300 400]ms\n100bpm@4";
  module->selectedLine = 3;
  module->selectedLineDirty = true;
  module->sequenceEditorStates[1].dirty = true;
  module->editorViewDirty = true;
  widget->step();
  require(module->lineHasDraft(1, 0) && module->pendingFormulas[1].lines.count(0) &&
              !module->lineHasDraft(1, 1) && module->pendingFormulas[1].lines.count(1) &&
              module->lineHasDraft(1, 2) && !module->pendingFormulas[1].lines.count(2),
          "mixed-state Channel 2 preview contains both, queued-only, and draft-only rows");
  capture(widget.get(), output + "/07-channel-2-mixed-states.png", scale);
  module->focusedChannel = 0;
  module->channelsCursorChannel = 0;
  module->runningLineTexts[0].clear();
  module->pendingFormulas[0] = ComputerscareBlunch::PendingFormula{};
  module->sequenceEditorStates[0].text = "120bpm\n240bpm";
  module->commitLine(1,true);
  module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_IMMEDIATE);
  module->sequenceEditorStates[0].text = "90bpm\n[300 400]ms";
  module->executePage();
  module->openFocusedChannelEditPage();
  module->setFormulaLayer(ComputerscareBlunch::DRAFT);
  widget->step();
  capture(widget.get(), output + "/08-channel-draft-applied.png", scale);

  module->params[ComputerscareBlunch::AUTO_ADVANCE_PARAM].setValue(0);
  module->commitLine(0,true);
  widget->step();editor->setCursorLine(1);
  key(GLFW_KEY_ENTER,RACK_MOD_CTRL);
  require(module->sequencers[0].activeLine==1 && module->sequencers[0].running,
          "Ctrl/Cmd+Enter starts the focused channel line with Line advance off");
  module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_LINE);
  editor->setCursorLine(0);key(GLFW_KEY_ENTER,RACK_MOD_CTRL);
  require(!module->channelHasNext(0) && module->sequencers[0].activeLine==0,
          "Focused-line Play bypasses Wait and starts immediately with Line advance off");
  module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_IMMEDIATE);


  module->params[ComputerscareBlunch::POLY_CHANNELS_PARAM].setValue(1);
  module->pendingFormulas[2] = ComputerscareBlunch::PendingFormula{};
  module->runningLineTexts[2].clear();
  module->sequencers[2] = BlunchSequencerRuntime{};
  module->sequenceEditorStates[2].text = "109.03bpm";
  module->sequenceEditorStates[2].dirty = true;
  module->returnToChannelsView();module->channelsCursorChannel=2;
  module->refreshChannelsEditorState(true);module->editorViewDirty=true;widget->step();
  auto row = getLineInfo(module->channelsEditorState.text, 2);
  auto appearance = computerscareTextRowAppearance(module->channelsEditorState.highlights,row.begin,row.end);
  require(appearance.italic && appearance.opacity == .65f,
          "Inactive draft foreground and base text inherit identical row styling");
  bool draftForeground=false;
  for(const auto& h:module->channelsEditorState.highlights)
    draftForeground |= h.hasForeground && h.begin>=row.begin && h.end<=row.end;
  require(draftForeground,"New inactive-channel text receives a draft foreground");
  capture(widget.get(),output+"/09-inactive-draft.png",scale);

  checkMaxVisual(widget.get(),module->compactUi,output+"/10-max-visual.png",scale);
  {
    auto menu=std::unique_ptr<ui::Menu>(new ui::Menu);
    widget->appendContextMenu(menu.get());
    ui::MenuItem* pulseMenu=nullptr;
    for(auto* child:menu->children)if(auto* item=dynamic_cast<ui::MenuItem*>(child))if(item->text=="Clock output")pulseMenu=item;
    require(!pulseMenu,"Clock output mode is controlled by the panel knob, not the context menu");
  }
  // Theme changes must not move text, alter cursor hit tests, or touch transport.
  module->returnToChannelsView();widget->step();
  auto themeLayout=layout();
  for(int theme=0;theme<4;++theme) {
    module->editorTheme=theme;widget->step();auto themed=layout();
    require(themed.rows.size()==themeLayout.rows.size(),"Themes preserve visible rows");
    for(size_t row=0;row<themed.rows.size();++row)
      require(themed.rows[row].x==themeLayout.rows[row].x&&themed.rows[row].y==themeLayout.rows[row].y&&themed.rows[row].carets==themeLayout.rows[row].carets,"Themes preserve caret and viewport geometry");
    auto* saved=module->dataToJson();
    auto restored=std::unique_ptr<ComputerscareBlunch>(static_cast<ComputerscareBlunch*>(modelBlunchPreview->createModule()));
    restored->dataFromJson(saved);json_decref(saved);
    require(restored->editorTheme==theme,"Editor theme survives patch reload");
  }
  for(int theme : {1,2,0,3}) {
    module->editorTheme=theme;
    module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_IMMEDIATE);
    module->focusedChannel=1;
    module->sequenceEditorStates[1].text="80bpm@3\n{100-120}bpm#4s\n[300 450]ms\n(2 (3 1))hz@9";
    module->commitLineForChannel(1,theme%3,true);module->startSequencer(1);
    module->sequencers[1].activeClockDisplayPulse=.65f;
    module->playbackDisplayStyle=theme==2?2:1;
    module->params[ComputerscareBlunch::POLY_CHANNELS_PARAM].setValue(theme==0?16:6);
    if(theme==1||theme==0) {
      module->returnToChannelsView();
      module->controlSelection.selectOnly(theme==0?3:1);module->controlSelection.moveTo(theme==0?5:2,true);module->focusControlRow();
    } else {
      module->channelsCursorChannel=1;module->openFocusedChannelEditPage();
      module->params[ComputerscareBlunch::WAIT_MODE_PARAM].setValue(ComputerscareBlunch::WAIT_LINE);
      module->sequenceEditorStates[1].text="80bpm@3\n{100-140}bpm#4s\n[300 450]ms\n(2 (3 1))hz@9";
    }
    widget->step();
    capture(widget.get(),output+"/theme-"+computerscare::text_editor::editorTheme(theme).name+".png",scale);
  }
  std::puts("Editor theme persistence and identical viewport/caret geometry checks passed");
  std::puts(
      "Blunch editor UI, transport, mouse, and layout checks passed.");
}
