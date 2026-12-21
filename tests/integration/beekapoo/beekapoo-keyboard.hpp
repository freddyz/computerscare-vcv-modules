#pragma once
// Exercise the same native handlers and painter used in the running Rack UI.
struct BeekKeyboardCapture : widget::Widget {
  beekapoo::Beekapoo* owner = nullptr;
  void drawLayer(const DrawArgs& args, int layer) override {
    widget::Widget::drawLayer(args, layer);
    if (layer == 1) {
      nvgSave(args.vg);
      nvgTranslate(args.vg, owner->box.pos.x, owner->box.pos.y);
      owner->paintKeyboard(args, false);
      nvgRestore(args.vg);
    }
  }
};
template<class Add, class Require>
void testBeekKeyboard(const std::string& output, float scale, Add add, Require require, plugin::Model* gainModel) {
  using beekapoo::KeyAction;
  using beekapoo::Module;
  auto* rack = APP->scene->rack;
  std::vector<app::ModuleWidget*> voices;
  for (int i = 0; i < 4; ++i) voices.push_back(add(gainModel, Vec(i * 90, 0)));
  auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(600, 0)));
  rack->deselectAll();
  for (auto* voice : voices) rack->select(voice, true);
  owner->collapse();
  for (auto* voice : voices)
    for (int p : {1, 2, 3}) owner->exposeParameter(voice->module->id, p);
  owner->requestedWidth = 330;
  owner->layoutControls();owner->step();
  auto* m = owner->getModule<Module>();
  auto key = [&](int code, int action = GLFW_PRESS, int mods = 0) {
    widget::EventContext context;
    widget::Widget::HoverKeyEvent e;
    e.context = &context; e.key = code; e.action = action; e.mods = mods;
    owner->onHoverKey(e);
    return e.isConsumed();
  };
  require(!owner->keyboardBlocked(), "Keyboard is available over Beek");
  for(int code:{GLFW_KEY_F2,GLFW_KEY_GRAVE_ACCENT})
    for(int action:{GLFW_PRESS,GLFW_REPEAT,GLFW_RELEASE})
      require(key(code,action),"Beek consumes both shortcut-help keys");
  require(key(GLFW_KEY_GRAVE_ACCENT,GLFW_PRESS,GLFW_MOD_SHIFT),"Shift-tilde also shows Beek help");
  require(owner->shortcutButton(KeyAction::WiggleAll)==owner->actionButtons[3] && owner->shortcutButton(KeyAction::RandomAll)==owner->actionButtons[4], "W/T address all controls");
  require(owner->shortcutButton(KeyAction::WiggleExposed)==owner->actionButtons[0] && owner->shortcutButton(KeyAction::RandomExposed)==owner->actionButtons[1], "Q/R address exposed controls");
  for(auto action : {KeyAction::WiggleAll, KeyAction::WiggleExposed, KeyAction::RandomAll, KeyAction::RandomExposed}) {
    auto* button=owner->shortcutButton(action);auto original=button->action;int calls=0;
    button->action=[&]{++calls;};
    for(const auto& binding:beekapoo::keyBindings())if(binding.action==action){key(binding.key);key(binding.key,GLFW_REPEAT);}
    require(calls==1,"Random/wiggle keys dispatch once to the correct button");button->action=original;
  }
  const int actionIds[]={0,3,1,4};
  const int keys[]={GLFW_KEY_Q,GLFW_KEY_W,GLFW_KEY_R,GLFW_KEY_T};
  for(float width:{45.f,60.f,75.f,90.f,105.f,120.f,150.f,240.f,255.f,330.f,540.f}) {
    owner->requestedWidth=width;owner->layoutControls();
    float previousX=-1,previousY=-1;
    for(int channel=0;channel<4;++channel) {
      require(Module::polyAction(channel)==actionIds[channel],"Q/W/R/T and CV channels must use the same action order");
      auto* button=owner->actionButtons[actionIds[channel]];
      for(const auto& binding:beekapoo::keyBindings())if(binding.key==keys[channel]&&binding.mods==0)
        require(owner->shortcutButton(binding.action)==button,"Each Q/W/R/T key must address its matching CV action");
      require(button->help().find("Actions CV ch "+std::to_string(Module::FIRST_ACTION_CHANNEL+channel+1))!=std::string::npos,"Button tooltip must report the matching channel");
      if(!button->visible)continue;
      require(button->box.pos.y>previousY||(button->box.pos.y==previousY&&button->box.pos.x>previousX),"Visible action buttons must retain Q/W/R/T reading order at every width");
      previousX=button->box.pos.x;previousY=button->box.pos.y;
    }
  }
  owner->requestedWidth=330;owner->layoutControls();
  auto before = owner->sequence.steps.size();
  key(GLFW_KEY_N);key(GLFW_KEY_N, GLFW_REPEAT);key(GLFW_KEY_N, GLFW_RELEASE);
  require(owner->sequence.steps.size()==before+1, "Save new Sequence Step fires once per key press");
  require(m->clockEnabled.load(), "New Beek starts with Clock enabled");
  key(GLFW_KEY_SPACE);require(!m->clockEnabled.load(), "Space disables clock");
  key(GLFW_KEY_SPACE,GLFW_REPEAT);require(!m->clockEnabled.load(), "Space repeat does not toggle");
  key(GLFW_KEY_SPACE);require(m->clockEnabled.load(), "Space enables clock");
  key(GLFW_KEY_B);m->process({});require(m->playingStep==0, "B resets");
  key(GLFW_KEY_X);m->process({});require(m->playingStep==1, "X advances");
  key(GLFW_KEY_Z);m->process({});require(m->playingStep==0, "Z recalls previous step");
  // Menu-only shortcuts were removed; snapshot shortcuts perform direct actions.
  for(int code:{GLFW_KEY_ENTER,GLFW_KEY_F,GLFW_KEY_A,GLFW_KEY_G,GLFW_KEY_EQUAL,GLFW_KEY_MINUS,GLFW_KEY_D,GLFW_KEY_U,GLFW_KEY_HOME,GLFW_KEY_LEFT,GLFW_KEY_RIGHT,GLFW_KEY_BACKSPACE}) {
    widget::Widget::HoverKeyEvent event;event.key=code;event.action=GLFW_PRESS;event.mods=0;
    require(!owner->handleKeyboard(event),"Removed shortcuts, including unmodified D, are not consumed");
  }
  auto* liveParam=voices[0]->module->getParamQuantity(0);
  liveParam->setImmediateValue(.42f);key(GLFW_KEY_S);liveParam->setImmediateValue(.8f);
  key(GLFW_KEY_V);m->process({});
  require(liveParam->getValue()==.42f&&rack->getModule(m->id)==owner,"S saves and V recalls the current step");
  auto stepCount=owner->sequence.steps.size();
  key(GLFW_KEY_D,GLFW_PRESS,GLFW_MOD_SHIFT);key(GLFW_KEY_D,GLFW_REPEAT,GLFW_MOD_SHIFT);m->process({});
  require(owner->sequence.steps.size()==stepCount-1&&rack->getModule(m->id)==owner,"Shift D deletes one step, not the Beek module");
  key(GLFW_KEY_D,GLFW_PRESS,GLFW_MOD_SHIFT);require(owner->sequence.steps.size()==1,"Shift D keeps the final step");key(GLFW_KEY_N);
  auto* text = new ui::TextField;rack->addChild(text);APP->event->setSelectedWidget(text);
  before = owner->sequence.steps.size();key(GLFW_KEY_N);key(GLFW_KEY_SPACE);
  require(owner->sequence.steps.size()==before&&m->clockEnabled.load(), "Text entry does not trigger shortcuts");
  APP->event->setSelectedWidget(nullptr);rack->removeChild(text);delete text;
  APP->scene->browser->visible=true;key(GLFW_KEY_N);require(owner->sequence.steps.size()==before, "Browser typing is ignored");APP->scene->browser->visible=false;
  auto* menu=createMenu();key(GLFW_KEY_N);require(owner->sequence.steps.size()==before, "Modal menu blocks shortcuts");auto* overlay=menu->parent;overlay->parent->removeChild(overlay);delete overlay;
  auto buttons = owner->keyboardButtons();require(buttons.size()==12, "All exposed switches get numbered");
  int momentary=-1,toggle=-1;
  for(int i=0;i<10;++i) {if(buttons[i]->momentary)momentary=i;else if(buttons[i]->getParamQuantity()->getMaxValue()==1)toggle=i;}
  require(momentary>=0&&toggle>=0,"Test includes native momentary and toggle");
  auto number=[](int i){return i==9?GLFW_KEY_0:GLFW_KEY_1+i;};
  auto* pq=buttons[momentary]->getParamQuantity();
  key(number(momentary));require(pq->getValue()==1,"Number press holds native momentary");
  key(GLFW_KEY_RIGHT_BRACKET);require(owner->buttonKeyBank==1,"Next button bank");
  key(number(momentary),GLFW_RELEASE);
  rack->getModule(pq->module->id)->step();rack->getModule(pq->module->id)->step();
  require(pq->getValue()==0&&owner->heldButtonKeys.empty(),"Release reaches original button after bank change");
  key(GLFW_KEY_LEFT_BRACKET);require(owner->buttonKeyBank==0,"Previous button bank");
  pq=buttons[toggle]->getParamQuantity();float previous=pq->getValue();
  key(number(toggle));require(pq->getValue()!=previous,"Number toggles original switch");float toggled=pq->getValue();key(number(toggle),GLFW_REPEAT);key(number(toggle),GLFW_RELEASE);require(pq->getValue()==toggled,"Toggle fires once, not on repeat or release");
  key(number(momentary));owner->releaseButtonKeys();
  for(auto* v:voices){rack->getModule(v->module->id)->step();rack->getModule(v->module->id)->step();}
  require(buttons[momentary]->getParamQuantity()->getValue()==0,"Focus loss cleanup releases momentaries");
  for(const auto& p:owner->parameters)require(p.knob->getParamQuantity()==APP->engine->getModule(p.id)->getParamQuantity(p.paramId),"Keyboard preserves native mapping targets");
  auto render=[&](const char* filename) {
    auto position=owner->box.pos;auto* parent=owner->parent;parent->removeChild(owner);
    auto* preview=new BeekKeyboardCapture;preview->owner=owner;owner->box.pos=Vec(12,36);preview->box.size=Vec(owner->box.size.x+440,450);preview->addChild(owner);
    capture(preview,output+filename,scale,false);
    preview->removeChild(owner);delete preview;owner->box.pos=position;parent->addChild(owner);
  };
  // A readable mix of momentary, toggle, snapped and continuous controls.
  while(!owner->parameters.empty())owner->removeExposedControl(0);
  for(int p:{0,1,2,3,5})owner->exposeParameter(voices[0]->module->id,p);
  owner->expose(voices[0],voices[0]->getInput(0));owner->expose(voices[0],voices[0]->getOutput(0));
  m->panelTheme.store(1);owner->layoutControls();owner->step();
  owner->updateSectionAddButtons(owner->frame->box.getCenter());
  render("/keyboard-wide-light.png");
  owner->exposeParameter(voices[1]->module->id,0);owner->exposeParameter(voices[1]->module->id,2);
  owner->requestedWidth=120;m->panelTheme.store(2);owner->layoutControls();owner->step();
  render("/keyboard-narrow-dark.png");
  rack->clear();APP->history->clear();
  std::puts("Beek keyboard: native momentary/toggle and bank releases, transport, no auto-repeat, text/browser/menu guards, mapping identity and fresh overlay renders passed");
}
