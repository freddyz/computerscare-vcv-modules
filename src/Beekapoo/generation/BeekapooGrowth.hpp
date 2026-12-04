#pragma once
// Grow in place: existing module/parameter IDs and external cables survive.
// Each mutation uses native Rack history, followed by the membership change.
bool Beekapoo::growPatch(history::ComplexAction* parent) {
  if (!module || members.empty()) return false;
  ScopedSubviewRack mainScope(homeRack);
  struct Destination {
    app::ModuleWidget* module;
    int input;
  };
  std::vector<Destination> free;
  std::vector<app::CableWidget*> insertions;
  std::vector<app::PortWidget*> sources;

  for (const auto& member : members) {
    if (randomLocked(member.id, -1)) continue;
    auto* w = find(member.id);
    if (!w) continue;
    const auto& spec = generated::specFor(w->model, w->module, true);
    {
      auto inputConnected = [&](int id) {
        auto* p = w->getInput(id);
        return p && !homeRack->getCompleteCablesOnPort(p).empty();
      };
      auto outputUsed = [&](int id) {
        auto* p = w->getOutput(id);
        return p &&
               (exposed(p) || !homeRack->getCompleteCablesOnPort(p).empty());
      };
      for (const auto& in : spec.modulationInputs) {
        auto* port = w->getInput(in.id);
        if (!port || exposed(port) || inputConnected(in.id)) continue;
        if (beekapoo_patch::portUseful(spec, in, inputConnected, outputUsed))
          free.push_back({w, in.id});
      }
      for (const auto& out : spec.outputs) {
        auto* port = w->getOutput(out.port);
        if (!port) continue;
        bool ready = true;
        // Use a preferred main output before adding secondary taps.
        for (const auto& preferred : spec.outputs)
          if (preferred.priority > out.priority && !outputUsed(preferred.port))
            ready = false;
        for (const auto& req : out.requirements) {
          bool met = false;
          for (int id : req.anyOf)
            if (auto* p = w->getInput(id))
              met |= !homeRack->getCompleteCablesOnPort(p).empty();
          ready &= met;
        }
        if (ready) {
          sources.push_back(port);
        }
      }
    }
  }
  for (auto* cw : homeRack->getCompleteCables())
    if (!inputBridge(cw->cable) && contains(cw->cable->inputModule) &&
        contains(cw->cable->outputModule) &&
        !randomLocked(cw->cable->inputModule->id, -1) &&
        !randomLocked(cw->cable->outputModule->id, -1))
      insertions.push_back(cw);
  std::vector<std::pair<app::PortWidget*, Destination>> candidates;
  for (auto* from : sources)
    for (const auto& to : free)
      if (from->module != to.module->module) candidates.push_back({from, to});
  unsigned choice = random::u32() % 100;
  // A cable-only growth needs no new model inspection at all.
  const bool cableOnly = !candidates.empty() && choice < 65;
  std::unique_ptr<generated::Catalog> inspected;
  if (!cableOnly)
    inspected.reset(new generated::Catalog(
        getModule<Module>()->getGenerationSet(), true, 12));
  const std::vector<beekapoo_patch::Spec> emptySpecs;
  const auto& additions = inspected ? inspected->specs : emptySpecs;
  struct Addition {
    int type;
    beekapoo_patch::Output output;
    std::vector<int> inputs;
  };
  std::vector<Addition> processors, generators;
  for (int i = 0; i < int(additions.size()); ++i) {
    const auto& spec = additions[i];
    int priority = 0;
    for (const auto& out : spec.outputs)
      priority = std::max(priority, out.priority);
    for (const auto& out : spec.outputs) {
      if (out.priority < priority) continue;
      std::vector<int> needed;
      bool ready = beekapoo_patch::requiredInputs(
          spec, out, [](int n) { return int(random::u32() % unsigned(n)); },
          needed);
      if (ready && !needed.empty() && !insertions.empty())
        processors.push_back({i, out, needed});
      if (ready && (needed.empty() || !sources.empty()) && !free.empty())
        generators.push_back({i, out, needed});
    }
  }
  bool canAdd = !processors.empty() || !generators.empty();
  if (candidates.empty() && !canAdd) {
    status = "No unlocked connections available to grow";
    return false;
  }
  auto* state = beginAction("grow Subpatch");
  auto* batch = new TopologyHistory(module->id);
  batch->name = "grow Subpatch";
  auto wire = [&](app::PortWidget* from, app::PortWidget* to) {
    auto* c = new engine::Cable;
    c->outputModule = from->module;
    c->outputId = from->portId;
    c->inputModule = to->module;
    c->inputId = to->portId;
    APP->engine->addCable(c);
    auto* cw = new app::CableWidget;
    cw->setCable(c);
    cw->color = patchCableColor(appearance, random::u32());
    homeRack->addCable(cw);
    internalCableIds.insert(c->id);
    knownCableIds.insert(c->id);
    auto* action = new history::CableAdd;
    action->setCable(cw);
    batch->push(action);
  };
  app::ModuleWidget* addedWidget = nullptr;
  if (!candidates.empty() && (choice < 65 || !canAdd)) {
    const auto& c = candidates[random::u32() % candidates.size()];
    wire(c.first, c.second.module->getInput(c.second.input));
  } else {
    bool processor =
        !processors.empty() && (generators.empty() || random::uniform() < .75f);
    auto& choices = processor ? processors : generators;
    size_t selected = random::u32() % choices.size();
    if (processor && random::uniform() < .7f)
      for (size_t i = 0; i < choices.size(); ++i) {
        auto* candidate = inspected->models[choices[i].type];
        if (candidate->plugin->slug == "Fundamental" &&
            candidate->slug == "VCA-1") {
          selected = i;
          break;
        }
      }
    const auto& addition = choices[selected];
    auto* model = inspected->models[addition.type];
    const auto& spec = additions[addition.type];
    auto* m = model->createModule();
    for (const auto& r : spec.initial)
      if (auto* q = m->getParamQuantity(r.param))
        q->setImmediateValue(clamp(r.sample(random::uniform()),
                                   q->getMinValue(), q->getMaxValue()));
    bool vca = model->plugin->slug == "Fundamental" && model->slug == "VCA-1";
    if (vca) m->params[0].setValue(.25f + random::uniform() * .6f);
    APP->engine->addModule(m);
    auto* w = model->createModuleWidget(m);
    addedWidget = w;
    w->box.pos = parkingPosition();
    homeRack->addModule(w);
    Vec pos(-INFINITY, 0);
    for (const auto& member : members)
      if (auto* other = find(member.id)) {
        float right = member.position.x + other->box.size.x;
        if (right > pos.x) pos = Vec(right, member.position.y);
      }
    if (expanded) {
      homeRack->setModulePosNearest(w, pos);
      pos = w->box.pos;
    }
    auto* add = new history::ModuleAdd;
    add->setModule(w);
    batch->push(add);
    members.push_back({m->id, pos, w, nullptr});
    if (processor) {
      auto* old = insertions[random::u32() % insertions.size()];
      auto* from = old->outputPort;
      auto* to = old->inputPort;
      auto* remove = new history::CableRemove;
      remove->setCable(old);
      batch->push(remove);
      homeRack->removeCable(old);
      delete old;
      for (int input : addition.inputs) wire(from, w->getInput(input));
      wire(w->getOutput(addition.output.port), to);
      if (vca && !sources.empty())
        wire(sources[random::u32() % sources.size()], w->getInput(0));
    } else {
      for (int input : addition.inputs)
        wire(sources[random::u32() % sources.size()], w->getInput(input));
      const auto& to = free[random::u32() % free.size()];
      wire(w->getOutput(addition.output.port), to.module->getInput(to.input));
    }
  }
  if (!editSession) compactMembers();
  if (!expanded) pack();
  layoutControls();
  if (editSession && addedWidget) {
    revealEditedModule(addedWidget);
    state->revealOnRedo = addedWidget->module->id;
  }
  saveGroup();
  refreshGeneratedName();
  state->newModuleJ = toJson();
  state->after.capture();
  batch->push(state);
  if (parent)
    parent->push(batch);
  else
    APP->history->push(batch);
  status = "Subpatch grown";
  return true;
}
