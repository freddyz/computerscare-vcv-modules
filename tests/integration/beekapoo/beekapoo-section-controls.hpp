#pragma once
template<class Add, class Require>
void testBeekParameterRerollFallback(Add add, Require require) {
  // Reduced Newgen1 case: the useful continuous controls are already exposed,
  // leaving Father & Son's momentary controls outside the preferred pool.
  using Key = std::pair<int64_t, int>;
  auto* rack = APP->scene->rack;
  rack->clear(); APP->history->clear();
  if (!plugin::getModel("computerscare", "computerscare-fatherandson"))
    pluginInstance->addModel(modelComputerscarePatchSequencer);
  auto* source = add(modelComputerscarePatchSequencer, Vec());
  auto* vco = add(plugin::getModel("Fundamental", "VCO"), Vec(600, 0));
  auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(900, 0)));
  rack->deselectAll(); rack->select(source, true); rack->select(vco, true); owner->collapse();
  owner->exposeParameter(vco->module->id, 2);
  for (int id : {41, 100, 28}) owner->exposeParameter(source->module->id, id);
  require(owner->sectionCandidates(false).parameters.size() == 1,
          "Only Father & Son's step count remains in the preferred pool");
  auto keys = [&] {
    std::set<Key> result;
    for (auto& p : owner->parameters) result.insert({p.id, p.paramId});
    return result;
  };
  require(owner->rerollExposedControls(0, source->module->id), "Reroll uses preferred controls first");
  require(keys().count({source->module->id, 0}), "Preferred step count must be chosen before button fallback");
  for (int id : {41, 100, 28}) if (!keys().count({source->module->id, id})) owner->exposeParameter(source->module->id, id);
  owner->randomLocks.insert({source->module->id, 41});
  owner->randomLocks.insert({source->module->id, 42});
  owner->saveGroup();
  require(owner->sectionCandidates(false).parameters.empty(), "Newgen1 exhausts preferred controls");
  std::vector<json_t*> snapshots{source->module->toJson(), vco->module->toJson()};
  auto verify = [&] {
    int i = 0;
    for (auto* w : {source, vco}) {
      auto* now = w->module->toJson();
      for (const char* key : {"params", "data", "bypass"}) {
        auto* a = json_object_get(snapshots[i], key); auto* b = json_object_get(now, key);
        require((!a && !b) || (a && b && json_equal(a, b)), "Fallback exposure must not change parameter values or private module state");
      }
      json_decref(now); ++i;
    }
  };
  auto before = keys();
  require(owner->rerollExposedControls(0, source->module->id), "Reroll must fall back when preferred controls are already exposed");
  auto after = keys(); verify();
  require(after != before && after.size() == before.size(), "Fallback reroll changes mappings and preserves their count");
  require(after.count({vco->module->id, 2}) && after.count({source->module->id, 41}) && !after.count({source->module->id, 42}), "Fallback respects member scope and exposed/hidden locks");
  APP->history->undo(); require(keys() == before, "Undo restores the original fallback mappings"); verify();
  APP->history->redo(); require(keys() == after, "Redo restores the same fallback choices"); verify();
  owner->randomLocks.insert({source->module->id, -1});
  int index = APP->history->actionIndex;
  require(!owner->rerollExposedControls(0, source->module->id) && APP->history->actionIndex == index, "A locked module cannot be rerolled through the fallback");
  owner->randomLocks.clear();
  for (auto* w : {source, vco}) for (auto* p : w->getParams()) if (!owner->exposed(p)) owner->exposeParameter(w->module->id, p->paramId);
  index = APP->history->actionIndex;
  require(!owner->rerollExposedControls(0) && APP->history->actionIndex == index, "Reroll with every control exposed is a no-op without history");
  verify();
  for (auto* snapshot : snapshots) json_decref(snapshot);
  rack->clear(); APP->history->clear();
  std::puts("Newgen1 parameter reroll: preferred exhaustion, momentary fallback, scope, locks, values and Undo/Redo passed");
}
template<class Add, class Require>
void testBeekSectionControls(const std::string& output, float scale, Add add, Require require) {
  testBeekParameterRerollFallback(add, require);
  using beekapoo::Module;
  using Key = std::pair<int64_t, int>;
  auto* rack = APP->scene->rack;
  auto* utility = plugin::getModel("Fundamental", "8vert");
  require(utility, "Section controls need Fundamental 8vert");
  rack->clear(); APP->history->clear();
  // Test section actions independently of Fundamental's curated eligibility
  // rules: unused 8vert channels no longer supply arbitrary reroll candidates.
  auto* fixture = plugin::getModel("computerscare", "demo-gain");
  require(fixture, "Section controls need the native gain fixture");
  auto* child = add(fixture, Vec());
  auto* other = add(fixture, Vec(90, 0));
  auto* locked = add(fixture, Vec(180, 0));
  auto* outside = add(fixture, Vec(1600, 0));
  auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(400, 0)));
  auto ownerId = owner->module->id;
  rack->deselectAll();
  for (auto* w : {child, other, locked}) rack->select(w, true);
  owner->collapse();
  std::map<Key, float> originalValues;
  for (auto* w : {child, other, locked})
    for (int i = 0; i < 8; ++i) {
      auto* q = w->module->getParamQuantity(i);
      q->setImmediateValue(.2f + i * .19f);
      originalValues[{w->module->id, i}] = q->getValue();
    }
  owner->exposeParameter(child->module->id, 0);
  owner->exposeParameter(child->module->id, 1);
  owner->exposeParameter(locked->module->id, 0);
  for (int i = 0; i < 3; ++i) {
    owner->expose(child, child->getInput(i));
    owner->expose(child, child->getOutput(i));
  }
  owner->expose(locked, locked->getInput(0));
  owner->expose(locked, locked->getOutput(0));
  bool sawBeside=false,sawStacked=false;
  for(float width:{90.f,180.f,360.f}) {
    owner->requestedWidth=width;owner->layoutControls();
    owner->updateSectionAddButtons(Vec(-1,-1));
    owner->updateSectionAddButtons(owner->inputFrame->box.getCenter());
    bool beside=std::abs(owner->inputFrame->box.pos.y-owner->outputFrame->box.pos.y)<1;
    auto* first=owner->sectionRemoveButtons[1];auto* last=owner->sectionAddButtons[1];
    if(beside) {
      sawBeside=true;
      require(first->box.pos.x==std::max(5.f,owner->inputFrame->box.pos.x+2.f),"Adjacent input actions anchor left");
    } else {
      sawStacked=true;
      require(last->box.getRight()>owner->box.size.x-8,"Stacked input actions anchor right");
    }
  }
  require(sawBeside&&sawStacked,"Alignment test covers both input layouts");
  owner->requestedWidth=180;owner->layoutControls();
  owner->randomLocks.insert({child->module->id, 0});
  owner->randomLocks.insert({other->module->id, 7}); // hidden locked parameter
  owner->randomLocks.insert({locked->module->id, -1});
  auto proxy = [&](int input) {
    for (auto& p : owner->ports)
      if (p.id == child->module->id && p.input && p.portId == input) return owner->findPort(p);
    return static_cast<app::PortWidget*>(nullptr);
  };
  auto connect = [&](app::PortWidget* out, app::PortWidget* in) {
    auto* c = new engine::Cable;
    c->outputModule = out->module; c->outputId = out->portId;
    c->inputModule = in->module; c->inputId = in->portId;
    APP->engine->addCable(c);
    auto* cw = new app::CableWidget; cw->setCable(c); rack->addCable(cw); return cw;
  };
  connect(outside->getOutput(0), proxy(0));
  connect(outside->getOutput(1), proxy(0)); // stacked input
  connect(child->getOutput(0), outside->getInput(0));
  auto* loopback = connect(child->getOutput(1), proxy(1));
  // Real panel gestures record this immediately in PortFace::patched.
  owner->panelCableIds.insert(loopback->cable->id);
  connect(child->getOutput(2), other->getInput(3)); // internal wire survives hiding
  owner->pack(); owner->step();
  for (auto& p : owner->ports)
    if (p.input) routeBeekInput(owner,p);
  owner->saveGroup();
  auto sets = [&] {
    std::array<std::set<Key>, 3> result;
    for (const auto& p : owner->parameters) result[0].insert({p.id, p.paramId});
    for (auto& p : owner->ports) result[p.input ? 1 : 2].insert({p.id, p.portId});
    return result;
  };
  auto wires = [&] {
    std::map<int64_t, std::string> result;
    for (auto* cw : rack->getCompleteCables()) if (!owner->inputBridge(cw->cable)) {
      auto* c = cw->cable;
      result[c->id] = std::to_string(c->outputModule->id) + ":" + std::to_string(c->outputId) + "/" + std::to_string(c->inputModule->id) + ":" + std::to_string(c->inputId);
    }
    return result;
  };
  std::string phase = "initial";
  auto savedWires = wires();
  auto verify = [&] {
    owner = dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(ownerId));
    if (!owner || wires() != savedWires) {
      std::fprintf(stderr, "Section cable mismatch during %s\n", phase.c_str());
      for (const auto& c : savedWires) std::fprintf(stderr, "before %lld %s\n", (long long)c.first, c.second.c_str());
      for (const auto& c : wires()) std::fprintf(stderr, "after  %lld %s\n", (long long)c.first, c.second.c_str());
      require(false, "Section controls must not alter native wiring, stacked cables or self-patches");
    }
    auto mapped = sets();
    for (int kind = 0; kind < 3; ++kind) {
      require(mapped[kind].count({locked->module->id, 0}), "Locked module controls stay exposed");
      require(mapped[kind].count({child->module->id, 0}), "Locked parameter and externally wired jacks stay exposed");
      if (kind) require(mapped[kind].count({child->module->id, 1}), "Self-patched jacks stay exposed");
    }
    require(!mapped[0].count({other->module->id, 7}), "Hidden locked parameter cannot be picked");
    for (auto* w : {child, other, locked})
      for (int i = 0; i < 8; ++i)
        require(std::abs(w->module->getParamQuantity(i)->getValue() - originalValues.at({w->module->id, i})) < .00001f, "Re-rolling exposure must not randomize parameter values");
  };
  for (int kind = 0; kind < 3; ++kind) {
    auto before = sets();
    phase = "dice " + std::to_string(kind);
    std::map<Key,Vec> protectedPositions;
    if(kind)for(auto& p:owner->ports)
      if(p.input==(kind==1)&&owner->sectionPortProtected(p))
        protectedPositions[{p.id,p.portId}]=p.face->box.getCenter();
    owner->sectionRerollButtons[kind]->action();
    if(kind)for(auto& p:owner->ports)
      if(p.input==(kind==1)&&owner->sectionPortProtected(p))
        require(protectedPositions.at({p.id,p.portId})==p.face->box.getCenter(),"Protected jack stays in the same slot");
    auto after = sets(); verify();
    require(after[kind] != before[kind] && after[kind].size() == before[kind].size(), "Dice must change the exposed choices while retaining their count");
    for (int otherKind = 0; otherKind < 3; ++otherKind)
      if (kind != otherKind) require(before[otherKind] == after[otherKind], "Dice must affect only its own section");
    phase = "undo dice " + std::to_string(kind); APP->history->undo(); owner->step(); verify(); require(sets() == before, "Undo dice restores the exact mappings");
    phase = "redo dice " + std::to_string(kind); APP->history->redo(); owner->step(); verify(); require(sets() == after, "Redo dice restores the same roll");
    phase = "minus " + std::to_string(kind); before = sets(); owner->sectionRemoveButtons[kind]->action(); after = sets(); verify();
    require(after[kind].size() + 1 == before[kind].size(), "Minus removes exactly one eligible control");
    for (int otherKind = 0; otherKind < 3; ++otherKind)
      if (kind != otherKind) require(before[otherKind] == after[otherKind], "Minus must affect only its own section");
    require(!owner->rerollExposedControls(kind), "Patched/locked-only section cannot be re-rolled");
    // Input minus can now fold the remaining self-patch (covered separately).
    if(kind!=1) require(!owner->removeExposedControl(kind), "Protected-only section must be a no-op");
    APP->history->undo(); owner->step(); verify(); require(sets() == before, "Undo minus restores mappings in one step");
  }
  rack->clear(); APP->history->clear();
  for (int example = 0; example < 4; ++example) {
    rack->clear(); APP->history->clear();
    owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec()));
    require(owner->generateDefaultPatch(3 + example), "Section preview requires a real generated patch");
    owner->getModule<Module>()->panelTheme.store(example % 2 ? 2 : 1);
    float widths[] = {45, 90, 180, 240}; owner->requestedWidth = widths[example];
    owner->layoutControls(); owner->step();
    int kind = example == 2 ? 1 : example % 3;
    auto* block = kind == 0 ? owner->frame : kind == 1 ? owner->inputFrame : owner->outputFrame;
    owner->updateSectionAddButtons(block->box.getCenter());
    std::array<beekapoo::ActionButton*, 3> buttons{{owner->sectionRemoveButtons[kind], owner->sectionRerollButtons[kind], owner->sectionAddButtons[kind]}};
    for (int i = 0; i < 3; ++i) {
      auto* b = buttons[i];
      require(b->visible && b->box.pos.x >= 0 && b->box.getRight() <= owner->box.size.x, "All three section buttons must fit even at the minimum width");
      if (i) require(buttons[i - 1]->box.getRight() <= b->box.pos.x, "Section action buttons must not overlap");
      owner->updateSectionAddButtons(b->box.getCenter());
      require(b->visible && buttons[0]->visible && buttons[2]->visible, "Hover must stay open across the action strip");
    }
    auto* parent = owner->parent; auto position = owner->box.pos;
    parent->removeChild(owner); owner->box.pos = Vec();
    capture(owner, output + string::f("/section-controls-%d.png", example + 1), scale, false);
    owner->box.pos = position; parent->addChild(owner);
    if (example == 0 && std::getenv("BEEKAPOO_SECTION_TOOLTIPS")) {
      bool previous = settings::tooltips; settings::tooltips = true;
      for (int i = 0; i < 3; ++i) {
        widget::Widget::EnterEvent enter; buttons[i]->onEnter(enter);
        auto* tip = buttons[i]->tooltip.get(); tip->step();
        auto* parent = tip->parent; parent->removeChild(tip); tip->box.pos = Vec();
        capture(tip, output + string::f("/section-tooltip-%d.png", i), scale, false);
        parent->addChild(tip); buttons[i]->clearTooltip();
      }
      settings::tooltips = previous;
    }
    owner->updateSectionAddButtons(Vec(-1, -1));
    for (auto* b : buttons) require(!b->visible, "Section actions must hide on leave");
    for(auto* handle:{owner->leftHandle,owner->rightHandle}) {
      owner->updateSectionAddButtons(block->box.getCenter());
      owner->updateSectionAddButtons(Vec(handle->box.getCenter().x,block->box.getCenter().y));
      for(auto* b:owner->sectionAddButtons) require(!b->visible,"Hovering a resize handle must hide section actions");
    }
    APP->event->setDraggedWidget(example % 2 ? owner->leftHandle : owner->rightHandle, GLFW_MOUSE_BUTTON_LEFT);
    owner->updateSectionAddButtons(block->box.getCenter());
    for (int section=0;section<3;++section)
      for (auto* b:{owner->sectionRemoveButtons[section],owner->sectionRerollButtons[section],owner->sectionAddButtons[section]})
        require(!b->visible,"Resizing must hide every section's actions even when the pointer crosses a section");
    parent->removeChild(owner); owner->box.pos=Vec();
    capture(owner,output+string::f("/resizing-sections-%d.png",example+1),scale,false);
    owner->box.pos=position;parent->addChild(owner);
    APP->event->setDraggedWidget(nullptr,GLFW_MOUSE_BUTTON_LEFT);
    owner->updateSectionAddButtons(Vec(-100,-100));
    for(auto* b:owner->sectionAddButtons)require(!b->visible,"Releasing the resize handle restores section hover behavior");
  }
  rack->clear(); APP->history->clear();
  std::vector<app::ModuleWidget*> sources;
  for(const char* slug:{"VCO","Delay","Random","8vert"})
    sources.push_back(add(plugin::getModel("Fundamental",slug),Vec(sources.size()*180,0)));
  owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(900,0)));
  rack->deselectAll();for(auto* w:sources)rack->select(w,true);owner->collapse();
  std::set<Key> all;
  std::map<int64_t,json_t*> snapshots;
  for(auto* w:sources) {
    for(auto* p:w->getParams()) {
      auto* q=p->getParamQuantity();if(!q||!q->isBounded()||q->getRange()<=0)continue;
      all.insert({w->module->id,p->paramId});
      auto* button=dynamic_cast<app::Switch*>(p);
      q->setImmediateValue(button&&button->momentary?q->getMaxValue():q->getMinValue()+q->getRange()*.37f);
    }
    snapshots[w->module->id]=w->module->toJson();
  }
  auto verifyValues=[&] {
    for(auto* w:sources) {
      auto* now=w->module->toJson();
      // Rack refreshes neighbour IDs during Undo; compare actual DSP state.
      for(const char* key:{"params","data","bypass"}) {
        auto* before=json_object_get(snapshots[w->module->id],key);
        auto* after=json_object_get(now,key);
        require((!before&&!after)||(before&&after&&json_equal(before,after)),"Adding parameter exposure must preserve values and private state, including momentary buttons");
      }
      json_decref(now);
    }
  };
  Key held{sources.front()->module->id,0};
  owner->randomLocks.insert(held);owner->randomLocks.insert({sources.back()->module->id,-1});
  auto exhaust=[&] {
    for(size_t i=0;i<=all.size();++i) {
      auto before=owner->parameters.size();
      if(!owner->addExposedControl(0))break;
      require(owner->parameters.size()==before+1,"Every parameter plus click adds one distinct mapping");verifyValues();
    }
  };
  exhaust();
  std::set<Key> expected=all;
  expected.erase(held);for(auto it=expected.begin();it!=expected.end();)if(it->first==sources.back()->module->id)it=expected.erase(it);else ++it;
  auto keys=[&] {std::set<Key> result;for(auto& p:owner->parameters)result.insert({p.id,p.paramId});return result;};
  require(keys()==expected,"Manual plus must exhaust all unlocked controls, beyond generator usefulness rules");
  owner->randomLocks.clear();exhaust();
  require(all.size()>16&&keys()==all,"Parameter exposure must continue beyond sixteen until every real control is exposed");
  auto index=APP->history->actionIndex;
  require(!owner->addExposedControl(0)&&APP->history->actionIndex==index,"Exhaustion adds neither duplicate mappings nor undo entries");
  APP->history->undo();require(owner->parameters.size()+1==all.size(),"Undo removes just the final mapping");verifyValues();
  APP->history->redo();require(keys()==all,"Redo restores the final mapping");verifyValues();
  owner->getModule<Module>()->panelTheme.store(2);owner->requestedWidth=240;owner->layoutControls();owner->step();
  auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
  capture(owner,output+"/all-parameters-exposed.png",scale,false);owner->box.pos=pos;parent->addChild(owner);
  for(auto& saved:snapshots)json_decref(saved.second);
  std::printf("Parameter plus: all %zu Fundamental controls, momentary buttons, locks, exhaustion, values and Undo/Redo passed\n",all.size());
  rack->clear(); APP->history->clear();
  std::puts("Section dice/minus: counts, choice changes, locks, native values, stacked/self-patched cables, Undo/Redo and compact hover strips passed");
}
