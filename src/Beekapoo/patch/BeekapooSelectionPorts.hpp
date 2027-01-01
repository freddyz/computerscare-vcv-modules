#pragma once
// Rack support for copying dependent modules could avoid temporary slots.
// Selection endpoint lifecycle:
// Rack saves cables only between selected engine modules, and its selection
// importer remaps only those modules' IDs. Beek's exposed jacks can belong to
// hidden children, so PortableSelectionScope writes their cable endpoints as
// unused Beek port slots plus a selectionPorts map in the portable contents.
// Slots used by shared-input routes are excluded. Export borrows serialization
// pointers only; the live engine cables and jack widgets stay untouched.
//
// During Import/Paste, the Beek widget creates hidden endpoints for those
// slots so Rack can load the cables before the children have been restored.
// Once the child IDs are known, reconnect the SAME cables to their native
// jacks and update Rack's CableAdd history entries to those final endpoints.
// This works independently at both ends of a cable joining two Beeks.
// Remove the temporary jack widgets afterward; the consumed mapping is not
// retained in ordinary patch saves. Redo uses the final native endpoints and
// does not need to recreate the temporary jacks. No routing stage is added
// to the restored signal path.
inline void updateSelectionCableHistory(history::Action* action,
                                        app::CableWidget* cable) {
  if (auto* batch = dynamic_cast<history::ComplexAction*>(action))
    for (auto* child : batch->actions)
      updateSelectionCableHistory(child, cable);
  if (auto* added = dynamic_cast<history::CableAdd*>(action))
    if (added->cableId == cable->cable->id &&
        !dynamic_cast<history::CableRemove*>(added))
      added->setCable(cable);
}
void Beekapoo::restoreSelectionCables(json_t* contents,
                                      const std::map<int64_t, int64_t>& ids) {
  auto* entries = json_object_get(contents, "selectionPorts");
  if (entries && !json_is_array(entries))
    throw Exception("Invalid selection endpoint list");
  struct Endpoint {
    int slot;
    bool input;
    app::PortWidget* target;
  };
  std::vector<Endpoint> endpoints;
  std::set<int> temporarySlots;
  for (size_t i = 0; i < json_array_size(entries); ++i) {
    auto* entry = json_array_get(entries, i);
    auto* slotJ = json_object_get(entry, "slot");
    auto* moduleJ = json_object_get(entry, "module");
    auto* portJ = json_object_get(entry, "port");
    auto* inputJ = json_object_get(entry, "input");
    if (!json_is_integer(slotJ) || !json_is_integer(moduleJ) ||
        !json_is_integer(portJ) || !json_is_boolean(inputJ))
      throw Exception("Invalid selection endpoint");
    int64_t slot = json_integer_value(slotJ), port = json_integer_value(portJ);
    auto found = ids.find(json_integer_value(moduleJ));
    if (slot < 0 || slot >= Module::routeCapacity || port < 0 ||
        port > INT_MAX || found == ids.end() || found->second == module->id)
      throw Exception("Invalid selection endpoint reference");
    bool input = json_is_true(inputJ);
    for (const auto& p : ports)
      if (p.route == slot)
        throw Exception("Selection endpoint overlaps an input route");
    if (!temporarySlots.insert(int(slot)).second)
      throw Exception("Duplicate selection endpoint slot");
    auto* member = find(found->second);
    auto* target =
        member ? (input ? member->getInput(port) : member->getOutput(port))
               : nullptr;
    if (!target) throw Exception("Missing selection endpoint jack");
    endpoints.push_back({int(slot), input, target});
  }
  // Validate the entire map before changing any cables.
  for (const auto& endpoint : endpoints) {
    int slot = endpoint.slot;
    bool input = endpoint.input;
    auto* target = endpoint.target;
    for (auto* cw : homeRack->getCompleteCables()) {
      auto* c = cw->cable;
      if (input ? (c->inputModule != module ||
                   c->inputId != Module::inputBase + slot)
                : (c->outputModule != module || c->outputId != slot))
        continue;
      APP->engine->removeCable(c);
      if (input) {
        c->inputModule = target->module;
        c->inputId = target->portId;
      } else {
        c->outputModule = target->module;
        c->outputId = target->portId;
      }
      APP->engine->addCable(c);
      cw->cable = nullptr;
      cw->setCable(c);
      auto* state = APP->history;
      if (state->actionIndex > 0 &&
          size_t(state->actionIndex) <= state->actions.size())
        updateSelectionCableHistory(state->actions[state->actionIndex - 1], cw);
    }
  }
  // These ports exist only to let Rack load the selection. Leave no extra
  // jacks for port scanners or later copy operations after reconnecting.
  for (int slot : temporarySlots)
    for (auto* port : {getInput(Module::inputBase + slot), getOutput(slot)})
      if (port && homeRack->getCompleteCablesOnPort(port).empty()) {
        port->parent->removeChild(port);
        delete port;
      }
}
