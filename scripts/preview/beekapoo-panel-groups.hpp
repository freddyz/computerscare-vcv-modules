#pragma once
template<class Add, class Require>
void renderBeekGroupedOutputs(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack;
  const char* slugs[]={"VCO","VCF","Delay","LFO","VCA-1","Mixer","Merge"};
  const char* titles[]={"Tin fern","Moss kettle","Bramble spool","Felt orchard","Copper rook","Brass orchard","Brass orchard"};
  const int counts[]={1,2,3,4,6,7,7};
  const float widths[]={90,165,240,300,420,240,360};
  for(int example=0;example<7;++example) {
    rack->clear();APP->history->clear();
    std::vector<app::ModuleWidget*> sources;
    for(int i=0;i<counts[example];++i) {
      auto* model=plugin::getModel("Fundamental",slugs[i]);
      require(model,"Grouped output examples need Fundamental modules");
      sources.push_back(add(model,Vec(i*180,0)));
    }
    auto* panel=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(1500,0)));
    rack->deselectAll();for(auto* w:sources)rack->select(w,true);panel->collapse();
    while(!panel->parameters.empty()){auto p=panel->parameters.back();panel->controls->removeChild(p.knob);delete p.knob;panel->parameters.pop_back();}
    while(!panel->ports.empty()){auto& p=panel->ports.back();panel->detachInput(p);panel->controls->removeChild(p.face);delete p.face;panel->ports.pop_back();}
    for(int i=0;i<counts[example];++i) {
      auto* w=sources[i];
      for(int id=0;id<std::min(2+i%2,int(w->module->params.size()));++id)panel->exposeParameter(w->module->id,i==0?(id==0?2:5):i==1?id+1:id);
      auto ins=w->getInputs();auto outs=w->getOutputs();
      require(!ins.empty()&&!outs.empty(),"Gallery modules must have visible input/output jacks");
      for(int id=0;i!=6&&id<std::min(1+(i+example)%2,int(ins.size()));++id)panel->expose(w,ins[id]);
      for(int id=0;id<std::min(i==6?1:1+(i+example)%3,int(outs.size()));++id)panel->expose(w,outs[id]);
    }
    auto* state=panel->getModule<beekapoo::Module>();
    state->setPatchName(titles[example],true);state->panelTheme.store(example%2+1);
    if(example>=5)state->hideControls.store(true);
    panel->arrangeByModule=true;panel->groupPortsByModule=true;panel->requestedWidth=widths[example];panel->layoutControls();
    for(size_t i=0;i<sources.size();++i) {
      require(panel->memberFrames[i]->visible&&panel->memberFrames[i]->paintedOutput&&!panel->memberInputFrames[i]->visible&&!panel->memberOutputFrames[i]->visible,"Gallery paints outputs on one module solid");
    }
    if(!panel->ports.empty())for(const auto& p:panel->ports)
      require(p.face->box.size==panel->ports.front().face->box.size &&
                  p.face->compact==panel->ports.front().face->compact,
              "Dense and sparse module tiles share one exposed jack size");
    auto* parent=panel->parent;auto pos=panel->box.pos;parent->removeChild(panel);panel->box.pos=Vec();
    capture(panel,output+"/grouped-outputs-"+std::to_string(counts[example])+(example>=5?"-"+std::to_string(int(widths[example])):"")+".png",scale,false);
    panel->box.pos=pos;parent->addChild(panel);
  }
  rack->clear();APP->history->clear();
}

template<class Add, class Require>
void testBeekPanelGroups(const std::string& output,float scale,Add add,Require require,plugin::Model* model) {
  for(float width:{36.f,60.f,72.f,90.f,150.f,240.f})
    for(int inputs=0;inputs<=8;++inputs)for(int outputs=0;outputs<=8;++outputs) {
      auto plan=beekapoo::modulePortLayout(inputs,outputs,width);
      float area=plan.input.width*plan.input.height+plan.output.width*plan.output.height;
      require(std::abs(area-width*plan.height)<.1f,"Input/output layout regions tile the full port area");
      for(auto r:{plan.input,plan.output})
        require(r.x>=0&&r.y>=0&&r.x+r.width<=width+.01f&&r.y+r.height<=plan.height+.01f,"Port faces remain inside their module region");
      float overlapX=std::min(plan.input.x+plan.input.width,plan.output.x+plan.output.width)-std::max(plan.input.x,plan.output.x);
      float overlapY=std::min(plan.input.y+plan.input.height,plan.output.y+plan.output.height)-std::max(plan.input.y,plan.output.y);
      require(overlapX<=.01f||overlapY<=.01f,"Input/output face allocations do not overlap");
    }
  // A mixed seven-module patch must not become seven full-height columns.
  std::vector<beekapoo::ModuleGroupCount> mixed;
  for(auto values:std::vector<std::array<int,3>>{{{3,1,0}},{{2,0,1}},{{2,1,2}},{{1,1,2}},{{1,1,1}},{{1,0,0}},{{0,0,1}}}) {
    beekapoo::ModuleGroupCount g;g.params=values[0];g.inputs=values[1];g.outputs=values[2];mixed.push_back(g);
  }
  for(float width:{240.f,360.f}) {
    auto tiles=beekapoo::moduleGroupLayout(mixed,width,310);
    require(tiles.size()==mixed.size(),"Mixed module groups fit both panel widths");
    require(tiles.back().width*tiles.back().height<tiles.front().width*tiles.front().height*.75f,"A single output gets substantially less space than a full control group");
    require(std::any_of(tiles.begin(),tiles.end(),[](beekapoo::ModuleGroupRect r){return r.y>0;}),"Mixed groups pack into multiple rows");
    for(size_t i=0;i<tiles.size();++i) {
      auto a=tiles[i];
      require(a.x>=0&&a.y>=0&&a.x+a.width<=width+.01f&&a.y+a.height<=310.01f,"Packed tiles remain within the panel");
      for(size_t j=0;j<i;++j) {
        auto b=tiles[j];
        require(!Rect(Vec(a.x,a.y),Vec(a.width,a.height)).intersects(Rect(Vec(b.x,b.y),Vec(b.width,b.height))),"Packed module tiles never overlap");
      }
    }
  }
  auto* rack=APP->scene->rack;
  std::vector<app::ModuleWidget*> voices;
  for(int i=0;i<3;++i)voices.push_back(add(model,Vec(i*100,0)));
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(500,0)));
  rack->deselectAll();for(auto* voice:voices)rack->select(voice,true);owner->collapse();
  // Keep this topology explicit, independent of automatic initial exposure.
  while(!owner->parameters.empty()) {
    auto p=owner->parameters.back();owner->controls->removeChild(p.knob);delete p.knob;owner->parameters.pop_back();
  }
  while(!owner->ports.empty()) {
    auto& p=owner->ports.back();owner->detachInput(p);owner->controls->removeChild(p.face);delete p.face;owner->ports.pop_back();
  }
  for(int i=0;i<3;++i) {
    owner->exposeParameter(voices[i]->module->id,0);
    owner->exposeParameter(voices[i]->module->id,i==1?1:2);
    owner->expose(voices[i],voices[i]->getInput(0));
    owner->expose(voices[i],voices[i]->getOutput(0));
  }
  auto* m=owner->getModule<beekapoo::Module>();m->setPatchName("Rowan kettle",true);
  // Measure the same sequence-aware header that is actually drawn, including
  // widths at which the step selector changes the preferred header row.
  owner->appendSequenceStep();
  for (int steps : {1, 2, 12}) {
    owner->sequence.steps.resize(steps);
    for (int width = 60; width <= 480; width += 15) for (int mode : {1, 2}) {
      owner->arrangeByModule = true; owner->groupPortsByModule = mode == 2;
      owner->requestedWidth = width; owner->layoutControls();
      const auto header = beekapoo::Beekapoo::headerLayout(owner->box.size.x, owner->members.size(), steps);
      require(owner->ownFrame->box.pos.y >= header.height,
              "Grouped action strip starts below the actual sequence-aware header");
      for (auto* block : owner->memberFrames) if (block->visible)
        require(block->box.pos.y >= owner->ownFrame->box.getBottom(),
                "Grouped module blocks clear both action-control rows at every width");
      float firstBlock = INFINITY;
      for (auto* block : owner->memberFrames) if (block->visible)
        firstBlock = std::min(firstBlock, block->box.pos.y);
      auto fitsStrip = [&](widget::Widget* control) {
        if (control->visible)
          require(control->box.getBottom() < firstBlock,
                  "Every action button and range/probability knob clears the module headings");
      };
      for (auto* button : owner->actionButtons) fitsStrip(button);
      for (auto* button : owner->sequenceButtons) fitsStrip(button);
      fitsStrip(owner->regenerateButton); fitsStrip(owner->growPatchButton);
      fitsStrip(owner->getInput(beekapoo::Module::ACTIONS_INPUT));
      for (int id : {beekapoo::Module::WIGGLE_RANGE, beekapoo::Module::WIGGLE_PROBABILITY,
                     beekapoo::Module::RANDOM_RANGE, beekapoo::Module::RANDOM_PROBABILITY})
        fitsStrip(owner->getParam(id));
    }
  }
  owner->sequence.steps.resize(2);
  for (float width : {150.f, 240.f, 300.f, 420.f, 600.f, 660.f}) {
    owner->arrangeByModule = owner->groupPortsByModule = true;
    owner->requestedWidth = width; owner->rename("Beekapoo");
    m->panelTheme.store(width == 150 || width == 300 || width == 660 ? 2 : 1);
    owner->layoutControls();
    auto header = beekapoo::Beekapoo::headerLayout(width, 7, 2);
    if (width < 660)
      require(header.buttons[0].pos.y > header.logo.getBottom(),
              "Narrow and medium headers preserve title space with a lower button row");
    else
      require(header.text && header.buttons[0].getBottom() == header.logo.getBottom()-1 && header.artwork.size.x >= 240,
              "Wide headers retain full captions and bottom-align inline buttons");
    auto* parent = owner->parent; auto pos = owner->box.pos;
    parent->removeChild(owner); owner->box.pos = Vec();
    capture(owner, output + string::f("/grouped-header-%.0f.png", width), scale, false);
    owner->box.pos = pos; parent->addChild(owner);
  }
  owner->clearSequenceSteps();
  std::vector<float> values;
  for(auto* voice:voices)for(auto& p:voice->module->params)values.push_back(p.getValue());
  auto unchanged=[&] {
    int at=0;for(auto* voice:voices)for(auto& p:voice->module->params)
      require(p.getValue()==values[at++],"Layout/lock changes never alter source parameter values");
  };
  auto key=[&](int code,int action=GLFW_PRESS) {
    widget::EventContext context;widget::Widget::HoverKeyEvent e;
    e.context=&context;e.key=code;e.action=action;e.mods=0;owner->onHoverKey(e);
  };
  auto& prefs = beekapoo::preferences();
  bool savedShortcuts = prefs.disablePanelShortcuts;
  prefs.disablePanelShortcuts = true;
  key(GLFW_KEY_L);
  require(!owner->frontLockMode, "Disabled normal-panel shortcuts do not act");
  prefs.disablePanelShortcuts = false;
  auto click=[&](app::ParamWidget* p) {
    widget::EventContext context;widget::Widget::ButtonEvent e;
    e.context=&context;e.pos=p->box.getCenter();e.action=GLFW_PRESS;e.button=GLFW_MOUSE_BUTTON_LEFT;e.mods=0;owner->onButton(e);
    require(e.isConsumed(),"Lock click is consumed before knob/button handling");
    require(e.getTarget()==nullptr,"Lock clicks must not arm Rack's module dragging");
  };
  owner->layoutControls();key(GLFW_KEY_L);key(GLFW_KEY_L,GLFW_REPEAT);
  require(owner->frontLockMode,"L toggles front locks once, ignoring repeats");
  auto first=owner->parameters.front();
  Vec lockedPosition=owner->box.pos;
  rack->select(owner,true); // Selected modules must not bypass lock handling either.
  click(first.knob);owner->step();
  require(owner->box.pos==lockedPosition,"Locking leaves module position unchanged");
  require(owner->randomLocked(first.id,first.paramId),"Front click locks original parameter");unchanged();
  click(first.knob);require(!owner->randomLocked(first.id,first.paramId),"Front click unlocks original parameter");
  owner->toggleRandomLock(first.id,-1);click(first.knob);
  require(!owner->randomLocked(first.id,first.paramId)&&owner->randomLocked(first.id,23),"Front unlock splits module lock without unlocking other parameters");
  auto momentary=owner->parameters[3];click(momentary.knob);unchanged();
  key(GLFW_KEY_ESCAPE);require(!owner->frontLockMode,"Escape leaves front lock mode");
  rack->deselectAll();
  for(int mode=1;mode<=2;++mode)for(float width:{60.f,90.f,150.f,240.f,360.f}) {
    owner->arrangeByModule=true;owner->groupPortsByModule=mode==2;owner->requestedWidth=width;
    owner->layoutControls();unchanged();
    int shown=0;for(auto* b:owner->memberFrames)shown+=b->visible;
    require(shown==3,"Every represented module gets a separate block");
    auto drawIndex=[&](widget::Widget* w){return std::distance(owner->children.begin(),std::find(owner->children.begin(),owner->children.end(),w));};
    for(auto* b:owner->memberFrames)if(b->visible) {
      require(drawIndex(b)<drawIndex(owner->inputFrame)&&drawIndex(b)<drawIndex(owner->outputFrame),"Shared input/output perspective faces draw after module parameter backgrounds");
      require(drawIndex(b)<drawIndex(owner->controls),"Controls draw above their module backgrounds");
    }
    require(!owner->frame->visible,"Grouped blocks must have no backing frame");
    float right=0;for(auto* b:owner->memberFrames)if(b->visible)right=std::max(right,b->box.getRight());
    require(std::abs(right-owner->box.size.x)<.01f,"Grouped blocks reach the panel right edge without a second content inset");
    std::vector<Rect> occupied;
    for(auto& p:owner->parameters) {
      require(p.knob->visible,"Every grouped parameter remains visible");
      bool inside=false;for(auto* b:owner->memberFrames)if(b->visible)
        inside|=b->box.contains(p.knob->box.pos)&&b->box.contains(p.knob->box.getBottomRight());
      require(inside,"Grouped parameters stay within module blocks");occupied.push_back(p.knob->box);
    }
    for(auto& p:owner->ports) {
      require(p.face->box.size==owner->ports.front().face->box.size &&
                  p.face->compact==owner->ports.front().face->compact,
              "Input and output jacks share a size across every module block");
      require(p.face->visible,"Every grouped jack remains visible");occupied.push_back(p.face->box);
      if(mode==2) {
        size_t index=0;while(index<owner->groupedSections[0].size()&&owner->groupedSections[0][index].memberId!=p.id)++index;
        require(index<owner->groupedSections[0].size(),"Grouped port has a member region");
        auto* b=(p.input?owner->memberInputFrames:owner->memberOutputFrames)[index];
        require(!b->visible&&b->box.contains(p.face->box.pos)&&b->box.contains(p.face->box.getBottomRight()),"Grouped jacks stay inside invisible layout regions");
      }
    }
    for(int theme:{1,2}) {
      m->panelTheme.store(theme);owner->applyTheme();
      for(size_t i=0;i<owner->memberFrames.size();++i) {
        auto* in=owner->memberInputFrames[i];auto* out=owner->memberOutputFrames[i];
        require(!in->visible&&!out->visible&&owner->memberFrames[i]->paintedOutput==(mode==2),"All-by-module paints outputs without a second frame");
        if(mode==2) {
          require(in->faceColor.r==owner->inputFrame->faceColor.r&&out->faceColor.r==owner->outputFrame->faceColor.r,("Grouped jack backgrounds match the normal input/output theme: mode="+std::to_string(mode)+" width="+std::to_string(width)+" theme="+std::to_string(theme)+" input="+std::to_string(in->faceColor.r)+" expected="+std::to_string(owner->inputFrame->faceColor.r)+" output="+std::to_string(out->faceColor.r)+" expected="+std::to_string(owner->outputFrame->faceColor.r)).c_str());
          auto body=owner->memberFrames[i]->box;
          auto contained=[&](Rect r){return r.pos.x>=body.pos.x-.01f&&r.pos.y>=body.pos.y-.01f&&r.getRight()<=body.getRight()+.01f&&r.getBottom()<=body.getBottom()+.01f;};
          require(contained(in->box)&&contained(out->box),"Module background extends behind both input and output regions");
          require(owner->memberFrames[i]->outputStart==out->box.pos-body.pos &&
                      owner->memberFrames[i]->outputColor.r==owner->outputFrame->faceColor.r,
                  "Output paint follows its layout boundary and current theme");
        }
      }
    }
    for(size_t i=0;i<occupied.size();++i)for(size_t j=i+1;j<occupied.size();++j)
      require(!occupied[i].intersects(occupied[j]),"Grouped controls never overlap");
    if(width==150||width==240) {
      m->panelTheme.store((mode==1)==(width==240)?1:2);owner->applyTheme();
      owner->setFrontLockMode(mode==2);owner->saveGroup();
      auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
      capture(owner,output+"/module-groups-"+std::to_string(mode)+"-"+std::to_string(int(width))+".png",scale,false);
      owner->box.pos=pos;parent->addChild(owner);
    }
  }
  owner->setFrontLockMode(false);
  prefs.disablePanelShortcuts = savedShortcuts;
  int64_t portOnlyId = voices.back()->module->id;
  for (auto it = owner->parameters.begin(); it != owner->parameters.end();) {
    if (it->id != portOnlyId) {
      ++it;
      continue;
    }
    owner->controls->removeChild(it->knob);
    delete it->knob;
    it = owner->parameters.erase(it);
  }
  owner->requestedWidth = 150;
  owner->layoutControls();
  const Rect block = owner->groupedSections[0].back().block;
  require(block.pos.y > owner->memberFrames.front()->box.pos.y,
          "The port-only module must occupy the second row");
  auto checkAction = [&](int kind, Vec point) {
    owner->updateSectionAddButtons(Vec(-1, -1));
    owner->updateSectionAddButtons(point);
    auto* button = owner->sectionAddButtons[kind];
    require(button->visible && button->box.pos.y < block.pos.y &&
                button->box.getBottom() > block.pos.y &&
                button->box.getRight() <= block.getRight(),
            "Section actions must align to the hovered module's top edge");
    require(std::abs(button->box.pos.y - (block.pos.y - button->box.size.y * .4f)) < .01f,
            "Grouped section controls use the same vertical inset as controls grouped by type");
  };
  for (auto& port : owner->ports)
    if (port.id == portOnlyId) {
      int kind = 0;
      checkAction(kind, port.face->box.getCenter());
      owner->updateSectionAddButtons(Vec(block.getRight() - 8.f, block.pos.y + 5.f));
      auto* add = owner->sectionAddButtons[kind];
      require(add->visible, "Moving along the block edge must keep the jack's actions open");
      owner->updateSectionAddButtons(add->box.getCenter());
      require(add->visible, "The jack's Expose Another button must remain reachable");
    }
  checkAction(0, block.pos + Vec(6, 5));
  auto* parent = owner->parent;
  auto pos = owner->box.pos;
  parent->removeChild(owner);
  owner->box.pos = Vec();
  capture(owner, output + "/module-groups-port-only.png", scale, false);
  owner->box.pos = pos;
  parent->addChild(owner);

  // Every menu captures the hovered member before the pointer leaves its block.
  auto otherExposures = [&] {
    std::set<std::tuple<int64_t,int,int>> result;
    for (const auto& p : owner->parameters) if (p.id != portOnlyId) result.insert({p.id,0,p.paramId});
    for (const auto& p : owner->ports) if (p.id != portOnlyId) result.insert({p.id,p.input?1:2,p.portId});
    return result;
  };
  auto count = [&](int kind) {
    int n=0;
    if (kind==0) { for(const auto& p:owner->parameters) n += p.id==portOnlyId; }
    else { for(const auto& p:owner->ports) n += p.id==portOnlyId && p.input==(kind==1); }
    return n;
  };
  auto others=otherExposures();
  for (int operation : {0,1,2}) for (int kind=0;kind<3;++kind) {
    owner->updateSectionAddButtons(Vec(-1,-1));
    for(const auto& section:owner->groupedSections[0]) if(section.memberId==portOnlyId)
      owner->updateSectionAddButtons(section.hit.getCenter());
    auto* button=operation==0?owner->sectionAddButtons[0]:operation==1?owner->sectionRerollButtons[0]:owner->sectionRemoveButtons[0];
    int before=count(kind);
    button->action();
    auto* overlay=dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    require(overlay,"Module block actions open a choice menu");
    auto* menu=dynamic_cast<ui::Menu*>(overlay->children.front());
    require(menu && menu->children.size()==3,"Each block action offers Parameter, Input, Output");
    auto it=menu->children.begin();std::advance(it,kind);
    auto* item=dynamic_cast<ui::MenuItem*>(*it);
    require(item && item->text==(kind==0?"Parameter":kind==1?"Input":"Output"),"Module menu labels match control kinds");
    if(operation==0 && kind==0) {
      menu->step();auto menuPos=menu->box.pos;overlay->removeChild(menu);menu->box.pos=Vec();
      capture(menu,output+"/module-block-add-menu.png",scale,false);
      menu->box.pos=menuPos;overlay->addChild(menu);
    }
    // Moving elsewhere while the menu is open must not retarget its action.
    owner->updateSectionAddButtons(owner->groupedSections[0].front().hit.getCenter());
    widget::Widget::ActionEvent e;item->onAction(e);
    overlay->parent->removeChild(overlay);delete overlay;
    require(count(kind)==before+(operation==0?1:operation==2?-1:0),"Scoped action changes only the chosen kind's count");
    require(otherExposures()==others,"Module actions never alter another member's exposures");
    unchanged();
  }
  owner->exposeParameter(portOnlyId, 0);
  owner->exposeParameter(portOnlyId, 2);
  owner->saveGroup();auto* data=m->dataToJson();
  m->dataFromJson(data);json_decref(data);owner->step();
  require(owner->arrangeByModule&&owner->groupPortsByModule,"Reload retains all-controls-by-module arrangement");
  require(owner->randomLocked(first.id,23),"Reload retains locks made from the front");
  auto savedLocks=owner->randomLocks;
  Vec unlockPosition=owner->box.pos;
  owner->growButton->action();
  auto* overlay=dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
  require(overlay,"Main functions menu opens");
  auto* menu=dynamic_cast<ui::Menu*>(overlay->children.front());
  ui::MenuItem* unlock=nullptr;
  for(auto* child:menu->children)if(auto* item=dynamic_cast<ui::MenuItem*>(child))if(item->text=="Unlock all params")unlock=item;
  require(unlock&&!unlock->disabled,"Main menu exposes Unlock all when locks exist");
  widget::Widget::ActionEvent action;unlock->onAction(action);
  require(owner->randomLocks.empty()&&owner->box.pos==unlockPosition,"Unlock all clears both parameter and module locks without moving the panel");
  overlay->parent->removeChild(overlay);delete overlay;
  APP->history->undo();owner->step();require(owner->randomLocks==savedLocks,"Unlock all is undoable");
  owner->toggleParameterLock(first.id,first.paramId);
  APP->history->undo();owner->step();
  require(owner->randomLocks==savedLocks,"Undo restores front-panel locks");
  APP->history->redo();owner->step();
  require(owner->randomLocked(first.id,first.paramId),"Redo restores front-panel lock changes");
  auto hasRenameModule = [&](bool grouped) {
    owner->arrangeByModule = grouped;
    ui::Menu context;
    owner->appendLabelMenu(&context, {first.id, 0, first.paramId}, true);
    for (auto* child : context.children)
      if (auto* item = dynamic_cast<ui::MenuItem*>(child))
        if (item->text == "Rename module") return true;
    return false;
  };
  require(!hasRenameModule(false) && hasRenameModule(true),
          "Module rename is available only in grouped views");
  const beekapoo::LabelKey heading{first.id, beekapoo::moduleHeadingLabel, 0};
  owner->setControlLabels({heading}, "Main Voice");
  {
    ui::Menu context;
    owner->appendContextMenu(&context);
    for (auto* child : context.children)
      if (auto* item = dynamic_cast<ui::MenuItem*>(child))
        require(item->text != "Expose port" && item->text != "Expose parameter",
                "Manual exposure belongs in Edit Mode");
  }
  owner->requestedWidth = 420;
  owner->layoutControls();
  require(owner->managementButtons.size() == 2 &&
              owner->managementButtons[1]->text == "Save",
          "There is no Eject button in the header");
  owner->growButton->action();
  auto* functionsOverlay = APP->scene->children.back();
  auto* functions = dynamic_cast<ui::Menu*>(functionsOverlay->children.front());
  bool hasEject = false;
  for (auto* child : functions->children)
    if (auto* item = dynamic_cast<ui::MenuItem*>(child))
      hasEject |= item->text == "Eject Subpatch";
  require(hasEject, "The three-dot menu offers Eject Subpatch");
  APP->scene->removeChild(functionsOverlay);
  delete functionsOverlay;
  require(!owner->stepSelector->visible, "One step needs no header selector");
  owner->appendSequenceStep();
  require(owner->stepSelector->visible, "The header selector appears with a sequence");
  owner->deleteSequenceStep();
  require(!owner->stepSelector->visible, "Returning to one step hides the header selector");
  Vec section = owner->groupedSections[0].front().hit.getCenter();
  owner->updateSectionAddButtons(section);
  require(owner->sectionAddButtons[0]->visible, "An unlocked section shows its hover controls");
  ui::Menu exposureMenu;
  owner->appendExposureLock(&exposureMenu);
  auto* lockItem = dynamic_cast<ui::MenuItem*>(exposureMenu.children.front());
  require(lockItem && lockItem->text == "Lock exposure", "Exposure lock is a menu toggle");
  widget::Widget::ActionEvent lockEvent;
  lockItem->onAction(lockEvent);
  owner->updateSectionAddButtons(section);
  require(owner->exposureLocked() && !owner->sectionAddButtons[0]->visible &&
              !owner->sectionRerollButtons[0]->visible &&
              !owner->sectionRemoveButtons[0]->visible,
          "Locked exposure hides all section hover controls");
  auto* actions = owner->getInput(beekapoo::Module::ACTIONS_INPUT);
  std::vector<widget::Widget*> strip;
  for (int channel = 0; channel < 4; ++channel)
    strip.push_back(owner->actionButtons[beekapoo::Module::polyAction(channel)]);
  for (int id : {beekapoo::Module::WIGGLE_RANGE, beekapoo::Module::WIGGLE_PROBABILITY,
                 beekapoo::Module::RANDOM_RANGE, beekapoo::Module::RANDOM_PROBABILITY})
    strip.push_back(owner->getParam(id));
  strip.push_back(owner->regenerateButton);
  strip.push_back(owner->growPatchButton);
  for (auto* step : owner->sequenceButtons) strip.push_back(step);
  strip.push_back(actions);
  float right = 0;
  for (auto* control : strip) {
    require(control->visible && control->box.pos.x >= right &&
                std::abs(control->box.getCenter().y - actions->box.getCenter().y) < 2.f,
            "Wide Controls strip fits in one row in its display order");
    right = control->box.getRight();
  }
  parent = owner->parent;
  pos = owner->box.pos;
  parent->removeChild(owner);
  owner->box.pos = Vec();
  capture(owner, output + "/controls-single-row.png", scale, false);
  owner->box.pos = pos;
  parent->addChild(owner);
  auto narrowHeader = beekapoo::Beekapoo::headerLayout(45, 10, 1, true);
  require(!narrowHeader.visible[0] && !narrowHeader.visible[1] &&
              narrowHeader.actions.getRight() < narrowHeader.buttons[2].pos.x &&
              narrowHeader.actions.getCenter().y == narrowHeader.buttons[2].getCenter().y,
          "The smallest header keeps CV and menu on one row, hiding Edit");
  auto eyeHeader = beekapoo::Beekapoo::headerLayout(60, 10, 1, true);
  require(eyeHeader.visible[0] && eyeHeader.editIconOnly,
          "An eye-only Edit button fits beside CV and menu at four HP");
  for(float width=45;width<=900;width+=15)for(int steps:{1,2,12}) {
    auto shown=beekapoo::Beekapoo::headerLayout(width,9,steps,false);
    auto hidden=beekapoo::Beekapoo::headerLayout(width,9,steps,true);
    require(shown.height==hidden.height,"Hiding the strip must never change header height");
    if(width>=150)require(shown.showSelector==hidden.showSelector,"Roomy header keeps its sequence selector when the strip is hidden");
  }
  m->hideControls.store(true);
  for (float width : {60.f, 240.f, 420.f}) {
    owner->requestedWidth = width;
    owner->layoutControls();
    require(!owner->ownFrame->visible && !owner->regenerateButton->visible,
            "Hiding controls removes the action strip");
    require(owner->stepSelector->visible == beekapoo::Beekapoo::headerLayout(
                width,owner->members.size(),owner->sequence.steps.size(),true).showSelector,
            "The sequence selector remains in the header when it fits");
    Rect cv = owner->getInput(beekapoo::Module::ACTIONS_INPUT)->box;
    Rect edit = owner->managementButtons[0]->box;
    require(cv.getRight() < edit.pos.x &&
                cv.getCenter().y == edit.getCenter().y,
            "Actions CV remains visible immediately to the left of Edit");
    for (auto* button : owner->managementButtons)
      require(!button->visible || !cv.intersects(button->box),
              "The header CV jack must clear all other header controls");
    require(std::any_of(owner->controlLabels.begin(), owner->controlLabels.end(),
                        [](const beekapoo::Beekapoo::ControlLabel& label) {
                          return label.text == "Main Voice" && label.preserveCase;
                        }),
            "Grouped headings render the exact custom module name");
    if (width <= 240) {
      auto* parent = owner->parent;
      auto pos = owner->box.pos;
      parent->removeChild(owner);
      owner->box.pos = Vec();
      capture(owner, output + "/controls-hidden-" + std::to_string(int(width)) +
                         ".png", scale, false);
      owner->box.pos = pos;
      parent->addChild(owner);
    }
  }
  data = m->dataToJson();
  m->dataFromJson(data);
  json_decref(data);
  owner->step();
  require(owner->controlsHidden && owner->exposureLocked() &&
              owner->controlLabel(heading, "") == "Main Voice",
          "Controls visibility, exposure lock and module names survive a patch reload");
  auto* external = add(model, Vec(1500, 0));
  auto* cable = new engine::Cable;
  cable->outputModule = voices[0]->module;
  cable->outputId = 0;
  cable->inputModule = external->module;
  cable->inputId = 0;
  APP->engine->addCable(cable);
  auto cableId = cable->id;
  auto* wire = new app::CableWidget;
  wire->setCable(cable);
  rack->addCable(wire);
  owner->step();
  size_t beforeClear = owner->ports.size();
  owner->clearExposure(3);
  require(owner->parameters.empty() && owner->ports.size() == 1 &&
              !owner->ports[0].input && rack->getCable(cableId),
          "Clear everything keeps the patched jack and its original cable");
  APP->history->undo();
  owner->step();
  require(!owner->parameters.empty() && owner->ports.size() == beforeClear &&
              rack->getCable(cableId),
          "One Undo restores the cleared controls and preserves the cable");
  owner->arrangeByModule=false;owner->layoutControls();
  for(auto* frames:{&owner->memberFrames,&owner->memberInputFrames,&owner->memberOutputFrames})
    for(auto* b:*frames)require(!b->visible,"Switching back hides all module faces");
  rack->deselectAll();
  owner->editSubpatch();
  auto* param = owner->find(first.id)->getParam(first.paramId);
  bool exposedBefore = owner->exposed(param);
  owner->toggleParameter(param);
  require(owner->exposureLocked() && owner->exposed(param) != exposedBefore,
          "Edit Mode can still toggle exposure while the panel is locked");
  rack->select(owner->find(first.id), true);
  ui::Menu selection;
  rack->appendSelectionContextMenu(&selection);
  for (auto* child : APP->scene->children)
    if (auto* hooks = dynamic_cast<beekapoo::BeekapooRackHooks*>(child))
      hooks->wrapMenus(&selection);
  bool hasRemove = false;
  ui::MenuLabel* previousHeading = nullptr;
  for (auto* child : selection.children) {
    if (auto* item = dynamic_cast<beekapoo::RemoveBeekapooMembersMenuItem*>(child))
      hasRemove |= item->owner.get() == owner && previousHeading &&
                   previousHeading->text == "Beekapoo";
    previousHeading = dynamic_cast<ui::MenuLabel*>(child);
  }
  require(hasRemove, "The native selection menu puts removal under Beekapoo");
  static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->finish(true);
  auto* empty = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(1800, 0)));
  auto* placement = new history::ModuleAdd;
  placement->setModule(empty);
  APP->history->push(placement);
  bool savedStartEmpty = prefs.startEmpty;
  prefs.startEmpty = true;
  empty->generateOnBrowserAdd();
  prefs.startEmpty = savedStartEmpty;
  require(empty->members.empty() && !empty->getModule<beekapoo::Module>()->freshDefault,
          "Plugin-wide empty default skips generation for a fresh browser placement");
  rack->clear();APP->history->clear();
  std::puts("Beek front locks and module blocks: native clicks, module-lock exceptions, source-state preservation, dense sizing, reload passed");
}
