#pragma once
template<class Add, class Require>
void testBeekCustomLabels(const std::string& output, float scale, Add add, Require require) {
  using namespace beekapoo;
  auto* rack=APP->scene->rack;
  bool oldDark=settings::preferDarkPanels;
  std::set<std::string> browserSignatures;
  for(int sample=0;sample<48;++sample){
    settings::preferDarkPanels=sample%2;
    auto* preview=static_cast<Beekapoo*>(modelBeekapooPreview->createModuleWidget(nullptr));
    int params=0,ins=0,outs=0;
    for(auto* c:preview->controls->children){
      if(auto* p=dynamic_cast<app::ParamWidget*>(c)){
        ++params;
        auto* q=p->getParamQuantity();
        require(q,"Every browser control must have a parameter quantity");
        bool discrete=dynamic_cast<engine::SwitchQuantity*>(q)!=nullptr;
        require(discrete==(dynamic_cast<ExposedSwitch*>(p)!=nullptr),"Browser switches must use discrete quantities and continuous controls must use knobs");
        static const std::set<std::string> switchNames{"Sync","Sub octave","Bypass","Bass boost","Loop","Retrigger","Freeze","Mute","Invert","Run","Reverse"};
        require(discrete==bool(switchNames.count(q->getLabel())),"Browser control type must match the meaning of its label");
      }
      if(auto* p=dynamic_cast<PortFace*>(c)){if(p->input)++ins;else ++outs;}
    }
    require(params>=3&&params<=5&&ins>=1&&ins<=3&&outs>=1&&outs<=3,"Browser examples must remain small with at least one input and output");
    std::string signature=std::to_string(ins)+":"+std::to_string(outs);
    for(const auto& m:preview->browserModules)for(auto* q:m->paramQuantities){require(q,"Every browser parameter must have a quantity");signature+=q->getLabel();}
    browserSignatures.insert(signature);
    auto identity=preview->appearance.modules;
    preview->step();preview->step();require(preview->appearance.modules==identity,"Browser must not reroll on each frame");
    if(sample<3)capture(preview,output+string::f("/random-browser-%d.png",sample+1),scale,false);
    delete preview;
  }
  settings::preferDarkPanels=oldDark;
  require(browserSignatures.size()>1,"Browser examples must vary between instances");
  std::vector<app::ModuleWidget*> sources;
  auto* vco=plugin::getModel("Fundamental","VCO");
  require(vco,"Fundamental must be loaded for the label test");
  for(int i=0;i<3;++i)sources.push_back(add(vco,Vec(i*135,0)));
  auto* owner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec(700,0)));
  rack->deselectAll();for(auto* w:sources)rack->select(w,true);owner->collapse();
  while(!owner->parameters.empty()){
    auto p=owner->parameters.back();owner->toggleParameter(owner->find(p.id)->getParam(p.paramId));
  }
  while(!owner->ports.empty())owner->togglePort(owner->originalPort(owner->ports.back()));
  for(auto* w:sources)owner->exposeParameter(w->module->id,4);
  owner->expose(sources.front(),sources.front()->getInput(0));
  owner->expose(sources.back(),sources.back()->getOutput(0));
  owner->rename("FM trio");owner->requestedWidth=240;owner->getModule<beekapoo::Module>()->panelTheme.store(1);owner->step();owner->layoutControls();
  std::vector<Rect> positions;std::vector<std::string> identities;
  for(const auto& p:owner->parameters){positions.push_back(p.knob->box);identities.push_back(dynamic_cast<ParametricKnob*>(p.knob)->identity);}
  for(const auto& p:owner->ports)positions.push_back(p.face->box);
  auto originalHash=owner->appearance.modules;
  std::vector<json_t*> before;
  for(auto* w:sources)before.push_back(w->module->toJson());
  auto* menu=new ui::Menu;
  owner->parameters.front().knob->appendContextMenu(menu);
  ui::MenuItem *rename=nullptr, *lock=nullptr;
  for(auto* child:menu->children)if(auto* item=dynamic_cast<ui::MenuItem*>(child)){
    if(item->text=="Rename control group")rename=item;
    if(item->text=="Lock parameter")lock=item;
  }
  require(rename&&lock,"Front parameter menu must offer rename and lock");
  widget::Widget::ActionEvent action;
  lock->onAction(action);
  require(owner->randomLocked(owner->parameters.front().id,4) && owner->randomLocks.size()==1,
          "Front context lock affects only the clicked parameter");
  owner->toggleParameterLock(owner->parameters.front().id,4);
  rename->onAction(action);delete menu;
  auto* editor=dynamic_cast<BeekNameEditor*>(owner->nameEditor.get());require(editor,"Rename must open the label field");
  editor->field->setText("Warble");editor->close(true);APP->scene->removeChild(editor);delete editor;
  require(owner->customization.labels.size()==3,"Renaming a shared caption must rename all three exact parameters");
  for(auto* w:sources)require(owner->controlLabel({w->module->id,0,4},"")=="Warble","Grouped custom label must apply to each member");
  LabelKey input{sources.front()->module->id,1,0},out{sources.back()->module->id,2,0};
  owner->setControlLabels({input},"Pitch in");owner->setControlLabels({out},"Voice out");
  auto stored=owner->customization.labels;
  size_t at=0;
  for(const auto& p:owner->parameters){
    
    require(dynamic_cast<ParametricKnob*>(p.knob)->identity==identities[at],"Custom names must not alter knob drawing fingerprints");++at;
  }
  for(const auto& p:owner->ports){require(p.face->box.pos.equals(positions[at].pos)&&p.face->box.size.equals(positions[at].size),"Custom names must not alter jack positions or size");++at;}
  require(owner->appearance.modules==originalHash,"Custom names must not alter patch hashes");
  for(size_t i=0;i<sources.size();++i){auto* now=sources[i]->module->toJson();require(json_equal(before[i],now),"Renaming must not mutate inner module state or native names");json_decref(now);json_decref(before[i]);}
  int captions=0;for(const auto& c:owner->controlLabels)if(c.text=="Warble")++captions;
  require(captions==1,"Three renamed FM parameters must retain one shared caption");
  auto render=[&](const std::string& name){auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();capture(owner,output+name,scale,false);owner->box.pos=pos;parent->addChild(owner);};
  render("/renamed-group-light.png");
  auto requireGeometry = [&] {
    size_t i = 0;
    for (const auto& p : owner->parameters) {
      require(p.knob->box.pos.equals(positions[i].pos) && p.knob->box.size.equals(positions[i].size), "Renaming must preserve every knob position and size");
      ++i;
    }
  };
  requireGeometry();
  LabelKey individual{sources.front()->module->id,0,4};
  owner->setControlLabels({individual},"Hog");
  bool exactCase=false;
  for(const auto& label:owner->controlLabels)
    if(label.text=="Hog")exactCase=label.preserveCase;
  require(exactCase,"Custom captions must preserve mixed case independently of panel typography");
  require(owner->labelTargets(individual,true).size()==1,"An individual caption must leave its original group");
  require(owner->labelTargets({sources.back()->module->id,0,4},true).size()==2,"Rename all must exclude separated controls");
  require(dynamic_cast<ParametricKnob*>(owner->parameters.front().knob)->identity==identities.front(),"Separating a caption must preserve knob artwork");
  requireGeometry();
  render("/individual-name-light.png");
  for(const auto& label:owner->controlLabels)
    if(label.text=="Hog")require(label.prepared&&label.readable,"An individual name must fit its caption without moving knobs");
  owner->setControlLabels({individual},"");
  require(owner->controlLabel(individual,owner->sourceLabel(individual))==owner->sourceLabel(individual),"Clear custom name must restore the source name");
  requireGeometry();
  owner->setControlLabels({individual},"Warble");

  APP->history->undo();owner->step();require(!owner->customization.labels.count(individual),"Rename must support undo");
  APP->history->redo();owner->step();require(owner->customization.labels.size()==stored.size(),"Rename must support redo");
  // Unexpose/re-expose keeps the exact target's name.
  auto* param=sources.front()->getParam(4);owner->toggleParameter(param);owner->toggleParameter(param);
  require(owner->controlLabel({sources.front()->module->id,0,4},"")=="Warble","Unexposure must not discard a custom name");
  auto* saved=json_deep_copy(owner->getModule<beekapoo::Module>()->group);owner->restore(saved);json_decref(saved);
  auto* actualLabels=customLabelsJson(owner->customization.labels);auto* expectedLabels=customLabelsJson(stored);
  require(json_equal(actualLabels,expectedLabels),"Custom names must survive group save/load");json_decref(actualLabels);json_decref(expectedLabels);
  owner->duplicateAction(false);owner->step();
  Beekapoo* copy=nullptr;for(auto* w:rack->getModules())if(auto* b=dynamic_cast<Beekapoo*>(w))if(b!=owner)copy=b;
  require(copy,"Duplicate must create a second Beek");copy->step();
  require(copy->customization.labels.size()==stored.size(),"Duplicate must retain names");
  for(const auto& label:copy->customization.labels)require(copy->contains(copy->find(label.first.module)->module),"Duplicate labels must refer to copied modules");
  // Add to the original Rack menu in Adjust, Expose and Lock modes.
  owner->editSubpatch();auto* session=static_cast<RackEditSession*>(owner->editSession.get());require(session,"Edit session must open");session->step();
  for(int mode=0;mode<3;++mode){
    session->exposeMode=mode==1;session->randomLockMode=mode==2;
    Vec point;app::ParamWidget* source=nullptr;
    session->forControls([&](Rect r,app::PortWidget*,app::ParamWidget* p){
      if(!source&&p&&(mode==1?p->paramId!=4:p->paramId==4)&&r.getCenter().y>session->toolbarHeight){point=r.getCenter();source=p;}
    });require(source,"Native parameter must be in view");
    auto id=source->module->id;
    if(mode==2)owner->toggleRandomLock(id,-1);
    bool locked=owner->randomLocked(id,source->paramId);
    widget::EventContext context;widget::Widget::ButtonEvent event;event.context=&context;event.pos=point;event.button=GLFW_MOUSE_BUTTON_RIGHT;event.action=GLFW_PRESS;event.mods=0;
    session->onButton(event);
    require(event.isConsumed(),"Edit must forward right-click to the original parameter");
    bool hasRename=false,hasMenu=false,hasValueField=false;std::vector<widget::Widget*> overlays;
    ui::MenuItem* toggle=nullptr;
    for(auto* child:APP->scene->children)if(dynamic_cast<ui::MenuOverlay*>(child)){
      overlays.push_back(child);for(auto* sub:child->children)if(auto* m=dynamic_cast<ui::Menu*>(sub)){
        hasMenu=true;
        for(auto* item:m->children){
          hasValueField|=dynamic_cast<ui::TextField*>(item)!=nullptr;
          if(auto* row=dynamic_cast<ui::MenuItem*>(item)){
            hasRename|=row->text=="Rename control"||row->text=="Rename control group"||row->text=="Clear custom name";
            if(row->text==(locked?"Unlock parameter":"Lock parameter"))toggle=row;
          }
        }
      }
    }
    require(hasMenu&&hasValueField,"Native parameter menu must retain its value field in every edit mode");
    require(hasRename,"Native controls retain the Beekapoo control menu in all edit modes");
    require(toggle,"Edit menu must offer the appropriate lock or unlock action");
    if(mode==0) {
      auto* native = static_cast<ui::Menu*>(toggle->parent);
      auto* overlay = native->parent;
      native->step();
      overlay->removeChild(native);
      native->box.pos = Vec();
      capture(native, output + "/edit-parameter-lock-menu.png", scale, false);
      overlay->addChild(native);
    }
    toggle->onAction(action);
    require(owner->randomLocked(id,source->paramId)!=locked,"Edit context action must toggle the clicked parameter");
    if(mode==2)require(owner->randomLocked(id,0),"Unlocking a parameter must preserve other locks inherited from its module");
    owner->unlockRandomization();
    for(auto* overlay:overlays){APP->scene->removeChild(overlay);delete overlay;}
  }
  session->finish(true);owner->step();
  owner->getModule<beekapoo::Module>()->panelTheme.store(2);owner->step();render("/renamed-group-dark.png");
  std::vector<Rect> beforeClear;
  for(const auto& p:owner->parameters)beforeClear.push_back(p.knob->box);
  owner->clearCustomLabels();
  require(owner->customization.labels.empty(),"Clear all custom labels must clear parameters and ports");
  for(size_t i=0;i<owner->parameters.size();++i)
    require(owner->parameters[i].knob->box.pos.equals(beforeClear[i].pos)&&owner->parameters[i].knob->box.size.equals(beforeClear[i].size),"Clearing custom names must preserve current knob positions and sizes");
  APP->history->undo();owner->step();
  auto* restoredLabels=customLabelsJson(owner->customization.labels);auto* storedLabels=customLabelsJson(stored);
  require(json_equal(restoredLabels,storedLabels),"Clearing all custom labels must support undo");
  json_decref(restoredLabels);json_decref(storedLabels);
  rack->deselectAll();rack->select(copy,true);owner->mergeSelection();owner->step();
  require(owner->customization.labels.size()==stored.size()*2,"Merging Beeks must retain both sets of exact control labels");
  rack->clear();APP->history->clear();
  std::puts("Custom labels: grouped captions, native menus in all edit modes, state preservation, undo/redo, re-exposure, save/load and duplication passed; browser counts and stability passed");
}
