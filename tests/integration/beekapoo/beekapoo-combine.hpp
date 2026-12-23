#pragma once
template <class Add, class Require>
void testBeekCombine(Add add, Require require, plugin::Model* gainModel) {
  auto* rack = APP->scene->rack;
  for (int scenario = 0; scenario < 11; ++scenario) {
    bool absorb = scenario >= 3 && scenario <= 7;
    int variant = scenario > 4 ? 1 : absorb ? scenario - 2 : scenario;
    rack->clear(); APP->history->clear();
    auto make = [&](float x) {
      auto* a = add(gainModel, Vec(x,0));
      auto* b = add(gainModel, Vec(x+90,0));
      auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(x+240,0)));
      rack->deselectAll(); rack->select(a,true); rack->select(b,true); owner->collapse();
      owner->exposeParameter(a->module->id,3);
      owner->expose(a,a->getInput(0)); owner->expose(b,b->getOutput(0));
      owner->expose(a,a->getInput(1)); owner->expose(b,b->getOutput(1));
      for (auto& p:owner->ports) if(p.input) routeBeekInput(owner,p);
      using K = beekapoo::PanelKey;
      owner->customization.order.saved = {{a->module->id,K::Input,1},{a->module->id,K::Input,0}};
      owner->saveGroup(); return owner;
    };
    auto* first=make(0); auto firstId=first->module->id;
    auto* second=variant ? make(1200) : nullptr; auto secondId=second?second->module->id:-1;
    auto expectedOrder = first->customization.order.saved;
    if (second) for (auto key : second->customization.order.saved) expectedOrder.push_back(key);
    first->toggleRandomLock(first->members.front().id,0);
    if(second)second->toggleRandomLock(second->members.front().id,-1);
    auto expectedLocks=first->randomLocks;if(second)expectedLocks.insert(second->randomLocks.begin(),second->randomLocks.end());
    auto* ordinary=add(gainModel,Vec(2500,0)); auto ordinaryId=ordinary->module->id;
    auto* outside=add(gainModel,Vec(3000,0)); auto outsideId=outside->module->id;
    auto endpoint=[](beekapoo::Beekapoo* owner,bool input) {
      for(const auto& p:owner->ports) if(p.input==input)return owner->findPort(p);
      return static_cast<app::PortWidget*>(nullptr);
    };
    auto wire=[&](app::PortWidget* from,app::PortWidget* to) {
      auto* c=new engine::Cable;c->outputModule=from->module;c->outputId=from->portId;c->inputModule=to->module;c->inputId=to->portId;
      APP->engine->addCable(c);auto* cw=new app::CableWidget;cw->setCable(c);rack->addCable(cw);return c->id;
    };
    // Stacked exterior sources plus a loopback through the SAME exposed input.
    wire(outside->getOutput(0),endpoint(first,true));
    wire(ordinary->getOutput(0),endpoint(first,true));
    auto loop=wire(endpoint(first,false),endpoint(first,true));first->panelCableIds.insert(loop);
    wire(endpoint(first,false),outside->getInput(0));
    if(second) { wire(endpoint(first,false),endpoint(second,true)); wire(endpoint(second,false),endpoint(first,true)); }
    auto graph=[&] {
      std::map<int64_t,std::array<int64_t,4>> result;
      for(auto* cw:rack->getCompleteCables()) {
        auto* c=cw->cable;bool bridge=false;int64_t target=c->inputModule->id;int port=c->inputId;
        for(auto* w:rack->getModules()) if(auto* owner=dynamic_cast<beekapoo::Beekapoo*>(w)) {
          bridge|=owner->inputBridge(c);
          if(c->inputModule==owner->module) for(const auto& p:owner->ports)
            if(p.route>=0&&port==beekapoo::Module::inputBase+p.route) {target=p.id;port=p.portId;break;}
        }
        if(!bridge)result[c->id]={{c->outputModule->id,c->outputId,target,port}};
      }
      return result;
    };
    std::set<int64_t> expected;
    for(const auto& m:first->members)expected.insert(m.id);
    if(second)for(const auto& m:second->members)expected.insert(m.id);
    if(variant!=1)expected.insert(ordinaryId);
    std::set<std::pair<int64_t,int64_t>> expectedNeighbors;
    for(auto* owner:{first,second})if(owner)
      for(const auto& a:owner->members)for(const auto& b:owner->members)
        if(a.id!=b.id && a.position.y==b.position.y &&
            a.position.x+a.widget->box.size.x==b.position.x)
          expectedNeighbors.insert({a.id,b.id});
    auto before=graph();
    if(variant==2)first->editSubpatch();
    rack->deselectAll();rack->select(first,true);
    if(second)rack->select(second,true);
    if(variant!=1)rack->select(ordinary,true);
    if(variant==2)rack->select(rack->getModule(first->members.front().id),true);
    require(beekapoo::canCreateSelectedGroup(),"Selected Beeks and ordinary modules must be combinable");
    auto firstParam = first->parameters.front().id;
    auto secondParam = second ? second->parameters.front().id : -1;
    int option = scenario <= 4 ? 4 : (scenario == 5 || scenario == 8) ? 2 :
                 (scenario == 6 || scenario == 9) ? 3 : scenario == 7 ? 1 : 0;
    if (absorb) {
      require(first->canAddSelection() && second->canAddSelection(),"Both selected Beeks must offer absorbing the other");
      first->addSelectionButton->action();
    } else beekapoo::chooseMergeExposure(nullptr);
    if (second) {
      auto* overlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
      require(overlay && !overlay->children.empty(), "Merge must ask before modifying the patch");
      auto* menu = dynamic_cast<ui::Menu*>(overlay->children.front());
      std::vector<ui::MenuItem*> choices;
      for (auto* child : menu->children)
        if (auto* item = dynamic_cast<ui::MenuItem*>(child)) choices.push_back(item);
      require(choices.size()==5 && graph()==before,"Merge menu must offer random, none, both sources and all");
      auto* sourceItem = dynamic_cast<beekapoo::MergeSourceItem*>(choices[2]);
      require(sourceItem && sourceItem->source, "Expected a source choice");
      if (sourceItem->source.get() != first) {
        require(!absorb && sourceItem->source.get() == second, "Destination must come first");
        std::swap(choices[2], choices[3]);
      }
      APP->event->setHoveredWidget(choices[2]);
      choices[2]->step();
      require(first->mergeHighlighted, "Hover identifies the first source");
      APP->event->setHoveredWidget(nullptr);
      require(!first->mergeHighlighted, "Leaving a choice clears the highlight");
      choices[option]->doAction();
      APP->scene->removeChild(overlay);
      delete overlay;
    }
    beekapoo::Beekapoo* combined=nullptr;
    for(auto* w:rack->getSelected())if(auto* owner=dynamic_cast<beekapoo::Beekapoo*>(w))combined=owner;
    require(combined && (absorb ? combined->module->id==firstId : !rack->getModule(firstId)) && (!second||!rack->getModule(secondId)),"Combine must keep the chosen owner only when absorbing through its logo");
    auto combinedId=combined->module->id;
    for(int repeat=0;repeat<3;++repeat) {
      std::set<int64_t> actual;for(const auto& m:combined->members)actual.insert(m.id);
      std::set<std::pair<int64_t,int64_t>> actualNeighbors;
      for(const auto& a:combined->members)for(const auto& b:combined->members)if(a.id!=b.id) {
        require(!Rect(a.position,a.widget->box.size).intersects(Rect(b.position,b.widget->box.size)),"Combined members must not overlap");
        if(a.position.y==b.position.y && a.position.x+a.widget->box.size.x==b.position.x)
          actualNeighbors.insert({a.id,b.id});
      }
      require(actualNeighbors==expectedNeighbors,"Combining groups must preserve existing expander adjacency without creating new neighbors");
      if (secondId >= 0 && option != 0) {
        std::set<int64_t> params, inputs;
        int outputs = 0;
        for (auto& p : combined->parameters) params.insert(p.id);
        for (auto& p : combined->ports) if (p.portId == 1) {
          if (p.input) inputs.insert(p.id); else ++outputs;
        }
        std::set<int64_t> kept;
        if (option==2 || option==4) kept.insert(firstParam);
        if (option==3 || option==4) kept.insert(secondParam);
        require(params==kept && inputs==kept && outputs==int(kept.size()),
                "Merge choice must preserve exactly the chosen parameters and unpatched jacks");
      }
      const auto& order = combined->customization.order.saved;
      require(order.size()==expectedOrder.size(),"Merge keeps each source order once");
      for (size_t i=0;i<expectedOrder.size();i+=2) {
        auto it=std::find(order.begin(),order.end(),expectedOrder[i]);
        require(it!=order.end() && it+1!=order.end() && *(it+1)==expectedOrder[i+1],
                "Merging and redo preserve order within each member");
      }
      require(combined->randomLocks==expectedLocks,"Merges preserve sequence locks through Undo/Redo");
      require(actual==expected&&graph()==before,"Combine must preserve module IDs, stacked cables, cross-Beek cables, loopbacks and exterior wires");
      require(rack->getModule(outsideId)&&!combined->contains(outside->module),"Unselected modules must remain outside");
      APP->history->undo();
      require((absorb || !rack->getModule(combinedId))&&rack->getModule(firstId)&&(!second||rack->getModule(secondId))&&graph()==before,"One Undo must restore every original Beek and connection");
      APP->history->redo();combined=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(combinedId));
      require(combined,"Redo must restore combined owner");combined->step();
    }
  }
  rack->clear();APP->history->clear();
  std::puts("Combine Beeks: ordinary/Beek mixtures, stacked cables, loopbacks, inter-Beek wiring and repeated Undo/Redo passed");
}
