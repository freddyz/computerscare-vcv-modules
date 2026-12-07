#pragma once
template<class Add,class Require>
void testBeekSequence(const std::string& output,float scale,Add add,Require require,plugin::Model* gainModel) {
  using beekapoo::Module;
  auto* rack=APP->scene->rack;
  auto* voice=add(gainModel,Vec());auto* child=voice->module;
  child->params[0].setValue(.25f);
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(300,0)));
  rack->deselectAll();rack->select(voice,true);owner->collapse();
  for(int p:{0,1,2,5})owner->exposeParameter(child->id,p);
  owner->expose(voice,voice->getInput(0));owner->expose(voice,voice->getOutput(0));
  auto* m=owner->getModule<Module>();
  auto unchangedBank=std::atomic_load(&m->sequenceBank);
  owner->saveGroup();owner->saveGroup();
  require(std::atomic_load(&m->sequenceBank)==unchangedBank,
          "Unchanged panel/group saves reuse the published sequence bank");
  auto saved=[&](int step,int param){for(const auto& v:owner->sequence.steps.at(step))if(v.param==param)return v.getValue();return -99.f;};
  auto select=[&](int step){owner->selectSequenceStep(step);m->process({});};
  require(owner->sequence.steps.size()==1&&m->clockEnabled&&!m->scanEnabled,"One initial step, Clock On and Scan Off");
  {
    bool tooltips=settings::tooltips;settings::tooltips=true;
    auto* button=owner->sequenceButtons[0];APP->event->setHoveredWidget(button);
    auto* tip=button->tooltip.get();
    require(tip&&tip->text.find("Clock on")==0,"Clock tooltip begins with its current state");
    button->action();button->step();
    require(button->tooltip.get()==tip&&tip->text.find("Clock off")==0,"Click updates the open tooltip without leaving the button");
    button->action();button->step();
    require(tip->text.find("Clock on")==0,"Clock tooltip updates again when reenabled");
    APP->event->setHoveredWidget(nullptr);settings::tooltips=tooltips;
  }
  m->clockEnabled=false;
  auto* clockOff=owner->sequenceJson();m->clockEnabled=true;owner->loadSequence(clockOff);json_decref(clockOff);
  require(!m->clockEnabled,"Reload must preserve an explicitly disabled clock");
  require(saved(0,1)==-99,"Momentaries excluded");
  for (int index : {1, 2, 4, 5, 6}) {
    require(!owner->sequenceButtons[index]->isEnabled(), "Single-step transport action must be disabled");
    owner->sequenceButtons[index]->action();
  }
  require(!m->manualClocks && !m->manualResets && saved(0,0)==.25f &&
              owner->sequenceButtons[3]->isEnabled(),
          "Disabled transport actions must do nothing while Save new Sequence Step stays enabled");

  child->params[0].setValue(.5f);owner->refreshSequenceModified();
  require(!owner->sequenceModified&&owner->sequenceStatus()=="1/1","Single live step has no modified marker");
  require(!owner->sequenceButtons[3]->modified()&&!owner->sequenceButtons[4]->modified(),"Single step has no button dots");
  for(int index:{4,5,6}) {
    require(!owner->sequenceButtons[index]->isEnabled(),"Single live step disables Update, Recall and Delete");
    owner->sequenceButtons[index]->action();
  }
  owner->updateSequenceStep();owner->recallSequenceStep();owner->selectSequenceStep(0);
  m->clockEnabled=true;m->scanEnabled=true;m->inputs[Module::ACTIONS_INPUT].channels=9;
  m->inputs[Module::ACTIONS_INPUT].setVoltage(10,Module::CLOCK_CHANNEL);
  m->inputs[Module::ACTIONS_INPUT].setVoltage(10,Module::RESET_CHANNEL);
  m->manualClocks.fetch_add(1);m->manualResets.fetch_add(1);m->process({});
  require(child->params[0].getValue()==.5f&&saved(0,0)==.25f,"Single-step controls and CV cannot restore a stale snapshot");
  m->clockEnabled=false;m->scanEnabled=false;m->inputs[Module::ACTIONS_INPUT].channels=0;m->process({});
  auto checkMenu = [&](bool changed) {
    ui::Menu menu;owner->appendSequenceMenu(&menu);
    int found=0;
    for(auto* widget:menu.children)
      if(auto* item=dynamic_cast<ui::MenuItem*>(widget))
        if(item->text=="Update current step"||item->text=="Recall current step") {
          ++found;require(item->disabled==!changed,"Menu snapshot actions follow multi-step changes");
        }
    require(found==2,"Both snapshot actions remain available in menu");
  };
  checkMenu(false);
  auto singleSave = [&] {
    owner->saveGroup();
    auto* state = m->dataToJson();
    auto* seq = json_object_get(json_object_get(state,"group"),"sequence");
    require(json_is_object(seq)&&!json_object_get(seq,"steps"),
            "Single-step module serialization omits the entire snapshot array");
    auto* uiState = owner->sequenceJson();
    require(!json_object_get(uiState,"steps"),"Single-step history/group serialization also omits snapshots");
    json_decref(uiState);
    require(!json_object_get(state,"contents"),
            "Ordinary single-step saves do not embed a second copy of child parameters");
    return state;
  };
  // Older files with one saved step still load; its stale values must not
  // override the live module, and the next save drops the redundant bank.
  auto* legacy = singleSave();
  auto* legacySteps = json_array();
  json_array_append_new(legacySteps,beekapoo::stepValuesToJson({{child->id,0,.12f}}));
  json_object_set_new(json_object_get(json_object_get(legacy,"group"),"sequence"),"steps",legacySteps);
  m->dataFromJson(legacy);owner->step();m->process({});json_decref(legacy);
  require(child->params[0].getValue()==.5f&&owner->sequence.steps.size()==1,
          "Legacy single-step snapshot does not change the live sound");
  json_decref(singleSave());
  // A full Rack save/load must reconstruct 1/1 from the actual child values.
  m->clockEnabled=true;m->scanEnabled=true;m->clockedScan=true;
  json_decref(singleSave());
  auto singleOwnerId=m->id,singleChildId=child->id;
  auto* singlePatch=APP->engine->toJson();rack->mergeJson(singlePatch);
  rack->clear();APP->history->clear();APP->engine->fromJson(singlePatch);rack->fromJson(singlePatch);json_decref(singlePatch);
  owner=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(singleOwnerId));
  require(owner,"Single-step patch restores Beek");owner->step();m=owner->getModule<Module>();
  child=APP->engine->getModule(singleChildId);require(child,"Single-step patch restores child");
  m->process({});
  require(owner->sequence.steps.size()==1&&m->playingStep==0&&saved(0,0)==.5f&&child->params[0].getValue()==.5f,
          "Omitted bank reconstructs one live step without changing parameters");
  require(m->clockEnabled&&m->scanEnabled&&m->clockedScan,"Single-step saves retain transport settings");
  m->clockEnabled=false;m->scanEnabled=false;m->clockedScan=false;
  json_decref(singleSave());
  owner->appendSequenceStep();
  require(saved(0,0)==.5f&&saved(1,0)==.5f&&m->playingStep==1,
          "First capture starts sequencing from current sound, not stale initial values");
  APP->history->undo();
  require(owner->sequence.steps.size()==1&&!owner->sequenceModified&&child->params[0].getValue()==.5f,
          "Undo first capture returns to live single-step mode");
  child->params[0].setValue(.25f);owner->appendSequenceStep();
  child->params[0].setValue(.5f);owner->refreshSequenceModified();checkMenu(true);
  require(owner->sequenceButtons[4]->isEnabled()&&owner->sequenceButtons[5]->isEnabled(),
          "Multiple steps enable Update and Recall only after changes");
  owner->sequenceButtons[4]->action();checkMenu(false);
  require(!owner->sequenceButtons[4]->isEnabled()&&!owner->sequenceButtons[5]->isEnabled(),
          "Update clears both actions");
  require(saved(0,0)==.25f&&saved(1,0)==.5f&&m->playingStep==1&&!owner->sequenceModified,
          "Multiple saved steps preserve independent sounds");
  child->params[0].setValue(1.5f);m->manualClocks.fetch_add(1);m->process({});owner->refreshSequenceModified();
  require(saved(1,0)==.5f&&child->params[0].getValue()==.25f&&!owner->sequenceModified,"Advance discards live tweaks without overwriting either snapshot");
  child->params[0].setValue(.6f);select(1);select(0);
  require(child->params[0].getValue()==.25f,"Rapid recalls preserve saved steps");
  child->params[0].setValue(.75f);owner->sequenceButtons[4]->action();
  require(saved(0,0)==.75f&&saved(1,0)==.5f&&!owner->sequenceModified,"Update replaces only selected snapshot");
  APP->history->undo();require(saved(0,0)==.25f&&child->params[0].getValue()==.75f,"Undo Update restores snapshot without changing live knobs");
  APP->history->redo();require(saved(0,0)==.75f,"Redo restores updated snapshot");
  child->params[0].setValue(.8f);owner->sequenceButtons[5]->action();m->process({});owner->refreshSequenceModified();
  require(child->params[0].getValue()==.75f&&!owner->sequenceModified,"Recall discards tweaks to the same step");
  m->clockEnabled=true;m->inputs[Module::ACTIONS_INPUT].channels=9;
  auto pulse=[&](int ch){m->inputs[Module::ACTIONS_INPUT].setVoltage(0,ch);m->process({});m->inputs[Module::ACTIONS_INPUT].setVoltage(10,ch);m->process({});m->inputs[Module::ACTIONS_INPUT].setVoltage(0,ch);m->process({});};
  child->params[0].setValue(.7f);pulse(Module::CLOCK_CHANNEL);
  require(m->playingStep==1&&saved(0,0)==.75f&&child->params[0].getValue()==.5f,"CV clock recalls without saving outgoing tweaks");
  m->clockEnabled=false;child->params[0].setValue(.9f);pulse(Module::CLOCK_CHANNEL);
  require(m->playingStep==1&&child->params[0].getValue()==.9f,"Clock Off ignores incoming pulses while exploring");
  m->clockEnabled=true;m->scanEnabled=true;m->clockedScan=false;m->inputs[Module::ACTIONS_INPUT].setVoltage(0,Module::SCAN_CHANNEL);m->process({});
  require(m->playingStep==0,"Continuous Scan recalls");
  child->params[0].setValue(.8f);m->inputs[Module::ACTIONS_INPUT].setVoltage(10,Module::SCAN_CHANNEL);m->process({});
  require(m->playingStep==1&&saved(0,0)==.75f,"Scan preserves departing snapshot");
  m->clockedScan=true;m->inputs[Module::ACTIONS_INPUT].setVoltage(0,Module::SCAN_CHANNEL);m->process({});
  require(m->playingStep==1,"Clocked Scan waits");pulse(Module::CLOCK_CHANNEL);require(m->playingStep==0,"Clocked Scan recalls on pulse");
  m->clockedScan=false;m->inputs[Module::ACTIONS_INPUT].channels=1;
  m->process({});require(m->playingStep==0,"Absent Scan channel cannot recall steps");
  m->clockEnabled=false;m->scanEnabled=false;m->inputs[Module::ACTIONS_INPUT].channels=0;
  owner->toggleRandomLock(child->id,0);child->params[0].setValue(.9f);select(1);
  require(child->params[0].getValue()==.9f&&saved(1,0)==.5f,"Lock holds live value without changing stored step");
  owner->refreshSequenceModified();require(!owner->sequenceModified,"Protected values do not falsely mark recalled steps modified");
  static_cast<beekapoofixture::Gain*>(child)->overwriteOnRandomize=true;
  for(int action:{0,1,3,4}){owner->parameterAction(action,false);require(child->params[0].getValue()==.9f,"Same lock protects all random/wiggle paths");}
  owner->toggleRandomLock(child->id,-1);child->params[6].setValue(.3f);select(0);require(child->params[6].getValue()==.3f,"Module lock protects all its parameters");
  owner->toggleRandomLock(child->id,-1);owner->toggleRandomLock(child->id,0);select(0);
  require(child->params[0].getValue()==.75f,"Unlock allows recall of preserved snapshot");
  engine::ParamHandle mapping;APP->engine->addParamHandle(&mapping);APP->engine->updateParamHandle(&mapping,child->id,0);
  child->params[0].setValue(.33f);select(1);require(child->params[0].getValue()==.33f,"MIDI mapping still protects recall");APP->engine->removeParamHandle(&mapping);
  select(0);child->params[0].setValue(.66f);
  for(int i=0;i<4096;++i)m->process({});require(saved(0,0)==.75f,"Idle audio processing never autosaves");
  auto* persisted=m->dataToJson();auto* data=json_object_get(json_object_get(persisted,"group"),"sequence");
  auto values=beekapoo::stepValuesFromJson(json_array_get(json_object_get(data,"steps"),0));bool found=false;
  for(const auto& v:values)if(v.param==0)found=v.getValue()==.75f;
  require(found,"Patch saving preserves stored snapshot separately from live edits");
  require(json_array_size(json_object_get(data,"steps"))==2,
          "Multi-step saves retain every snapshot");
  // Loading a saved Beek must leave the native live values alone.
  m->dataFromJson(persisted);owner->step();json_decref(persisted);owner->refreshSequenceModified();
  require(child->params[0].getValue()==.66f&&saved(0,0)==.75f&&owner->sequenceModified,"Reload keeps live tweaks and saved snapshot distinct");
  // The audio thread runs before, and during, the first UI restoration frame.
  // Simulate both schedules with a two-step bank and an already-high clock.
  select(1);m->clockEnabled=true;owner->saveGroup();
  auto* clockedSave=m->dataToJson();
  auto* face=static_cast<beekapoofixture::Face*>(owner->find(child->id));
  int restoreFrames=0;
  for(int reload=0;reload<3;++reload) {
    child->params[0].setValue(.5f);
    m->manualClocks=2;m->manualResets=1;m->requestedStep=0;m->pendingActions=1;
    m->dataFromJson(clockedSave);
    auto epoch=m->sequenceRecallEpoch.load();
    m->inputs[Module::ACTIONS_INPUT].channels=1;
    for(int sample=0;sample<128;++sample) {
      m->inputs[Module::ACTIONS_INPUT].setVoltage(sample%2?10.f:0.f,Module::CLOCK_CHANNEL);m->process({});
    }
    require(m->playingStep==1&&child->params[0].getValue()==.5f,"Audio before UI restore preserves saved playback position and live values");
    face->beforeStep=[&]{
      ++restoreFrames;
      require(m->restoringSequence,"Native source widgets restore under the playback barrier");
      m->inputs[Module::ACTIONS_INPUT].setVoltage(0,Module::CLOCK_CHANNEL);m->process({});
      m->inputs[Module::ACTIONS_INPUT].setVoltage(10,Module::CLOCK_CHANNEL);m->process({});
      require(m->sequenceRecallEpoch==epoch&&child->params[0].getValue()==.5f,"Intermediate restoration never recalls a partial bank");
    };
    owner->step();face->beforeStep={};
    require(!m->restoringSequence&&m->playingStep==1&&m->sequenceCount==2,"Restore publishes both steps and saved active index together");
    m->process({});
    require(m->playingStep==1&&child->params[0].getValue()==.5f&&!m->pendingActions,"Initial high clock and stale requests do not jump or randomize the restored step");
    pulse(Module::CLOCK_CHANNEL);require(m->playingStep==0&&child->params[0].getValue()==.75f,"First new clock edge recalls exactly the next saved step");
    pulse(Module::CLOCK_CHANNEL);require(m->playingStep==1&&child->params[0].getValue()==.5f,"Second new clock edge recalls the other saved step");
  }
  require(restoreFrames>=3,"Regression exercised native widgets during repeated reverts");
  json_decref(clockedSave);m->clockEnabled=false;m->inputs[Module::ACTIONS_INPUT].channels=0;
  select(1);float remaining=saved(0,0);owner->sequenceButtons[6]->action();
  auto* during=m->dataToJson();json_decref(during);m->process({});
  require(owner->sequence.steps.size()==1&&m->playingStep==0&&child->params[0].getValue()==remaining,"Delete active step recalls neighbour without overwriting it");
  json_decref(singleSave());
  owner->sequenceButtons[6]->action();require(owner->sequence.steps.size()==1,"Last remaining step is retained");
  APP->history->undo();require(owner->sequence.steps.size()==2,"Delete step is undoable");
  owner->toggleRandomLock(child->id,0);owner->toggleRandomLock(child->id,6);
  owner->saveGroup();auto* savedLocks=m->dataToJson();
  m->dataFromJson(savedLocks);owner->step();json_decref(savedLocks);
  require(owner->randomLocked(child->id,0)&&owner->randomLocked(child->id,6),"Unified locks survive reload");
  rack->deselectAll();rack->select(owner,true);beekapoo::duplicateBeekapooSelection(false);beekapoo::Beekapoo* clone=nullptr;
  for(auto* w:rack->getModules())if(w!=owner)if(auto* b=dynamic_cast<beekapoo::Beekapoo*>(w))clone=b;
  require(clone,"Native clone created");clone->step();require(clone->randomLocks.size()==2,"Clone keeps unified locks");
  for(const auto& lock:clone->randomLocks)require(lock.first!=child->id,"Clone remaps locks");
  float before=child->params[0].getValue();clone->getModule<Module>()->manualClocks.fetch_add(1);clone->getModule<Module>()->process({});require(child->params[0].getValue()==before,"Clone playback and snapshots stay isolated");
  for(const auto& p:owner->parameters)require(p.knob->getParamQuantity()==child->getParamQuantity(p.paramId),"Native quantity IDs remain unchanged");
  owner->unlockRandomization();owner->clearSequenceSteps();require(owner->sequence.steps.size()==1&&child->params[0].getValue()==before,"Clear keeps live sound");
  auto render=[&](const char* file){auto pos=owner->box.pos;auto* parent=owner->parent;parent->removeChild(owner);owner->box.pos=Vec();capture(owner,output+file,scale,false);owner->box.pos=pos;parent->addChild(owner);};
  for(float width:{60.f,120.f,225.f,255.f,285.f,330.f,480.f}){
    owner->requestedWidth=width;owner->layoutControls();owner->step();std::vector<widget::Widget*> occupied{owner->getInput(Module::ACTIONS_INPUT)};
    if(owner->stepSelector->visible){occupied.push_back(owner->stepSelector);require(owner->stepSelector->box.getRight()<owner->growButton->box.pos.x&&owner->stepSelector->box.getBottom()<=owner->titleFrame->box.getBottom(),"Selector stays in header before functions");}
    for(auto* b:owner->sequenceButtons)if(b->visible)occupied.push_back(b);for(auto* b:owner->actionButtons)if(b->visible)occupied.push_back(b);if(owner->regenerateButton->visible)occupied.push_back(owner->regenerateButton);if(owner->growPatchButton->visible)occupied.push_back(owner->growPatchButton);
    for(int p:{Module::RANDOM_RANGE,Module::RANDOM_PROBABILITY,Module::WIGGLE_RANGE,Module::WIGGLE_PROBABILITY})if(owner->getParam(p)->visible)occupied.push_back(owner->getParam(p));
    for(size_t i=0;i<occupied.size();++i)for(size_t j=0;j<i;++j)require(!occupied[i]->box.intersects(occupied[j]->box),"Controls do not overlap");
  }
  owner->requestedWidth=330;m->panelTheme=1;owner->layoutControls();owner->step();
  auto* quickSave = owner->managementButtons[2];
  require(quickSave->visible && quickSave->iconAndText &&
              quickSave->label() == "Quick Save Subpatch" &&
              quickSave->help().find("Quick Save Subpatch") == 0,
          "Quick save uses the full label when the panel is wide enough");
  child->params[0].setValue(.42f);owner->refreshSequenceModified();require(!owner->sequenceModified&&!owner->sequenceButtons[5]->isEnabled(),"Returning to one step clears sequence UI");
  render("/single-live-light.png");
  owner->appendSequenceStep();child->params[0].setValue(1.2f);owner->appendSequenceStep();owner->exposeParameter(child->id,3);owner->exposeParameter(child->id,6);owner->requestedWidth=285;m->panelTheme=2;owner->layoutControls();owner->step();owner->refreshSequenceModified();render("/snapshots-captured-dark.png");
  auto* next = owner->sequenceButtons[1];
  require(next->isEnabled() && !next->isPressed(), "Next must start raised with several steps");
  APP->event->setDraggedWidget(next, GLFW_MOUSE_BUTTON_LEFT);
  require(next->isPressed(), "Transport button must recess while held");
  render("/transport-next-pressed.png");
  APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
  require(!next->isPressed(), "Momentary transport button must rise on release");
  child->params[0].setValue(.91f);owner->refreshSequenceModified();
  owner->showStepSelector();ui::Menu* stepMenu=nullptr;ui::MenuOverlay* stepOverlay=nullptr;
  for(auto* w:APP->scene->children)if(auto* overlay=dynamic_cast<ui::MenuOverlay*>(w))
    for(auto* c:overlay->children)if(auto* menu=dynamic_cast<ui::Menu*>(c)){stepMenu=menu;stepOverlay=overlay;}
  require(stepMenu&&stepOverlay,"Step selector opens native menu");stepMenu->step();
  std::vector<ui::MenuItem*> stepItems;for(auto* w:stepMenu->children)if(auto* item=dynamic_cast<ui::MenuItem*>(w))stepItems.push_back(item);
  require(stepItems.size()==3&&stepItems[2]->text=="3 •"&&stepItems[2]->rightText==CHECKMARK_STRING,"Active modified step has a dot and native checkmark");
  require(stepItems[0]->text=="1"&&stepItems[0]->rightText.empty(),"Inactive step has no marker");
  // Compose the live panel and native menu together, without changing the patch.
  auto* panelParent=owner->parent;Vec panelPos=owner->box.pos,menuPos=stepMenu->box.pos;
  panelParent->removeChild(owner);stepOverlay->removeChild(stepMenu);
  widget::Widget shot;shot.box.size=Vec(owner->box.size.x+stepMenu->box.size.x+18,owner->box.size.y);
  owner->box.pos=Vec();stepMenu->box.pos=Vec(owner->box.size.x+10,34);shot.addChild(owner);shot.addChild(stepMenu);
  capture(&shot,output+"/snapshots-active-menu-dark.png",scale,false);
  shot.removeChild(stepMenu);shot.removeChild(owner);owner->box.pos=panelPos;stepMenu->box.pos=menuPos;panelParent->addChild(owner);stepOverlay->addChild(stepMenu);
  select(0);owner->refreshSequenceModified();stepMenu->step();
  require(stepItems[0]->rightText==CHECKMARK_STRING&&stepItems[2]->rightText.empty()&&stepItems[2]->text=="3","Open menu tracks playback and removes stale modified marker");
  require(!owner->sequenceButtons[3]->modified()&&!owner->sequenceButtons[4]->modified(),"Recall clears both change indicators");
  APP->scene->removeChild(stepOverlay);delete stepOverlay;
  // Real Rack patch round-trip keeps working sound AND the distinct snapshots.
  select(0);float snapshot=saved(0,0);child->params[0].setValue(.37f);
  auto ownerId=m->id;auto childId=child->id;
  auto* patch=APP->engine->toJson();rack->mergeJson(patch);
  rack->clear();APP->engine->fromJson(patch);rack->fromJson(patch);json_decref(patch);
  owner=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(ownerId));
  require(owner,"Patch reload restores Beek");owner->step();m=owner->getModule<Module>();
  child=APP->engine->getModule(childId);require(child,"Patch reload restores live child");
  owner->refreshSequenceModified();
  require(child->params[0].getValue()==.37f&&saved(0,0)==snapshot&&owner->sequenceModified,"Full patch reload preserves unsaved live sound and saved snapshot");
  owner->recallSequenceStep();m->process({});require(child->params[0].getValue()==snapshot,"Reloaded snapshot remains recallable");
  {
    auto& cv = m->inputs[Module::ACTIONS_INPUT];
    engine::Module::ProcessArgs args{48000, 1.f / 48000, 0};
    cv.channels = Module::ACTION_CHANNEL_COUNT;
    auto pulse = [&](int channel) {
      cv.setVoltage(0.f, channel);
      m->process(args);
      cv.setVoltage(10.f, channel);
      m->process(args);
      owner->step();
      cv.setVoltage(0.f, channel);
      m->process(args);
    };
    const int count = int(owner->sequence.steps.size());
    child->params[0].setValue(.52f);
    pulse(Module::SAVE_NEW_STEP_CHANNEL);
    require(int(owner->sequence.steps.size()) == count + 1 &&
                m->playingStep.load() == count && saved(count, 0) == .52f,
            "Save New CV appends and selects a snapshot of the live values");
    pulse(Module::SAVE_NEW_STEP_CHANNEL);
    require(int(owner->sequence.steps.size()) == count + 1,
            "A second Save New pulse inside the quiet interval is discarded");
    child->params[0].setValue(.62f);
    pulse(Module::SAVE_STEP_CHANNEL);
    require(saved(count, 0) == .62f &&
                int(owner->sequence.steps.size()) == count + 1,
            "Save Current CV overwrites the active snapshot without appending");
    child->params[0].setValue(.72f);
    pulse(Module::RECALL_STEP_CHANNEL);
    require(child->params[0].getValue() == .62f && m->playingStep.load() == count,
            "Recall CV restores the active snapshot without changing steps");
    cv.channels = 0;
    owner->deleteSequenceStep(count);
    select(0);
  }
  owner->editSubpatch();
  auto* editor = static_cast<beekapoo::RackEditSession*>(owner->editSession.get());
  require(editor, "Edit opens the Rack toolbar");
  const int panelOrder[] = {0, 1, 3, 4, 5};
  for (size_t i = 0; i < editor->transportButtons.size(); ++i) {
    auto* button = editor->transportButtons[i];
    auto* panelButton = owner->sequenceButtons[panelOrder[i]];
    float height = editor->done->box.size.y;
    require(button->icon == panelButton->icon &&
                button->box.size == Vec(height, height) &&
                button->isEnabled() == panelButton->isEnabled(),
            "Edit transport mirrors the panel buttons");
  }
  auto* clock = editor->transportButtons.front();
  bool clockWasOn = m->clockEnabled.load();
  clock->action();
  require(clock->isPressed() == !clockWasOn &&
              clock->isPressed() == owner->sequenceButtons[0]->isPressed(),
          "Edit clock toggles the shared transport state");
  clock->action();
  child->params[0].setValue(.37f);
  require(editor->transportButtons[3]->isEnabled(),
          "Edit save enables when a step changes");
  auto* editorParent = editor->parent;
  editorParent->removeChild(editor);
  for (float width : {1200.f, 480.f}) {
    editor->layoutToolbar(width);
    auto* options = editor->optionsButton;
    require(options->box.pos.x == editor->setsButton->box.getRight() + 12 &&
                options->box.pos.y == editor->setsButton->box.pos.y &&
                options->box.getRight() <= width - 10,
            "Edit options follows Module sets at wide and narrow widths");
    for (auto* widget : editor->children)
      if (widget != options && widget->visible)
        require(!widget->box.intersects(options->box),
                "Edit options has a reserved space in the top row");
    for (auto* button : editor->transportButtons)
      require(button->box.pos.y == editor->transportButtons.front()->box.pos.y &&
                  button->box.getRight() <= width,
              "Edit transport stays together at wide and narrow widths");
    require((editor->toolbarHeight > 52) == (width < 1200),
            "Edit toolbar wraps at narrow window widths");
    Rect original = editor->box;
    editor->box = Rect(Vec(), Vec(width, editor->toolbarHeight));
    capture(editor, output + (width < 1200 ? "/edit-options-last-narrow.png"
                                           : "/edit-options-last-wide.png"),
            scale, false);
    editor->box = original;
  }
  editorParent->addChild(editor);
  const Vec sceneSize = APP->scene->box.size;
  APP->scene->box.size = Vec(480.5f, 600);
  editor->layoutToolbar(APP->scene->box.size.x);
  editor->optionsButton->action();
  auto* editOverlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
  require(editOverlay, "Edit options opens a native menu");
  auto* editMenu = dynamic_cast<ui::Menu*>(editOverlay->children.front());
  require(editMenu, "Edit options contains a native menu");
  editOverlay->step();
  require(editOverlay->box.contains(editMenu->box),
          "Edit options menu fits inside the narrow window");
  require(editMenu->box.pos == editMenu->box.pos.floor(),
          "Edit options stays pixel-aligned after viewport fitting");
  auto checkToggle = [&](const char* label, const std::function<bool()>& get) {
    ui::MenuItem* toggle = nullptr;
    for (auto* widget : editMenu->children)
      if (auto* item = dynamic_cast<ui::MenuItem*>(widget))
        if (item->text == label) toggle = item;
    require(toggle, "Edit options must contain the requested toggle");
    auto checked = [&] {
      return toggle->rightText.find(CHECKMARK_STRING) != std::string::npos;
    };
    bool initial = get();
    require(checked() == initial, "Edit toggle reflects its current setting");
    widget::Widget::ActionEvent event;
    toggle->onAction(event);
    toggle->step();
    require(get() != initial && checked() == get(),
            "Edit toggle changes its setting and checkmark");
    toggle->onAction(event);
    toggle->step();
    require(get() == initial && checked() == initial,
            "Edit toggle can restore its original setting");
  };
  checkToggle("Show Beekapoo panel", [&] { return editor->showPanel; });
  checkToggle("New modules inside", [&] { return owner->captureNewModules; });
  checkToggle("Mark members", [&] { return editor->showMembers; });
  ui::Menu* sequencer = nullptr;
  for (auto* widget : editMenu->children)
    if (auto* item = dynamic_cast<ui::MenuItem*>(widget))
      if (item->text == "Sequencer") sequencer = item->createChildMenu();
  require(sequencer && !sequencer->children.empty(),
          "Edit options contains the Sequencer submenu");
  delete sequencer;
  editOverlay->removeChild(editMenu);
  editMenu->box.pos = Vec();
  capture(editMenu, output + "/edit-options-menu.png", scale, false);
  editOverlay->addChild(editMenu);
  APP->scene->removeChild(editOverlay);
  delete editOverlay;
  APP->scene->box.size = sceneSize;
  if (!editor->showPanel) editor->togglePanel();
  require(!owner->parameters.empty(), "Edit Lock fixture exposes parameters");
  const auto param = owner->parameters.front();
  const auto position = param.knob->box.getCenter();
  auto clickPanelParameter = [&] {
    widget::EventContext context;
    widget::Widget::ButtonEvent event;
    event.context = &context;
    event.pos = position;
    event.button = GLFW_MOUSE_BUTTON_LEFT;
    event.action = GLFW_PRESS;
    owner->onButton(event);
    require(event.isConsumed() && !event.getTarget(),
            "Edit Lock intercepts exposed parameter clicks without dragging");
  };
  float originalValue = child->params[param.paramId].getValue();
  editor->randomLockButton->action();
  clickPanelParameter();
  require(owner->randomLocked(param.id, param.paramId),
          "Clicking the edit panel locks the source parameter");
  clickPanelParameter();
  require(!owner->randomLocked(param.id, param.paramId) &&
              child->params[param.paramId].getValue() == originalValue,
          "Clicking again unlocks the parameter without changing its value");
  editor->togglePanel();
  require(!owner->panelLockActive(),
          "Undocked main panel does not intercept clicks in edit Lock mode");
  editor->togglePanel();
  editor->randomLockButton->action();
  editor->done->action();
  owner->toggleRandomLock(param.id, -1);
  for (const auto& exposed : owner->parameters)
    if (exposed.id == param.id)
      require(owner->randomLocked(exposed.id, exposed.paramId),
              "Module lock covers all exposed parameters");
  rack->deselectAll();
  owner->returnHighlight = 0;
  owner->requestedWidth = 330;
  owner->layoutControls();
  render("/front-panel-module-lock.png");
  rack->clear();APP->history->clear();
  std::puts("Beek snapshots: capture/update/recall, manual/CV/Scan playback, no autosave, locks, MIDI, save/reload, delete/undo, clone isolation and layout passed");
}

// Replay the saved Beek and its own children only: no audio/MIDI interfaces.
// The supplied file is an extracted patch.json; it is never changed.
template<class Require>
void testBeekSavedSequence(const std::string& output,float scale,Require require) {
  auto* patch=json_load_file(std::getenv("BEEKAPOO_SEQUENCE_PATCH"),0,nullptr);
  require(patch,"Saved sequence fixture must load");
  DEFER({json_decref(patch);});
  json_t* ownerJson=nullptr;auto* modules=json_object_get(patch,"modules");
  for(size_t i=0;i<json_array_size(modules);++i) {
    auto* m=json_array_get(modules,i);const char* slug=json_string_value(json_object_get(m,"model"));
    if(slug&&std::string(slug)=="computerscare-beekapoo"){ownerJson=m;break;}
  }
  require(ownerJson,"Saved fixture has a Beek");
  auto* group=json_object_get(json_object_get(ownerJson,"data"),"group");
  auto* seq=json_object_get(group,"sequence");int active=json_integer_value(json_object_get(seq,"playing"));
  auto id=json_integer_value(json_object_get(ownerJson,"id"));std::set<int64_t> ids{id};
  auto* members=json_object_get(group,"members");
  for(size_t i=0;i<json_array_size(members);++i)ids.insert(json_integer_value(json_object_get(json_array_get(members,i),"id")));
  for(size_t i=json_array_size(modules);i-->0;)if(!ids.count(json_integer_value(json_object_get(json_array_get(modules,i),"id"))))json_array_remove(modules,i);
  auto* cables=json_object_get(patch,"cables");
  for(size_t i=json_array_size(cables);i-->0;) {
    auto* c=json_array_get(cables,i);
    if(!ids.count(json_integer_value(json_object_get(c,"inputModuleId")))||!ids.count(json_integer_value(json_object_get(c,"outputModuleId"))))json_array_remove(cables,i);
  }
  auto* rack=APP->scene->rack;
  for(int reload=0;reload<3;++reload) {
    rack->clear();APP->engine->fromJson(patch);
    auto* m=dynamic_cast<beekapoo::Module*>(APP->engine->getModule(id));require(m,"Restored sequence engine");
    std::vector<std::pair<engine::Param*,float>> live;
    for(auto childId:ids)if(childId!=id)for(auto& p:APP->engine->getModule(childId)->params)live.push_back({&p,p.getValue()});
    m->inputs[beekapoo::Module::ACTIONS_INPUT].channels=1;
    for(int sample=0;sample<256;++sample){m->inputs[beekapoo::Module::ACTIONS_INPUT].setVoltage(sample%2?10:0,beekapoo::Module::CLOCK_CHANNEL);m->process({});}
    rack->fromJson(patch);
    auto* owner=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(id));require(owner,"Restored sequence panel");owner->step();m->process({});
    require(m->playingStep==active,"Saved patch keeps the active step through startup");
    for(auto p:live)require(p.first->getValue()==p.second,"Saved patch keeps every native live parameter through restoration");
    for(int step=0;step<4;++step) {
      m->inputs[beekapoo::Module::ACTIONS_INPUT].setVoltage(0,beekapoo::Module::CLOCK_CHANNEL);m->process({});
      m->inputs[beekapoo::Module::ACTIONS_INPUT].setVoltage(10,beekapoo::Module::CLOCK_CHANNEL);m->process({});
      int expected=(active+step+1)%owner->sequence.steps.size();require(m->playingStep==expected,"Saved patch clock advances exactly once");
      for(const auto& v:owner->sequence.steps[expected]) {
        auto* q=APP->engine->getModule(v.module)->getParamQuantity(v.param);
        if(!owner->randomLocked(v.module,v.param))require(std::abs(q->getValue()-clamp(v.getValue(),q->getMinValue(),q->getMaxValue()))<1e-5f,"Saved patch recalls every eligible value accurately");
      }
    }
    if(reload==2){owner->step();auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();capture(owner,output+"/saved-sequence-reloaded.png",scale,false);owner->box.pos=pos;parent->addChild(owner);}
  }
  rack->clear();APP->history->clear();std::puts("Saved sequence: three cold reloads, startup clocks, native live values and four recalls per reload passed");
}
