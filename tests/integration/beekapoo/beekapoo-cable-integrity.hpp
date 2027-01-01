#pragma once
// Check settled graphs only. During a drag Rack intentionally has loose plugs.
template <class Require>
void checkBeekCableIntegrity(Require require) {
  auto* rack = APP->scene->rack;
  require(rack->getIncompleteCables().empty(), "Unexpected loose cable");
  std::set<int64_t> ids, bridges;
  std::set<void*> plugs;
  for (auto* cw : rack->getCompleteCables()) {
    auto* c = cw->cable;
    require(c && ids.insert(c->id).second && APP->engine->getCable(c->id) == c,
            "Missing or duplicate engine cable");
    require(cw->inputPort && cw->outputPort &&
                cw->inputPort->module == c->inputModule &&
                cw->inputPort->portId == c->inputId &&
                cw->outputPort->module == c->outputModule &&
                cw->outputPort->portId == c->outputId &&
                APP->engine->getModule(c->inputModule->id) == c->inputModule &&
                APP->engine->getModule(c->outputModule->id) == c->outputModule,
            "Cable endpoints disagree with Rack");
    require(plugs.insert(cw->inputPlug).second &&
                plugs.insert(cw->outputPlug).second,
            "Duplicate plug");
  }
  require(ids.size() == APP->engine->getNumCables(),
          "Engine cable has no widget");
  for (auto* plug : rack->getPlugContainer()->children)
    require(plugs.erase(plug) == 1, "Orphaned plug");
  require(plugs.empty(), "Cable missing a plug");
  for (auto* w : rack->getModules()) {
    auto* owner = dynamic_cast<beekapoo::Beekapoo*>(w);
    if (!owner) continue;
    for (const auto& p : owner->ports) {
      if (p.route < 0) continue;
      auto check = [&](int64_t id, int port, int64_t bridge) {
        auto* c = APP->engine->getCable(bridge);
        require(c && bridges.insert(bridge).second &&
                    c->outputModule == owner->module &&
                    c->outputId == p.route && c->inputModule->id == id &&
                    c->inputId == port,
                "Missing, duplicate or misdirected bridge");
      };
      check(p.id, p.portId, p.bridge);
      for (const auto& extra : p.shared.extra)
        check(extra.id, extra.port, extra.bridge);
    }
    for (auto* cw : rack->getCompleteCables())
      if (cw->cable->outputModule == owner->module)
        require(bridges.count(cw->cable->id), "Unclaimed bridge");
  }
}
