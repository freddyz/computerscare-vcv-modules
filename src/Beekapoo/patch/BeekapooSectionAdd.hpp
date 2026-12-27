#pragma once
// Section actions change exposed controls. Input minus can also fold a
// self-patch inside, preserving the native stack.
void Beekapoo::updateSectionAddButtons(Vec mouse) {
  auto* dragged = APP->event->getDraggedWidget();
  bool resizing = dragged && (dragged == leftHandle || dragged == rightHandle);
  bool onHandle = (leftHandle && leftHandle->box.contains(mouse)) ||
                  (rightHandle && rightHandle->box.contains(mouse));
  std::array<phlooper::WarpedBlock*, 3> blocks{
      {frame, inputFrame, outputFrame}};
  std::array<Rect, 3> areas{{frame->box, inputFrame->box, outputFrame->box}};
  bool grouped = !groupedSections[0].empty();
  auto groupedKind = [&](int kind) {
    return grouped && (kind == 0 || groupPortsByModule);
  };
  int active = -1;
  if (!arranging && !resizing && !onHandle && !frontLockMode &&
      !exposureLocked()) {
    if (hoveredSection >= 0) {
      auto* first = sectionRemoveButtons[hoveredSection];
      auto* last = sectionAddButtons[hoveredSection];
      Rect bar(first->box.pos, last->box.getBottomRight() - first->box.pos);
      // A jack's controls sit above the parameter area. Keep the strip
      // reachable along the side of its block without switching sections.
      bool approachingPortStrip =
          hoveredSection > 0 && groupedKind(hoveredSection) &&
          hoveredGroupRegion.contains(mouse) &&
          (hoveredSection == 1
               ? mouse.x <= hoveredGroupRegion.pos.x + 8.f
               : mouse.x >= hoveredGroupRegion.getRight() - 8.f);
      if (first->visible && (bar.contains(mouse) || approachingPortStrip)) {
        if (groupedKind(hoveredSection) && hoveredGroupRegion.size.x > 0) {
          active = hoveredSection;
          areas[active] = hoveredGroupRegion;
        } else if (!groupedKind(hoveredSection) &&
                   blocks[hoveredSection]->visible)
          active = hoveredSection;
      }
    }
    for (int kind = 0; kind < 3 && active < 0; ++kind) {
      if (groupedKind(kind)) {
        for (const auto& section : groupedSections[kind])
          if (section.hit.contains(mouse)) {
            active = kind;
            hoveredGroupRegion = areas[kind] = section.block;
            hoveredGroupMember = section.memberId;
            break;
          }
      } else if (blocks[kind]->visible && areas[kind].contains(mouse))
        active = kind;
    }
  }
  for (int kind = 0; kind < 3; ++kind) {
    Rect area = areas[kind];
    bool inGroup = groupedKind(kind) && kind == active;
    float size = inGroup ? std::min(16.f, (area.size.x - 6.f) / 3.f)
                         : std::min(16.f, (box.size.x - 12.f) / 3.f);
    float right =
        inGroup ? area.getRight() - 2.f
                : std::min(box.size.x - 5.f, area.getRight() + size * .3f);
    Vec origin(std::max(5.f, right - size * 3 - 2), area.pos.y - size * .4f);
    // Only adjacent input/output blocks anchor inputs to the left.
    bool beside = inputFrame->visible && outputFrame->visible &&
                  std::abs(inputFrame->box.pos.y - outputFrame->box.pos.y) < 1;
    if (kind == 1 && !inGroup && beside)
      origin.x = std::max(5.f, area.pos.x + 2.f);
    std::array<ActionButton*, 3> buttons{{sectionRemoveButtons[kind],
                                          sectionRerollButtons[kind],
                                          sectionAddButtons[kind]}};
    for (int i = 0; i < 3; ++i) {
      buttons[i]->box.size = Vec(size, size);
      buttons[i]->box.pos = origin + Vec(i * (size + 1), 0);
    }
  }
  hoveredSection = active;
  for (int kind = 0; kind < 3; ++kind)
    for (auto* button : {sectionAddButtons[kind], sectionRerollButtons[kind],
                         sectionRemoveButtons[kind]}) {
      button->visible = module && controls->visible &&
                        (groupedKind(kind) || blocks[kind]->visible) &&
                        kind == active;
      if (!button->visible) button->clearTooltip();
    }
}
Beekapoo::SectionCandidates Beekapoo::sectionCandidates(bool allParameters,
                                                        int64_t memberId) {
  SectionCandidates choices;
  for (const auto& member : members) {
    if (memberId >= 0 && member.id != memberId) continue;
    auto* w = find(member.id);
    if (!w || randomLocked(member.id, -1)) continue;
    auto inputConnected = [&](int id) {
      auto* p = w->getInput(id);
      return p && !homeRack->getCompleteCablesOnPort(p).empty();
    };
    auto outputUsed = [&](int id) {
      auto* p = w->getOutput(id);
      return p && (exposed(p) || !homeRack->getCompleteCablesOnPort(p).empty());
    };
    const beekapoo_patch::Spec* spec =
        generated::knownRules(w->model)
            ? &generated::specFor(w->model, w->module)
            : nullptr;
    for (auto* p : w->getParams()) {
      auto* q = p->getParamQuantity();
      auto* button = dynamic_cast<app::Switch*>(p);
      if (!q || !q->isBounded() || q->getRange() <= 0 || exposed(p) ||
          randomLocked(member.id, p->paramId) ||
          (!allParameters && button && button->momentary))
        continue;
      bool useful = allParameters || !spec;
      if (spec && !allParameters)
        for (const auto& control : spec->parameters)
          if (control.id == p->paramId)
            useful = beekapoo_patch::controlUseful(control, inputConnected,
                                                   outputUsed);
      if (useful) choices.parameters.push_back(p);
    }
    for (auto* p : w->getInputs())
      if (!exposed(p) && homeRack->getCompleteCablesOnPort(p).empty()) {
        bool useful = !spec;
        if (spec)
          for (const auto& control : spec->modulationInputs)
            if (control.id == p->portId)
              useful = beekapoo_patch::portUseful(*spec, control,
                                                  inputConnected, outputUsed);
        if (useful) choices.inputs.push_back(p);
      }
    for (auto* p : w->getOutputs())
      if (!exposed(p)) {
        bool useful = !spec;
        if (spec)
          for (const auto& out : spec->outputs)
            if (out.port == p->portId) {
              useful = true;
              for (const auto& req : out.requirements) {
                bool met = false;
                for (int id : req.anyOf) met |= inputConnected(id);
                useful &= met;
              }
            }
        if (useful) choices.outputs.push_back(p);
      }
  }
  return choices;
}
bool Beekapoo::addExposedControl(int kind, int64_t memberId) {
  if (!module || members.empty() || kind < 0 || kind > 2) return false;
  ScopedSubviewRack mainScope(homeRack);
  auto choices = sectionCandidates(false, memberId);
  // Prefer controls relevant to the current wiring, but manual + must not
  // stop at the generator's curated list. Exposing a control does not fire it.
  if (kind == 0 && choices.parameters.empty())
    choices = sectionCandidates(true, memberId);
  if ((kind == 0 && choices.parameters.empty()) ||
      (kind == 1 && choices.inputs.empty()) ||
      (kind == 2 && choices.outputs.empty())) {
    status = "No more eligible controls in this section";
    return false;
  }
  auto* change = beginAction("expose another control");
  if (kind == 0) {
    std::map<int64_t, size_t> exposedCounts;
    for (const auto& p : parameters) ++exposedCounts[p.id];
    std::mt19937 rng(random::u32());
    auto* p = beekapoo_selection::parameters(
                  choices.parameters, 1, exposedCounts,
                  [](app::ParamWidget* p) { return p->module->id; }, rng)
                  .front();
    if (customization.custom.active && hoveredGroupMember >= 0) {
      auto& custom = customization.custom;
      PanelKey k(p->module->id, PanelKey::Param, p->paramId);
      if (auto* dest = custom.find(hoveredGroupMember)) {
        if (custom.owner(k) < 0)
          dest->params.push_back(k);
        else
          custom.move(k, PanelKey(hoveredGroupMember, PanelKey::Block),
                      PanelOrder::Drop::After);
      }
    }
    exposeParameter(p->module->id, p->paramId);
  } else {
    auto& ports = kind == 1 ? choices.inputs : choices.outputs;
    auto* p = ports[random::u32() % ports.size()];
    expose(find(p->module->id), p);
  }
  saveGroup();
  finishAction(change);
  return true;
}

// Wired panel jacks stay put, including self-patches and cables between two
// members made on the outside panel. Internal native wires are untouched.
bool Beekapoo::sectionPortProtected(const Port& p) {
  if (randomLocked(p.id, -1)) return true;
  for (const auto& to : p.shared.extra)
    if (randomLocked(to.id, -1)) return true;
  auto* source = originalPort(p);
  if (!source || (p.shared.key < 0 && boundaryPort(source))) return true;
  for (auto* wire : homeRack->getCompleteCables()) {
    auto* c = wire->cable;
    if (p.input && c->inputModule == module &&
        c->inputId == Module::inputBase + p.route)
      return true;
    if (panelCableIds.count(c->id) &&
        (p.input ? (c->inputModule->id == p.id && c->inputId == p.portId)
                 : (c->outputModule->id == p.id && c->outputId == p.portId)))
      return true;
    // A cable ending at our own proxy input is an exterior loopback even if
    // it was restored before its panel-cable marker was recorded.
    if (!p.input && c->outputModule->id == p.id && c->outputId == p.portId &&
        c->inputModule == module)
      return true;
  }
  return false;
}
bool Beekapoo::canClearExposure(const Port& p) {
  for (auto* wire : homeRack->getCompleteCables()) {
    auto* cable = wire->cable;
    // A connected proxy needs its route even when fed by a hidden member.
    if (p.input && inputRoute(cable) == &p) return false;
    bool touches = p.input ? p.targets(cable->inputModule->id, cable->inputId)
                           : cable->outputModule->id == p.id &&
                                 cable->outputId == p.portId;
    // Native internal wires survive removal of their panel faces.
    if (touches && cableRole(cable) == CableRole::Panel) return false;
  }
  return true;
}
void Beekapoo::appendClearExposureMenu(ui::Menu* menu) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(
      createSubmenuItem("Clear exposed...", "", [live](ui::Menu* sub) {
        if (!live) return;
        bool hasParams = !live->parameters.empty();
        bool hasInputs = false, hasOutputs = false;
        for (const auto& p : live->ports)
          if (live->canClearExposure(p))
            (p.input ? hasInputs : hasOutputs) = true;
        const char* labels[] = {"Params", "Inputs", "Outputs", "Everything"};
        const bool available[] = {hasParams, hasInputs, hasOutputs,
                                  hasParams || hasInputs || hasOutputs};
        for (int kind = 0; kind < 4; ++kind)
          sub->addChild(createMenuItem(
              labels[kind], "",
              [live, kind] {
                if (live) live->clearExposure(kind);
              },
              !available[kind]));
      }));
}
void Beekapoo::clearExposure(int kind) {
  if (!module) return;
  ScopedSubviewRack scope(homeRack);
  auto* action = beginAction("clear exposed controls");
  if (!clearExposureMappings(kind)) {
    delete action;
    return;
  }
  layoutControls();
  saveGroup();
  finishAction(action);
}
// The caller owns layout, persistence, and the enclosing undo transaction.
bool Beekapoo::clearExposureMappings(int kind, const std::set<int64_t>& keep) {
  bool changed = false;
  if ((kind == 0 || kind == 3) && !parameters.empty()) {
    releaseButtonKeys();
    for (auto it = parameters.begin(); it != parameters.end();) {
      if (keep.count(it->id)) {
        ++it;
        continue;
      }
      controls->removeChild(it->knob);
      delete it->knob;
      it = parameters.erase(it);
      changed = true;
    }
  }
  for (auto it = ports.begin(); it != ports.end();) {
    if (keep.count(it->id) || (kind != 3 && kind != (it->input ? 1 : 2)) ||
        !canClearExposure(*it)) {
      ++it;
      continue;
    }
    if (auto* source = originalPort(*it))
      source->box.pos = it->originalPosition;
    detachInput(*it);
    controls->removeChild(it->face);
    delete it->face;
    it = ports.erase(it);
    changed = true;
  }
  return changed;
}
bool Beekapoo::rerollExposedControls(int kind, int64_t memberId) {
  return changeExposedControls(kind, true, nullptr, memberId);
}
bool Beekapoo::removeExposedControl(int kind, int64_t memberId) {
  return changeExposedControls(kind, false, nullptr, memberId);
}
bool Beekapoo::foldSelfPatchedInput(history::ComplexAction* parent,
                                    int64_t memberId) {
  std::vector<size_t> candidates;
  for (size_t i = 0; i < ports.size(); ++i) {
    const auto& p = ports[i];
    if (!p.input || (memberId >= 0 && p.id != memberId) ||
        randomLocked(p.id, -1))
      continue;
    bool locked = false;
    for (const auto& to : p.shared.extra)
      locked |= randomLocked(to.id, -1) || (memberId >= 0 && to.id != memberId);
    if (locked) continue;
    auto* target = originalPort(p);
    if (!target || (p.shared.key < 0 && boundaryPort(target))) continue;
    bool connected = false, selfOnly = true;
    for (auto* cw : homeRack->getCompleteCables()) {
      if (p.route >= 0 ? inputRoute(cw->cable) != &p : cw->inputPort != target)
        continue;
      connected = true;
      // Existing internal sources may be stacked with a panel self-patch.
      // Their outputs need not be exposed; only an outside source prevents
      // folding this input back into the Subpatch.
      selfOnly &= contains(cw->cable->outputModule);
    }
    if (connected && selfOnly) candidates.push_back(i);
  }
  if (candidates.empty()) {
    status = "No unpatched or self-patched inputs to remove";
    return false;
  }
  size_t index = candidates[random::u32() % candidates.size()];
  auto& p = ports[index];
  ReleasedSharedInputs released(this, p.route >= 0, p.route);
  if (released.adapterCount() && !released.model) {
    status = "Install VCV Free to preserve disconnected shared-input silence";
    return false;
  }
  auto* state = beginAction("internalize exposed input");
  auto* batch = new TopologyHistory(module->id);
  batch->name = state->name;
  CableMutation mutation;
  std::vector<int64_t> routed;
  for (auto* cw : homeRack->getCompleteCables())
    if (p.route >= 0 ? inputRoute(cw->cable) == &p
                     : cw->inputPort == originalPort(p))
      routed.push_back(cw->cable->id);

  // Reuse shared-input fan-out; detachInput reconnects the first destination.
  released.position = parkingPosition();
  for (auto* w : released.install(this, batch, false)) {
    Vec pos = nextMemberPosition(members.size());
    if (expanded)
      while (!homeRack->requestModulePos(w, pos)) pos.y += RACK_GRID_HEIGHT;
    members.push_back({w->module->id, pos, w, nullptr});
  }
  originalPort(p)->box.pos = p.originalPosition;
  detachInput(p);
  controls->removeChild(p.face);
  delete p.face;
  ports.erase(ports.begin() + index);
  for (auto id : routed) {
    panelCableIds.erase(id);
    routedCableIds.erase(id);
    internalCableIds.insert(id);
  }
  if (!expanded) pack();
  layoutControls();
  mutation.finish();
  reconcileCablePresentation();
  saveGroup();
  finishAction(state, batch);
  if (parent)
    parent->push(batch);
  else
    APP->history->push(batch);
  status = "Input moved inside the Subpatch";
  return true;
}
bool Beekapoo::changeExposedControls(int kind, bool reroll,
                                     history::ComplexAction* parent,
                                     int64_t memberId, int64_t blockId) {
  if (!module || members.empty() || kind < 0 || kind > 2) return false;
  ScopedSubviewRack mainScope(homeRack);
  std::vector<std::pair<int64_t, int>> removable;
  if (kind == 0) {
    for (const auto& p : parameters)
      if ((memberId < 0 || p.id == memberId) &&
          (blockId < 0 || customization.custom.owner(
                              {p.id, PanelKey::Param, p.paramId}) == blockId) &&
          !randomLocked(p.id, p.paramId))
        removable.emplace_back(p.id, p.paramId);
  } else {
    for (const auto& p : ports)
      if (p.input == (kind == 1) &&
          (memberId < 0 || (p.id == memberId &&
                            std::all_of(
                                p.shared.extra.begin(), p.shared.extra.end(),
                                [memberId](const InputDestination& to) {
                                  return to.id == memberId;
                                }))) &&
          !sectionPortProtected(p))
        removable.emplace_back(p.id, p.portId);
  }
  if (removable.empty()) {
    if (kind == 1 && !reroll) return foldSelfPatchedInput(parent, memberId);
    status = "No unlocked controls to change in this section";
    return false;
  }
  std::mt19937 rng(random::u32());
  std::shuffle(removable.begin(), removable.end(), rng);
  auto choices =
      reroll ? sectionCandidates(false, memberId) : SectionCandidates{};
  // Like manual +, re-roll can expose other controls once the preferred
  // candidates are exhausted. Exposure changes mappings, not source values.
  if (reroll && kind == 0 && choices.parameters.empty())
    choices = sectionCandidates(true, memberId);
  auto& portChoices = kind == 1 ? choices.inputs : choices.outputs;
  size_t count =
      reroll ? std::min(removable.size(), kind == 0 ? choices.parameters.size()
                                                    : portChoices.size())
             : 1;
  if (kind == 0 && reroll && blockId >= 0) {
    // A Custom block may contain several modules. Pair each outgoing
    // parameter with an unexposed parameter from the same source.
    auto pool = sectionCandidates(true).parameters;
    std::shuffle(pool.begin(), pool.end(), rng);
    choices.parameters.clear();
    count = 0;
    for (auto key : removable) {
      auto it = std::find_if(
          pool.begin(), pool.end(),
          [&](app::ParamWidget* p) { return p->module->id == key.first; });
      if (it == pool.end()) continue;
      removable[count++] = key;
      choices.parameters.push_back(*it);
      pool.erase(it);
    }
  }
  if (!count) {
    status = "No different eligible controls in this section";
    return false;
  }
  if (kind == 0 && reroll && blockId < 0) {
    std::map<int64_t, size_t> exposedCounts;
    for (const auto& p : parameters) ++exposedCounts[p.id];
    for (size_t i = 0; i < count; ++i) --exposedCounts[removable[i].first];
    choices.parameters = beekapoo_selection::parameters(
        choices.parameters, count, exposedCounts,
        [](app::ParamWidget* p) { return p->module->id; }, rng);
  }
  std::shuffle(portChoices.begin(), portChoices.end(), rng);
  auto* change = beginAction(reroll ? "re-roll exposed controls"
                                    : "remove exposed control");
  if (reroll && kind != 0) {
    // A replacement inherits the old visual slot as well as its route.
    // Seed unsorted lists from the panel before any intermediate layouts.
    std::vector<const Port*> row;
    for (auto& p : ports)
      if (p.input == (kind == 1) && p.face->visible &&
          (!groupPortsByModule || p.id == memberId))
        row.push_back(&p);
    std::sort(row.begin(), row.end(), [](const Port* a, const Port* b) {
      auto x = a->face->box.getCenter(), y = b->face->box.getCenter();
      return x.y == y.y ? x.x < y.x : x.y < y.y;
    });
    auto& saved = customization.order.saved;
    int type =
        groupPortsByModule
            ? (kind == 1 ? PanelKey::Input : PanelKey::Output)
            : (kind == 1 ? PanelKey::CommonInput : PanelKey::CommonOutput);
    for (auto* p : row) {
      PanelKey key(p->id, type, p->portId, p->shared.key);
      if (std::find(saved.begin(), saved.end(), key) == saved.end())
        saved.push_back(key);
    }
    for (size_t i = 0; i < count; ++i) {
      auto* p = portChoices[i];
      PanelKey next(p->module->id, type, p->portId);
      auto old =
          std::find_if(saved.begin(), saved.end(), [&](const PanelKey& k) {
            return k.kind == type && k.module == removable[i].first &&
                   k.index == removable[i].second;
          });
      if (old == saved.end()) continue;
      auto hidden = std::find(saved.begin(), saved.end(), next);
      if (hidden != saved.end())
        std::iter_swap(old, hidden);
      else
        *old = next;
    }
  }
  for (size_t i = 0; i < count; ++i) {
    auto key = removable[i];
    if (kind == 0) {
      auto it = std::find_if(
          parameters.begin(), parameters.end(), [&](const Parameter& p) {
            return p.id == key.first && p.paramId == key.second;
          });
      controls->removeChild(it->knob);
      delete it->knob;
      parameters.erase(it);
      if (reroll && blockId >= 0) {
        auto& custom = customization.custom;
        PanelKey from(key.first, PanelKey::Param, key.second);
        PanelKey to(key.first, PanelKey::Param, choices.parameters[i]->paramId);
        if (custom.owner(to) >= 0)
          custom.move(from, to, PanelOrder::Drop::Swap);
        else {
          auto& list = custom.find(blockId)->params;
          std::replace(list.begin(), list.end(), from, to);
        }
      }
      if (reroll)
        exposeParameter(choices.parameters[i]->module->id,
                        choices.parameters[i]->paramId);
    } else {
      auto it = std::find_if(ports.begin(), ports.end(), [&](const Port& p) {
        return p.id == key.first && p.portId == key.second &&
               p.input == (kind == 1);
      });
      int route = it->route;
      if (auto* source = originalPort(*it))
        source->box.pos = it->originalPosition;
      detachInput(*it);
      controls->removeChild(it->face);
      delete it->face;
      ports.erase(it);
      if (reroll) {
        auto* replacement = portChoices[i];
        // Keep the endpoint slot stable when its destination changes.
        expose(find(replacement->module->id), replacement, route, -1);
      }
    }
  }
  layoutControls();
  saveGroup();
  finishAction(change, parent);
  return true;
}

void Beekapoo::compactSubpatch() {
  if (!module || members.empty()) return;
  ScopedSubviewRack mainScope(homeRack);
  if (reconcileCablePresentation()) saveGroup();
  auto* batch = new TopologyHistory(module->id);
  batch->name = "simplify exposed ports";
  size_t before = ports.size();
  for (int kind : {1, 2})
    while (changeExposedControls(kind, false, batch)) {
    }
  if (batch->isEmpty())
    delete batch;
  else
    APP->history->push(batch);
  status = std::to_string(before - ports.size()) + " exposed ports removed";
}

void Beekapoo::sectionControlAction(int kind, int operation) {
  auto act = [this, operation](int targetKind, int64_t memberId) {
    if (exposureLocked()) return;
    if (operation == 0)
      addExposedControl(targetKind, memberId);
    else if (operation == 1)
      rerollExposedControls(targetKind, memberId);
    else
      removeExposedControl(targetKind, memberId);
  };
  if (arrangeByModule && !groupPortsByModule && kind == 0) {
    if (hoveredGroupMember < 0 || exposureLocked()) return;
    if (customization.custom.active && operation != 0)
      changeExposedControls(kind, operation == 1, nullptr, -1,
                            hoveredGroupMember);
    else
      act(kind, customization.custom.active ? -1 : hoveredGroupMember);
    return;
  }
  if (!arrangeByModule || !groupPortsByModule) {
    act(kind, -1);
    return;
  }
  const auto memberId = hoveredGroupMember;
  if (memberId < 0) return;
  auto* menu = createMenu();
  WeakPtr<Beekapoo> owner = this;
  for (int targetKind = 0; targetKind < 3; ++targetKind)
    menu->addChild(
        createMenuItem(targetKind == 0   ? "Parameter"
                       : targetKind == 1 ? "Input"
                                         : "Output",
                       "", [owner, act, targetKind, memberId] {
                         if (owner && owner->find(memberId) &&
                             owner->contains(owner->find(memberId)->module))
                           act(targetKind, memberId);
                       }));
}
