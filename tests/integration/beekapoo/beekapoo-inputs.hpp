#pragma once
template <class Add, class Require>
void testBeekProtectedGestures(Add add, Require require) {
  using namespace beekapoo;
  auto* rack = APP->scene->rack;
  rack->clear();
  APP->history->clear();
  auto* model = plugin::getModel("computerscare", "demo-gain");
  auto* a = add(model, Vec());
  auto* b = add(model, Vec(90, 0));
  auto* outside = add(model, Vec(480, 0));
  auto* owner = static_cast<Beekapoo*>(add(modelBeekapooPreview, Vec(300, 0)));
  auto* source = a->getOutput(0);
  auto wire = [&](app::ModuleWidget* target, int input) {
    auto* c = new engine::Cable;
    c->outputModule = a->module;
    c->outputId = 0;
    c->inputModule = target->module;
    c->inputId = input;
    APP->engine->addCable(c);
    auto* cw = new app::CableWidget;
    cw->setCable(c);
    rack->addCable(cw);
    return cw;
  };
  auto* first = wire(b, 0);
  auto* second = wire(b, 1);
  auto* lower = wire(outside, 0);
  rack->select(a, true);
  rack->select(b, true);
  owner->collapse();
  PortFace face;
  face.owner = owner;
  face.source = source;
  face.input = false;
  auto& plugs = rack->getPlugContainer()->children;
  auto& cables = rack->getCableContainer()->children;
  auto raise = [](std::list<widget::Widget*>& list, widget::Widget* w) {
    list.splice(list.end(), list, std::find(list.begin(), list.end(), w));
  };
  auto checkMenu = [&](app::PortWidget* port, bool protectedStack) {
    face.source = port;
    widget::EventContext ctx;
    widget::Widget::ButtonEvent press;
    press.context = &ctx;
    press.action = GLFW_PRESS;
    press.button = GLFW_MOUSE_BUTTON_RIGHT;
    press.mods = 0;
    face.onButton(press);
    auto* overlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    require(overlay, "Expected a jack menu");
    auto* menu = dynamic_cast<ui::Menu*>(overlay->children.front());
    require(menu, "Expected a Rack port menu");
    bool custom = false, clone = false;
    for (auto* child : menu->children)
      if (auto* item = dynamic_cast<ui::MenuItem*>(child)) {
        custom |= item->text == "Plugin disconnect";
        clone |= item->text == string::translate("PortWidget.cloneTopCable");
      }
    require(custom == !protectedStack, "Only ordinary jacks may offer appended disconnect");
    require(clone, "Filtering must preserve Rack's clone command");
    APP->scene->removeChild(overlay);
    delete overlay;
  };
  checkMenu(b->getOutput(0), false);
  checkMenu(source, true);
  enum Gesture { ShiftDelete, Cancel, Drop, Fallback };
  for (auto gesture : {ShiftDelete, Cancel, Drop, Fallback}) {
    auto* top = wire(outside, 1);
    auto id = top->cable->id;
    // Consecutive private plugs on both sides of the public plug.
    raise(plugs, first->inputPlug);
    raise(plugs, second->inputPlug);
    raise(plugs, top->outputPlug);
    raise(plugs, first->outputPlug);
    raise(plugs, second->outputPlug);
    raise(plugs, lower->inputPlug);
    auto expectedPlugs = plugs, expectedCables = cables;
    if (gesture == Drop)
      raise(expectedPlugs, top->outputPlug);
    else {
      expectedPlugs.remove(top->inputPlug);
      expectedPlugs.remove(top->outputPlug);
      expectedCables.remove(top);
    }
    if (gesture == Fallback) {
      ui::Menu menu;
      menu.addChild(createMenuItem("Unknown command", "",
                                   [&] { source->deleteTopCableAction(); }));
      {
        ScopedVisiblePortCables scope(owner, source, true);
        protectPortMenu(&menu, owner, source, false, true);
      }
      require(menu.children.size() == 1,
              "Unknown protected commands must be removed");
      auto* item = dynamic_cast<VisiblePortDeleteItem*>(menu.children.front());
      require(item && !item->disabled && item->expected.get() == top,
              "Fallback must bind the public cable");
      widget::Widget::ActionEvent action;
      item->onAction(action);
    } else {
      widget::EventContext ctx;
      widget::Widget::ButtonEvent press;
      press.context = &ctx;
      press.action = GLFW_PRESS;
      press.button = GLFW_MOUSE_BUTTON_LEFT;
      press.mods = gesture == ShiftDelete ? GLFW_MOD_SHIFT : 0;
      face.onButton(press);
      if (gesture != ShiftDelete) {
        require(rack->getIncompleteCable() == top,
                "Drag must grab the top public output");
        if (gesture == Drop) {
          widget::Widget::DragDropEvent drop;
          drop.origin = source;
          drop.button = GLFW_MOUSE_BUTTON_LEFT;
          outside->getOutput(1)->onDragDrop(drop);
        }
        APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
      }
    }
    require(plugs == expectedPlugs && cables == expectedCables,
            "Gesture changed unrelated cable or plug order");
    require(rack->getCable(id) == (gesture == Drop ? top : nullptr),
            "Gesture affected the wrong cable");
    if (gesture == Drop) {
      require(top->outputPort == outside->getOutput(1),
              "Drop must retain the new endpoint");
      rack->removeCable(top);
      delete top;
    }
  }
  owner->editSubpatch();
  auto* session = static_cast<RackEditSession*>(owner->editSession.get());
  auto click = [&](widget::Widget* control) {
    widget::EventContext ctx;
    widget::Widget::ButtonEvent press;
    press.context = &ctx;
    press.action = GLFW_PRESS;
    press.button = GLFW_MOUSE_BUTTON_LEFT;
    press.mods = 0;
    press.pos =
        control->getAbsoluteOffset(control->box.size * .5f) - session->box.pos;
    session->onButton(press);
    require(press.isConsumed(), "Overlapping control click must be handled");
  };
  auto* back = a->getInput(2);
  auto* front = a->getInput(3);
  front->box = back->box;
  session->exposeMode = true;
  auto id = a->module->id;
  bool prior = owner->mappingExposed({id, 1, 3}),
       behind = owner->mappingExposed({id, 1, 2});
  click(front);
  require(owner->mappingExposed({id, 1, 3}) != prior &&
              owner->mappingExposed({id, 1, 2}) == behind,
          "Expose must use the front jack");
  auto* knob = a->getParam(5);
  knob->box = a->getParam(0)->box;
  front->box = knob->box;
  bool mapped = owner->mappingExposed({id, 0, 5});
  click(knob);
  require(owner->mappingExposed({id, 0, 5}) != mapped &&
              owner->mappingExposed({id, 1, 3}) != prior,
          "Front knob must win over the jack");
  session->exposeMode = false;
  session->randomLockMode = true;
  click(knob);
  require(owner->randomLocked(id, 5) && !owner->randomLocked(id, 0),
          "Lock must use the front knob");
  session->finish(true);
  rack->clear();
  APP->history->clear();
  std::puts(
      "Protected output gestures, fallback menu and overlapping controls "
      "passed");
}

template<class Add,class Require>
void testBeekInputRoutes(Add add,Require require) {
  auto* rack=APP->scene->rack;rack->clear();APP->history->clear();
  testBeekProtectedGestures(add,require);
  static_assert(beekapoo::Module::inputBase==6,"Saved exposed inputs start at port 6");
  static_assert(beekapoo::Module::ACTIONS_INPUT>=beekapoo::Module::inputBase+beekapoo::Module::routeCapacity,"Actions must not reuse saved exposed-input IDs");
  auto* model=plugin::getModel("computerscare","demo-gain");
  auto wire=[&](app::ModuleWidget* from,int out,app::ModuleWidget* to,int in) {
    auto* c=new engine::Cable;c->outputModule=from->module;c->outputId=out;c->inputModule=to->module;c->inputId=in;
    APP->engine->addCable(c);auto* cw=new app::CableWidget;cw->setCable(c);rack->addCable(cw);return c->id;
  };
  auto* a=add(model,Vec());auto* b=add(model,Vec(90,0));
  auto* s1=add(model,Vec(300,0));auto* s2=add(model,Vec(390,0));auto* s3=add(model,Vec(480,0));
  int64_t aId=a->module->id,bId=b->module->id,s1Id=s1->module->id,s2Id=s2->module->id;
  wire(a,0,b,0);auto c1=wire(s1,0,a,0),c2=wire(s2,0,a,0),c3=wire(s3,0,a,0);
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(600,0)));
  rack->deselectAll();rack->select(a,true);rack->select(b,true);owner->groupAction(true);owner->step();
  for(auto& p:owner->ports)if(p.input)routeBeekInput(owner,p);
  APP->engine->stepBlock(64);float expected=b->module->outputs[0].getVoltage();
  require(expected==3,"Three incoming native cables must sum before absorption");
  owner->expose(a,a->getInput(1));routeBeekInput(owner,owner->ports.back());
  int routedInput=-1;for(const auto& p:owner->ports)if(p.id==aId&&p.input&&p.portId==1)routedInput=6+p.route;
  for(int repeat=0;repeat<2;++repeat) {
    APP->engine->stepBlock(64);
    require(a->module->inputs[1].getChannels()==0,"An unpatched exposed input must leave the original input normalized");
    auto id=wire(s1,0,owner,routedInput);owner->step();APP->engine->stepBlock(64);
    require(a->module->inputs[1].getChannels()==4&&a->module->inputs[1].getVoltage(3)==4,"Real cables must deliver polyphonic audio after an unpatched interval");
    auto* cw=rack->getCable(id);rack->removeCable(cw);delete cw;
  }
  APP->scene->box.size=Vec(1400,900);APP->scene->step();
  owner->editSubpatch();APP->scene->step();owner->focusEditedMembers();APP->scene->step();owner->step();
  auto* originalInput=owner->find(aId)->getInput(0);
  auto originalCenter=[&](app::PortWidget* port){return port->getRelativeOffset(port->box.size*.5f,rack);};
  for(auto id:{c1,c2,c3})require((rack->getCable(id)->getInputPos()-originalCenter(originalInput)).norm()<.01f,"Edit must draw all incoming cables at the original module jack");
  require(APP->engine->getCable(c1)->inputModule==owner->module,"Edit presentation must retain the native input routing");
  APP->engine->stepBlock(64);require(owner->find(bId)->module->outputs[0].getVoltage()==expected,"Edit must preserve incoming signal and summing");
  {
    auto* session=static_cast<beekapoo::RackEditSession*>(owner->editSession.get());
    widget::EventContext context;widget::Widget::ButtonEvent press;press.context=&context;press.button=GLFW_MOUSE_BUTTON_LEFT;press.action=GLFW_PRESS;press.mods=0;
    // The fixture jacks are 14px apart and overlap. Click the unambiguous
    // upper half of input 0 for the exterior cable.
    Vec local=originalInput->box.size.mult(Vec(.5f,.25f));
    press.pos=originalInput->getAbsoluteOffset(local)-session->box.pos;
    auto& plugs=rack->getPlugContainer()->children;
    auto& cables=rack->getCableContainer()->children;
    auto expectedPlugs=plugs,expectedCables=cables;
    auto prepareStack=[&] {
      // A bridge immediately precedes the grabbed plug. An unrelated
      // sibling after it makes a fallback to the end observable.
      app::CableWidget* bridge=nullptr;
      for(auto* cw:rack->getCompleteCablesOnPort(originalInput))
        if(owner->inputBridge(cw->cable))bridge=cw;
      require(bridge,"Expected a private input bridge");
      auto* top=rack->getCable(c3);
      auto raise=[](std::list<widget::Widget*>& list,widget::Widget* child) {
        list.splice(list.end(),list,std::find(list.begin(),list.end(),child));
      };
      raise(plugs,bridge->inputPlug);
      raise(plugs,top->inputPlug);
      raise(plugs,rack->getCable(c1)->outputPlug);
      raise(cables,bridge);
      raise(cables,top);
      raise(cables,rack->getCable(c1));
      expectedPlugs=plugs;
      expectedCables=cables;
    };
    prepareStack();
    auto* grabbed=rack->getCable(c3)->inputPlug;
    expectedPlugs.remove(grabbed);
    expectedPlugs.push_back(grabbed);
    session->onButton(press);
    require(plugs==expectedPlugs && cables==expectedCables,"Drag must raise only the grabbed plug");
    require(rack->getIncompleteCables().size()==1,"Clicking the original input must start a native cable drag");
    require(!APP->engine->getCable(c3),"Clicking the original input must pick up its visible exterior cable, not the hidden bridge");
    widget::Widget::DragDropEvent drop;drop.origin=originalInput;drop.button=GLFW_MOUSE_BUTTON_LEFT;owner->find(aId)->getInput(1)->onDragDrop(drop);
    APP->event->setDraggedWidget(nullptr,GLFW_MOUSE_BUTTON_LEFT);owner->step();
    require(plugs==expectedPlugs && cables==expectedCables,"Drop must preserve the raised plug and all other positions");
    require(rack->getCable(c3)&&(rack->getCable(c3)->getInputPos()-originalCenter(owner->find(aId)->getInput(1))).norm()<.01f,"Moving an exterior cable in Edit must use the newly selected original jack");
    APP->history->undo();owner->step();
    require((rack->getCable(c3)->getInputPos()-originalCenter(originalInput)).norm()<.01f,"Undo must restore the original visible endpoint");
    {
      widget::EventContext ctx;
      auto overlap=press;
      overlap.context=&ctx;
      overlap.button=GLFW_MOUSE_BUTTON_RIGHT;
      auto* top=owner->find(aId)->getInput(1);
      overlap.pos=(originalInput->getAbsoluteOffset(originalInput->box.size*.5f)+top->getAbsoluteOffset(top->box.size*.5f))*.5f;
      APP->scene->onButton(overlap);
      require(ctx.target==top,"Overlapping jacks must use Rack's frontmost input");
      auto* overlay=dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
      require(overlay,"Overlapping input must have a menu");
      auto* menu=dynamic_cast<ui::Menu*>(overlay->children.front());
      auto* item=dynamic_cast<beekapoo::VisiblePortDeleteItem*>(*std::next(menu->children.begin()));
      require(item && item->disabled,"Bridge-only jack cannot delete a cable from the jack behind it");
      APP->scene->removeChild(overlay);
      delete overlay;
    }
    prepareStack();
    expectedPlugs.remove(rack->getCable(c3)->inputPlug);
    expectedPlugs.remove(rack->getCable(c3)->outputPlug);
    expectedCables.remove(rack->getCable(c3));
    widget::EventContext menuContext;press.context=&menuContext;press.button=GLFW_MOUSE_BUTTON_RIGHT;
    press.pos=originalInput->getAbsoluteOffset(local);
    APP->scene->onButton(press);
    require(menuContext.target==originalInput,"Rack must target the routed original input");
    beekapoo::VisiblePortDeleteItem* remove=nullptr;ui::MenuOverlay* overlay=nullptr;
    for(auto* child:APP->scene->children)if(auto* candidate=dynamic_cast<ui::MenuOverlay*>(child))for(auto* sub:candidate->children)if(auto* menu=dynamic_cast<ui::Menu*>(sub))for(auto* item:menu->children)if(auto* safe=dynamic_cast<beekapoo::VisiblePortDeleteItem*>(item)){remove=safe;overlay=candidate;}
    require(remove,"Original input must have a protected Rack delete action");
    for(auto* child:remove->parent->children)
      if(auto* item=dynamic_cast<ui::MenuItem*>(child))
        require(item->text!="Plugin disconnect","Routed Edit inputs must exclude appended disconnect");
    require(remove->expected.get()==rack->getCable(c3),"Delete action must retain the original top exterior cable");
    require(!remove->disabled,"Original input context menu must include the exterior cables");
    widget::Widget::ActionEvent action;remove->onAction(action);owner->step();
    require(plugs==expectedPlugs && cables==expectedCables,"Delete must preserve all surviving plug and cable positions");
    require(!APP->engine->getCable(c3),"Context-menu deletion must remove the exterior cable");
    APP->scene->removeChild(overlay);delete overlay;APP->history->undo();owner->step();
    APP->engine->stepBlock(64);require(owner->find(bId)->module->outputs[0].getVoltage()==expected,"Undo of context-menu deletion must restore the signal");
  }
  static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->finish(true);owner->step();
  require(rack->getCable(c1)->inputPort->module==owner->module,"Done must return the cable endpoint to the exposed input");
  rack->deselectAll();rack->select(s1,true);rack->select(s2,true);owner->addSelection();owner->step();
  require(owner->members.size()==4,"Both incoming modules must join the Subpatch");
  require(APP->engine->getCable(c1)->inputModule->id==aId && APP->engine->getCable(c2)->inputModule->id==aId,"Newly internal sources must route directly to their original destination");
  require(APP->engine->getCable(c3)->inputModule==owner->module,"The outside source must retain its exposed input");
  require(!rack->getCable(c1)->visible&&!rack->getCable(c2)->visible&&rack->getCable(c3)->visible,"Only the remaining exterior cable should be visible");
  APP->engine->stepBlock(64);require(b->module->outputs[0].getVoltage()==expected,"Absorption must preserve summed signal values");
  APP->history->undo();owner->step();
  require(owner->members.size()==2&&rack->getModule(s1Id)->visible&&rack->getModule(s2Id)->visible,"Undo absorption must release both incoming modules");
  APP->engine->stepBlock(64);require(owner->find(bId)->module->outputs[0].getVoltage()==expected,"Undo must preserve the sum");
  APP->history->redo();owner->step();
  // Adding the last outside source removes only the now-internal exposure.
  rack->deselectAll();rack->select(s3,true);owner->addSelection();owner->step();
  require(!owner->exposed(owner->find(aId)->getInput(0)),"Fully internalized input must disappear from the panel");
  // Native drag starting at an external Beek input and ending at its own
  // exposed output must produce a visible cable, not a hidden internal wire.
  owner->expose(owner->find(aId),owner->find(aId)->getInput(1));
  owner->expose(owner->find(bId),owner->find(bId)->getOutput(0));owner->step();
  beekapoo::PortFace *input=nullptr,*output=nullptr;
  for(const auto& p:owner->ports) {if(p.id==aId&&p.input&&p.portId==1)input=p.face;if(p.id==bId&&!p.input&&p.portId==0)output=p.face;}
  require(input&&output,"Self-patch endpoints must exist");
  widget::EventContext context;widget::Widget::ButtonEvent click;click.context=&context;click.button=GLFW_MOUSE_BUTTON_LEFT;click.action=GLFW_PRESS;click.mods=0;
  input->onButton(click);require(rack->getIncompleteCables().size()==1,"Input click must immediately start a visible cable");
  widget::Widget::DragDropEvent drop;drop.origin=input->source.get();drop.button=GLFW_MOUSE_BUTTON_LEFT;output->onDragDrop(drop);
  APP->event->setDraggedWidget(nullptr,GLFW_MOUSE_BUTTON_LEFT);owner->step();
  bool visible=false;for(auto* cw:rack->getCompleteCables())if(cw->inputPort==input->source.get()&&cw->outputPort==output->source.get())visible=cw->visible;
  require(visible,"A completed Beek output-to-input self-patch must remain visible on the main rack");
  auto* patch=APP->engine->toJson();rack->mergeJson(patch);
  int64_t ownerId=owner->module->id;rack->clear();APP->engine->fromJson(patch);rack->fromJson(patch);json_decref(patch);
  owner=static_cast<beekapoo::Beekapoo*>(rack->getModule(ownerId));owner->step();
  require(owner->members.size()==5,"Membership and input routes must survive native patch reload");
  auto* state=owner->getModule<beekapoo::Module>();
  int route=owner->ports.front().route;
  for(const auto& p:owner->ports)if(p.route>=0){route=p.route;break;}
  require(route>=0,"Reload fixture needs an routed input");
  state->inputs[6+route].channels=0;state->process({});
  require(state->outputs[route].getChannels()==0,"Unpatched route must not defeat normalization");
  state->inputs[6+route].channels=2;state->inputs[6+route].setVoltage(3,0);state->inputs[6+route].setVoltage(-4,1);state->process({});
  require(state->outputs[route].getChannels()==2&&state->outputs[route].getVoltage(0)==3&&state->outputs[route].getVoltage(1)==-4,"Connecting after an unpatched interval must immediately restore all signal channels");
  std::set<int64_t> beforeIds;for(const auto& member:owner->members)beforeIds.insert(member.id);
  auto* firstFace=owner->ports.front().face;
  engine::Module::ProcessArgs args{};
  for(int i=0;i<200;++i) {
    state->inputs[6].channels=1;state->inputs[6].setVoltage(i%2?10.f:-10.f);
    state->process(args);
    require(state->pendingActions.load()==0,"Audio on saved input 6 must never regenerate the patch");
    owner->step();
    require(owner->ports.front().face==firstFace,"Reloaded input activity must not rebuild the panel");
  }
  std::set<int64_t> afterIds;for(const auto& member:owner->members)afterIds.insert(member.id);
  require(beforeIds==afterIds,"Reload must preserve members while an old input receives audio");
  rack->clear();APP->history->clear();
  std::puts("Beek input routes, stacked-source absorption, Undo/Redo, native self-patching and patch reload passed");
}
