#pragma once
template<class Add, class Require>
void testBeekActionsTooltip(const std::string& output,float scale,Add add,Require require,plugin::Model* gainModel) {
  using beekapoo::Module;
  auto* rack=APP->scene->rack;
  auto* source=add(gainModel,Vec());
  auto* voice=add(gainModel,Vec(90,0));
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(300,0)));
  rack->deselectAll();rack->select(voice,true);owner->collapse();
  for(int p:{0,1,2})owner->exposeParameter(voice->module->id,p);
  owner->expose(voice,voice->getOutput(0));owner->requestedWidth=255;owner->layoutControls();owner->step();
  auto* m=owner->getModule<Module>();
  auto* jack=dynamic_cast<beekapoo::ActionsCvJack*>(owner->getInput(Module::ACTIONS_INPUT));
  require(jack,"Actions input uses decorated native jack");
  settings::tooltips=true;APP->event->setHoveredWidget(jack);
  require(jack->tip&&jack->tip->native,"Native tooltip is retained");jack->tip->step();
  for(int i=0;i<Module::ACTION_CHANNEL_COUNT;++i)require(jack->tip->text.find(std::to_string(i+1)+" ["+beekapoo::ActionsTooltip::channelLabel(i)+"]: "+(i==Module::SCAN_CHANNEL?"OFF, ":"")+"no connection")!=std::string::npos,"Unpatched jack must list every assigned channel as disconnected");
  auto* cable=new engine::Cable;cable->outputModule=source->module;cable->outputId=0;cable->inputModule=m;cable->inputId=Module::ACTIONS_INPUT;APP->engine->addCable(cable);
  auto* cw=new app::CableWidget;cw->setCable(cable);rack->addCable(cw);
  auto& input=m->inputs[Module::ACTIONS_INPUT];
  // Exercise panel actions against the CV settings, not just their readout.
  input.channels=13;
  for(int i=0;i<16;++i)input.setVoltage(0.f,i);
  for(int i=0;i<4;++i)m->params[Module::settingParam(i)].setValue(1.f);
  m->process({});
  for(int i=0;i<4;++i)require(m->actionSetting(Module::settingParam(i))==1.f,"Connected zero-volt channels leave every knob setting unchanged");
  input.setVoltage(-10.f,10);input.setVoltage(-10.f,12);m->process({});
  voice->module->params[0].setValue(1.f);
  for(int action:{0,1,3,4})owner->parameterAction(action,false);
  require(voice->module->params[0].getValue()==1.f,"Negative probability CV blocks both exposed and all actions when it cancels the knob");
  input.setVoltage(0.f,10);input.setVoltage(0.f,12);input.setVoltage(-10.f,9);input.setVoltage(-10.f,11);m->process({});
  owner->parameterAction(0,false);
  require(voice->module->params[0].getValue()==1.f,"Negative wiggle CV cancels the amount knob and leaves the value unchanged");
  owner->parameterAction(1,false);
  require(voice->module->params[0].getValue()==0.f,"Negative randomize CV cancels the range knob");
  input.channels=0;m->process({});
  for(int i=0;i<4;++i)require(m->actionSetting(Module::settingParam(i))==1.f,"Removing CV restores the untouched knob values");
  input.channels=1;input.setVoltage(3.125f);jack->tip->step();
  require(jack->tip->text.find("1 [clock]:  3.125V")!=std::string::npos,"Mono shows numbered function and native voltage precision");
  require(jack->tip->text.find("2 [scan]: OFF, no connection")!=std::string::npos&&jack->tip->text.find("[unused]")==std::string::npos,"Mono must explicitly mark missing lanes without inventing voltages");
  require(jack->tip->text.find(source->module->model->getFullName())!=std::string::npos,"Native source module details are retained");
  auto render=[&](const char* name){
    auto* tip=jack->tip.get();auto* parent=owner->parent;Vec pos=owner->box.pos,tipPos=tip->box.pos;
    parent->removeChild(owner);APP->scene->removeChild(tip);
    widget::Widget shot;shot.box.size=Vec(owner->box.size.x+tip->box.size.x+18,std::max(owner->box.size.y,tip->box.size.y+85));
    owner->box.pos=Vec();tip->box.pos=Vec(owner->box.size.x+10,85);shot.addChild(owner);shot.addChild(tip);
    capture(&shot,output+name,scale,false);
    shot.removeChild(tip);shot.removeChild(owner);owner->box.pos=pos;tip->box.pos=tipPos;parent->addChild(owner);APP->scene->addChild(tip);
  };
  m->panelTheme=1;owner->applyTheme();render("/actions-mono-light.png");
  input.channels=16;for(int i=0;i<16;++i)input.setVoltage(i%2?0.f:5.f,i);input.setVoltage(-2.25f,1);jack->tip->step();
  for(int i=0;i<16;++i)require(jack->tip->text.find(std::to_string(i+1)+" ["+beekapoo::ActionsTooltip::channelLabel(i)+"]:")!=std::string::npos,"Every present lane has its function");
  require(jack->tip->text.find("2 [scan]: OFF, -2.250V")!=std::string::npos,"Signed voltages retained");
  for(bool clocked:{false,true}) {
    m->scanEnabled=true;m->clockedScan=clocked;jack->tip->step();
    require(jack->tip->text.find("2 [scan]: -2.250V")!=std::string::npos&&jack->tip->text.find("OFF")==std::string::npos,"Enabling Scan clears OFF in both continuous and clocked modes");
    for(int i=0;i<Module::ACTION_CHANNEL_COUNT;++i)require(jack->tip->text.find(std::to_string(i+1)+" ["+beekapoo::ActionsTooltip::channelLabel(i)+"]:")!=std::string::npos,"Scan mode does not reorder CV channels");
  }
  m->scanEnabled=false;jack->tip->step();
  require(jack->tip->text.find("2 [scan]: OFF, -2.250V")!=std::string::npos,"Disabling Scan updates the open tooltip without losing voltage");
  input.channels=13;jack->tip->step();
  require(jack->tip->text.find("14 [save new step]: no connection")!=std::string::npos,"Unavailable assigned lanes are labeled and disconnected");
  input.channels=14;input.setVoltage(0.f,13);jack->tip->step();
  require(jack->tip->text.find("14 [save new step]:  0.000V")!=std::string::npos&&jack->tip->text.find("15 [save current step]: no connection")!=std::string::npos,"Distinguish a connected Save New lane at zero volts from a disconnected Save Current lane");
  input.channels=16;jack->tip->step();
  m->panelTheme=2;owner->exposeParameter(voice->module->id,5);owner->layoutControls();owner->step();jack->tip->step();render("/actions-poly-dark.png");
  input.setVoltage(1.25f,0);jack->tip->step();require(jack->tip->text.find("1.250V")!=std::string::npos,"Live values refresh");
  APP->event->setHoveredWidget(nullptr);require(!jack->tip,"Tooltip closes on leave");
  APP->event->setHoveredWidget(jack);settings::tooltips=false;jack->step();require(!jack->tip,"Tooltip setting clears existing overlay");APP->event->setHoveredWidget(nullptr);settings::tooltips=true;
  widget::Widget::DragEnterEvent drag;drag.origin=source->getOutput(0);drag.button=GLFW_MOUSE_BUTTON_LEFT;jack->onDragEnter(drag);
  require(jack->tip,"Native cable drag hover is decorated");jack->step();require(!jack->tip,"Lost drag hover clears the overlay");
  APP->event->setHoveredWidget(jack);WeakPtr<ui::Tooltip> stale=jack->tip.get();APP->event->setHoveredWidget(nullptr);rack->clear();APP->history->clear();
  require(!stale||!stale->visible,"Deleting module leaves no visible tooltip");
  std::puts("Actions tooltip: mono/13/14/16 lanes, live/signed/zero voltages, native source details, channel changes and hover lifecycle passed");
}
