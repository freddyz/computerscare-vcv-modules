#pragma once
template<class Require> void checkBeekCablePresentation(Require require);
template<class Add,class Require>
void testBeekTouchedParameter(Add add,Require require) {
  auto* rack=APP->scene->rack;
  rack->clear();APP->history->clear();
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,RACK_OFFSET));
  beekapoo_patch::ExposureCounts counts{1,1,4};
  auto* root=beekapoo::generated::plan(6,&counts);
  require(root&&owner->importContents(root),"Touched-parameter fixture must generate");json_decref(root);
  auto* outside=add(plugin::getModel("Fundamental","VCO"),RACK_OFFSET+Vec(1800,0));
  auto outsideParams=outside->getParams();
  require(!outsideParams.empty(),"Outside fixture must have a native parameter widget");
  auto touch=[&](app::ParamWidget* param) {
    require(param,"Touched parameter must exist");
    widget::EventContext context;widget::Widget::ButtonEvent e;
    e.context=&context;e.action=GLFW_PRESS;e.button=GLFW_MOUSE_BUTTON_LEFT;e.mods=0;
    param->app::ParamWidget::onButton(e);
    require(rack->touchedParam==param,"Native click must record the touched widget");
  };
  auto exposed=[&] { return owner->parameters.front().knob; };
  auto inner=[&]() -> app::ParamWidget* {
    // Exposed parameters can include quantities with no native panel widget.
    for(const auto& member:owner->members) {
      auto params=owner->find(member.id)->getParams();
      if(!params.empty())return params.front();
    }
    return nullptr;
  };
  // Removing only an exposed control must release Rack's pointer immediately,
  // before any wrapper or unrelated module is removed later in the event.
  auto removed=owner->parameters.front();touch(exposed());
  owner->toggleParameter(exposed());
  require(!rack->touchedParam,"Removing a touched exposed parameter must clear Rack's pointer");
  owner->exposeParameter(removed.id,removed.paramId);
  auto* original=inner();
  touch(original);owner->editSubpatch();
  require(rack->touchedParam==original,"Unwrapping a surviving module must retain its touched parameter");
  static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->finish(true);
  require(rack->touchedParam==original,"Packing a surviving module must retain its touched parameter");
  for(bool editing:{false,true}) {
    if(editing)owner->editSubpatch();
    for(int i=0;i<36;++i) {
      auto* selected=i%3==0?exposed():i%3==1?inner():outsideParams.front();
      touch(selected);
      auto position=owner->box.pos;
      auto* scroll=APP->scene->rackScroll;
      auto offset=scroll->getGridOffset();auto zoom=scroll->getZoom();
      require(owner->regeneratePatch(),"Repeated regeneration after touching parameters must succeed");
      require(rack->touchedParam==(i%3==2?selected:nullptr),"Regeneration must clear deleted targets and preserve unrelated ones");
      require(bool(owner->editSession)==editing&&owner->box.pos==position&&
                  scroll->getGridOffset()==offset&&scroll->getZoom()==zoom,
              "Regeneration must retain edit state, panel position and camera");
      owner->step();
      if(i%6==0) {
        touch(exposed());APP->history->undo();owner->step();
        require(!rack->touchedParam,"Undo must release the replaced exposed widget");
        touch(exposed());APP->history->redo();owner->step();
        require(!rack->touchedParam,"Redo must release the replaced exposed widget");
      }
    }
  }
  rack->clear();APP->history->clear();
  // Scene teardown can delete the rack before the browser's preview controls.
  auto* temporary=new app::RackWidget;
  APP->scene->rack=temporary;
  auto* preview=new beekapoo::MappedParam<beekapoo::ParametricKnob>;
  APP->scene->rack=rack;
  temporary->touchedParam=preview;
  delete temporary;
  require(!preview->touchRack,"Preview's rack reference must expire during teardown");
  delete preview;
  std::puts("Touched parameters: unexpose, wrapping, 72 normal/Edit regenerations, unrelated targets and Undo/Redo passed");
}
template<class Add, class Require>
void testBeekDeferredRegeneration(Add add, Require require) {
  using Module = beekapoo::Module;
  auto* rack = APP->scene->rack;
  for (bool port : {false, true}) for (bool drag : {false, true}) {
    rack->clear(); APP->history->clear();
    auto* host = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, RACK_OFFSET));
    auto* vco = add(plugin::getModel("Fundamental", "VCO"), RACK_OFFSET + Vec(900, 0));
    rack->deselectAll(); rack->select(vco, true);
    host->groupAction(true);
    host->exposeParameter(vco->module->id, 0);
    host->expose(vco, vco->getOutput(0));
    host->step();
    auto* m = host->getModule<Module>();
    auto& in = m->inputs[Module::ACTIONS_INPUT];
    in.channels = Module::NEW_PATCH_CHANNEL + 1;
    engine::Module::ProcessArgs args{48000, 1.f / 48000, 0};
    in.setVoltage(0, Module::NEW_PATCH_CHANNEL); m->process(args);
    widget::Widget* target = host->parameters.front().knob;
    if (port) target = host->ports.front().face;
    WeakPtr<widget::Widget> live = target;
    ui::MenuOverlay* menu = nullptr;
    if (drag && !port) {
      APP->event->setDraggedWidget(target, GLFW_MOUSE_BUTTON_LEFT);
    } else {
      widget::EventContext context; widget::Widget::ButtonEvent e;
      e.context = &context; e.action = GLFW_PRESS; e.mods = 0;
      e.button = drag ? GLFW_MOUSE_BUTTON_LEFT : GLFW_MOUSE_BUTTON_RIGHT;
      e.pos = target->box.size * .5f;
      target->onButton(e);
      if (!drag) {
        menu = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
        require(menu, "Right click must open a native parameter or jack menu");
      } else require(!rack->getIncompleteCables().empty(), "Jack must start a cable drag");
    }
    if (drag) require(APP->event->getDraggedWidget(), "Native drag must be active");
    in.setVoltage(10, Module::NEW_PATCH_CHANNEL); m->process(args);
    in.setVoltage(0, Module::NEW_PATCH_CHANNEL); m->process(args);
    for (int frame = 0; frame < 3; ++frame) {
      host->step();
      require(live && (m->pendingActions.load() & Module::RegenerateAction),
              "CV regeneration must wait for the menu or drag to finish");
      if (menu) menu->step();
    }
    if (menu) { APP->scene->removeChild(menu); delete menu; }
    else APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
    int before = APP->history->actionIndex;
    host->step(); host->step();
    require(!live && !m->pendingActions.load() && APP->history->actionIndex == before + 1,
            "Deferred regeneration must run exactly once after release");
  }
  std::puts("CV regeneration deferred through parameter and cable menus and drags passed");
}

template<class Add,class Require>
void testBeekRegenerate(Add add,Require require) {
  auto* scroll = APP->scene->rackScroll;
  APP->scene->box.size = Vec(1200, 740);
  scroll->box = Rect(Vec(0, 30), Vec(1200, 710));
  scroll->setZoom(1.f);
  scroll->setGridOffset(Vec());
  testBeekDeferredRegeneration(add, require);
  testBeekTouchedParameter(add,require);
  auto* rack=APP->scene->rack;
  using Counts=beekapoo_patch::ExposureCounts;
  for(Counts wanted:{Counts{0,0,0},{1,1,1},{3,1,4},{5,4,10},{3,0,5}}) {
    rack->clear();APP->history->clear();
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec()));
    auto* m=owner->getModule<beekapoo::Module>();
    auto* root=beekapoo::generated::plan(0,&wanted);require(root,"Exact generation must find enough useful controls");
    require(owner->importContents(root),"Exact generation must import");json_decref(root);
    owner->resetNameTopology();
    auto counts=[&] {
      Counts result{0,0,int(owner->parameters.size())};
      for(const auto& p:owner->ports)++(p.input?result.inputs:result.outputs);
      return result;
    };
    auto verify=[&] {auto c=counts();require(c.inputs==wanted.inputs&&c.outputs==wanted.outputs&&c.parameters==wanted.parameters,"Double dice must preserve exact exposed counts, including zero");};
    auto* source=add(plugin::getModel("Fundamental","LFO"),Vec(4000,0));
    auto* sink=add(plugin::getModel("Fundamental","8vert"),Vec(4300,0));
    auto wire=[&](app::PortWidget* from,app::PortWidget* to) {
      auto* c=new engine::Cable;c->outputModule=from->module;c->outputId=from->portId;c->inputModule=to->module;c->inputId=to->portId;
      APP->engine->addCable(c);auto* cw=new app::CableWidget;cw->setCable(c);rack->addCable(cw);return cw;
    };
    std::vector<std::tuple<int,int,std::string>> selfWires;
    auto slot=[&](int index,bool input) -> app::PortWidget* {
      for(const auto& p:owner->ports)if(p.input==input && index--==0)return owner->findPort(p);
      return nullptr;
    };
    auto selfWire=[&](int out,int in) {
      auto* cw=wire(slot(out,false),slot(in,true));
      cw->color=nvgRGB(80+int(selfWires.size())*20,110,180);
      selfWires.push_back({out,in,color::toHexString(cw->color)});
    };
    if(wanted.inputs&&wanted.outputs) {
      selfWire(0,0);selfWire(0,0);
      selfWire(wanted.outputs-1,wanted.inputs-1);
    }
    int next=0;
    for(const auto& p:owner->ports)if(p.input){wire(source->getOutput(0),owner->findPort(p));wire(source->getOutput(0),owner->findPort(p));}
      else wire(owner->findPort(p),sink->getInput(next++));
    owner->step();owner->refreshGeneratedName();auto name=m->getPatchName();
    // Exterior patches and panel geometry must not rename a generated title.
    for(int i=0;i<20;++i)owner->step();
    require(m->getPatchName()==name,"Exterior cables must not rename the patch");
    auto exterior=[&] {
      int ins=0,outs=0;
      for(auto* cw:rack->getCompleteCables()) {
        ins+=cw->cable->outputModule==source->module && (cw->cable->inputModule==m || owner->contains(cw->cable->inputModule));
        outs+=cw->cable->inputModule==sink->module && owner->contains(cw->cable->outputModule);
      }
      require(ins==wanted.inputs*2&&outs==wanted.outputs,"Regeneration must retain every exterior cable, including stacked inputs");
      auto expected=selfWires;
      std::vector<std::tuple<int,int,std::string>> found;
      for(auto* cw:rack->getCompleteCables())
        if(owner->cableRole(cw->cable)==beekapoo::Beekapoo::CableRole::Panel)
          for(int out=0;out<wanted.outputs;++out)for(int in=0;in<wanted.inputs;++in)
            if(cw->outputPort==slot(out,false)&&cw->inputPort==slot(in,true)) {
              require(cw->visible,"Regenerated self-patch must remain visible");
              found.push_back({out,in,color::toHexString(cw->color)});
            }
      std::sort(expected.begin(),expected.end());std::sort(found.begin(),found.end());
      if(found!=expected) {
        std::fprintf(stderr,"Regeneration self-patch mismatch: %d inputs, %d outputs, %d params\n",wanted.inputs,wanted.outputs,wanted.parameters);
        for(const auto& item:expected)std::fprintf(stderr,"  expected %d -> %d %s\n",std::get<0>(item),std::get<1>(item),std::get<2>(item).c_str());
        for(const auto& item:found)std::fprintf(stderr,"  found %d -> %d %s\n",std::get<0>(item),std::get<1>(item),std::get<2>(item).c_str());
      }
      require(found==expected,"Regeneration must preserve both panel slot indices, colors and duplicate self-patch stacks");
      checkBeekCablePresentation(require);
    };
    verify();exterior();
    for(int i=0;i<3;++i) {
      owner->arrangeByModule = i != 0;
      owner->groupPortsByModule = i == 2;
      owner->layoutControls();
      owner->saveGroup();
      auto verifyArrangement = [&] {
        require(owner->arrangeByModule == (i != 0) &&
                    owner->groupPortsByModule == (i == 2),
                "New Patch and its history must preserve the panel arrangement");
      };
      name=m->getPatchName();
      if(i==0&&wanted.inputs&&wanted.outputs)selfWire(0,wanted.inputs-1);
      auto* scroll = APP->scene->rackScroll;
      scroll->setZoom(.8f);
      scroll->setGridOffset((owner->box.pos - RACK_OFFSET - Vec(30, 30)) / RACK_GRID_SIZE);
      scroll->step();
      const Vec panelBefore = owner->box.pos, offsetBefore = scroll->getGridOffset();
      const Rect boundsBefore = rack->getModuleContainer()->getChildrenBoundingBox();
      auto stableView = [&] {
        auto boundsAfter = rack->getModuleContainer()->getChildrenBoundingBox();
        require(owner->box.pos == panelBefore && scroll->getGridOffset() == offsetBefore &&
                    scroll->getZoom() == .8f && boundsAfter.pos == boundsBefore.pos &&
                    boundsAfter.size == boundsBefore.size,
                "Regeneration must preserve the normal Rack panel, camera and scrollbar bounds");
      };
      require(owner->regeneratePatch(),"Double dice regeneration must succeed");
      stableView();
      for (int frame = 0; frame < 4; ++frame) { owner->step(); scroll->step(); stableView(); }
      verify();exterior();
      verifyArrangement();
      auto after=m->getPatchName();require(after!=name,"Generated names must change on regeneration");
      APP->history->undo();for(int tick=0;tick<20;++tick)owner->step();verify();exterior();require(m->getPatchName()==name,"Undo must restore the previous generated title");
      verifyArrangement();
      APP->history->redo();for(int tick=0;tick<20;++tick)owner->step();verify();exterior();require(m->getPatchName()==after,"Redo must restore the replacement title");
      verifyArrangement();
    }
    {
      auto savedName=m->getPatchName();
      auto ownerId=owner->module->id,sourceId=source->module->id,sinkId=sink->module->id;
      auto* saved=APP->engine->toJson();rack->mergeJson(saved);rack->clear();APP->history->clear();
      APP->engine->fromJson(saved);rack->fromJson(saved);json_decref(saved);
      owner=static_cast<beekapoo::Beekapoo*>(rack->getModule(ownerId));m=owner->getModule<beekapoo::Module>();
      source=rack->getModule(sourceId);sink=rack->getModule(sinkId);
      for(int i=0;i<3;++i)owner->step();verify();exterior();
      require(m->getPatchName()==savedName,"Reload must retain the topology-derived name");
    }
    name=m->getPatchName();owner->refreshGeneratedName();
    require(owner->growPatch(),"Grow must find an unlocked connection");
    owner->refreshGeneratedName();
    require(m->getPatchName()==beekapoo::generated::topologyName(owner->appearance),"Grow must derive the title from topology, including when only exposing another control");
    APP->history->undo();for(int tick=0;tick<20;++tick)owner->step();require(m->getPatchName()==name,"Grow Undo must restore the name");
    // A real internal cable edit also changes a generated name; resizing,
    // exposure and parameter edits do not.
    owner->editSubpatch();
    owner->refreshGeneratedName();name=m->getPatchName();
    app::CableWidget* internal=nullptr;
    for(auto* cw:rack->getCompleteCables())if(owner->cableRole(cw->cable)==beekapoo::Beekapoo::CableRole::Internal){internal=cw;break;}
    require(internal,"Generated patches need internal wiring");
    auto* from=internal->outputPort;auto* to=internal->inputPort;
    rack->removeCable(internal);delete internal;
    for(int tick=0;tick<20;++tick)owner->step();
    require(m->getPatchName()!=name,"Manual internal wiring changes must refresh generated names");
    auto without=m->getPatchName();
    for(int cycle=0;cycle<3;++cycle) {
      auto* restored=wire(from,to);
      for(int tick=0;tick<20;++tick)owner->step();
      require(m->getPatchName()==name,"Repatching the same connection with a new cable ID must restore the exact generated name");
      rack->removeCable(restored);delete restored;
      for(int tick=0;tick<20;++tick)owner->step();
      require(m->getPatchName()==without,"Removing the connection again must restore the same disconnected name");
    }
    wire(from,to);for(int tick=0;tick<20;++tick)owner->step();
    static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->finish(true);
    owner->step();require(m->getPatchName()==name,"Closing Edit must retain the topology-derived name");
    name=m->getPatchName();owner->requestedWidth+=15;owner->layoutControls();owner->parameterAction(0,false);
    for(int tick=0;tick<20;++tick)owner->step();
    require(m->getPatchName()==name,"Resizing and changing knob values must keep the name");
    owner->rename("Keep this name");
    require(owner->regeneratePatch(),"Custom names must not prevent regeneration");verify();
    owner->growPatch();owner->step();require(m->getPatchName()=="Keep this name","A custom name must survive Grow and regeneration");
    owner->randomLocks.insert({owner->members.front().id,-1});
    auto old=counts();owner->regeneratePatch();auto now=counts();
    require(old.inputs==now.inputs&&old.outputs==now.outputs&&old.parameters==now.parameters,"Locked generation must not add or remove exposed controls");
  }
  rack->clear();APP->history->clear();
  std::puts("Beek regeneration: exact exposure counts, exterior/self-patch stacks, immediate patching, slot/color preservation, reload, names, locks and Undo/Redo passed");
}
