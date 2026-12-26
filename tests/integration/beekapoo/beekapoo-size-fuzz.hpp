// BEEKAPOO_LABELS=1 BEEKAPOO_SIZE_FUZZ=1 scripts/test-rack.sh beekapoo
template <class Add, class Require>
void fuzzBeekSizes(const std::string& output, float scale, Add add,
                   Require require) {
  auto* rack = APP->scene->rack;
  std::mt19937 rng(247);
  const char* models[] = {"VCO",   "VCO2", "LFO",    "VCF",
                          "Delay", "ADSR", "Random", "VCMixer"};
  for (int n = 0; n < 60; ++n) {
    rack->clear();
    APP->history->clear();
    int count = 1 + n % 10;
    std::vector<app::ModuleWidget*> sources;
    for (int i = 0; i < count; ++i) {
      auto* model = plugin::getModel("Fundamental", models[rng() % 8]);
      require(model, "Size fuzz needs Fundamental");
      sources.push_back(add(model, Vec(i * 240, 0)));
    }
    auto* panel = static_cast<beekapoo::Beekapoo*>(
        add(modelBeekapooPreview, Vec(count * 240, 0)));
    rack->deselectAll();
    for (auto* w : sources) rack->select(w, true);
    panel->collapse();
    panel->setPanelArrangement(1);
    panel->customization.looks.theme = "podein";
    if (n % 2) {
      for (auto* w : sources)
        if (!w->getInputs().empty()) panel->expose(w, w->getInputs().front());
    }
    int index = 0;
    for (auto* w : sources) {
      auto params = w->getParams();
      std::shuffle(params.begin(), params.end(), rng);
      int take = std::min(int(params.size()), int(1 + rng() % 7));
      for (int j = 0; j < take; ++j) {
        auto* p = params[j];
        if (!p->getParamQuantity()) continue;
        auto id = w->module->id;
        panel->exposeParameter(id, p->paramId);
        beekapoo::LabelKey key{id, 0, p->paramId};
        int size = index == 0 ? 4 : index == 1 ? 3 : int(rng() % 7);
        if (size) panel->customization.sizes[key] = std::min(4, size);
        if (index % 9 == 4)
          panel->customization.labels[key] = "Slow modulation depth";
        ++index;
      }
      if (n % 3 && !w->getOutputs().empty())
        panel->expose(w, w->getOutputs().front());
    }
    panel->getModule<beekapoo::Module>()->panelTheme.store(1 +
                                                           (n + n / 10) % 2);
    const int widths[] = {8, 14, 20, 26, 32, 44};
    panel->requestedWidth = 15 * widths[(n / 10 + n % 10) % 6];
    panel->layoutControls();
    panel->step();
    require(panel->panelArrangement() == 1, "Expected Parameters by module");
    beekapoo::Beekapoo::LabelSizeSlider heading(panel, true),
        caption(panel, false);
    heading.quantity->setValue(8 + rng() % 13);
    caption.quantity->setValue(8 + rng() % 13);
    auto* parent = panel->parent;
    parent->removeChild(panel);
    panel->box.pos = Vec();
    capture(panel, output + "/size-fuzz-" + std::to_string(100 + n) + ".png",
            scale, false);
    parent->addChild(panel);
    int missing = 0, tiny = 0, overlap = 0, outside = 0;
    std::vector<Rect> boxes;
    auto check = [&](Rect b) {
      if (b.pos.x < -.1f || b.pos.y < -.1f ||
          b.getRight() > panel->box.size.x + .1f ||
          b.getBottom() > panel->box.size.y + .1f)
        ++outside;
      for (auto r : boxes)
        if (std::min(r.getRight(), b.getRight()) - std::max(r.pos.x, b.pos.x) >
                1 &&
            std::min(r.getBottom(), b.getBottom()) -
                    std::max(r.pos.y, b.pos.y) >
                1) {
          ++overlap;
          std::printf(
              "INTERSECT %d %zu %zu %.1f %.1f\n", 100 + n, boxes.size(),
              panel->parameters.size(),
              std::min(r.getRight(), b.getRight()) - std::max(r.pos.x, b.pos.x),
              std::min(r.getBottom(), b.getBottom()) -
                  std::max(r.pos.y, b.pos.y));
        }
      boxes.push_back(b);
    };
    for (auto& p : panel->parameters) {
      int size = panel->controlSize({p.id, 0, p.paramId});
      auto b = p.knob->box;
      std::printf("CONTROL %d %d %.1f %d\n", 100 + n, size, b.size.x,
                  int(p.knob->visible));
      require(p.knob->visible && b.size.x > 0 && b.size.y > 0,
              "Missing exposed control");
      check(b);
    }
    for (auto& port : panel->ports) check(port.face->box);
    for (auto& l : panel->controlLabels) {
      if (!l.readable) {
        std::printf("UNREADABLE %d %s\n", 100 + n, l.text.c_str());
        ++missing;
        continue;
      }
      if (l.preparedSize < 8) ++tiny;
      auto b = l.renameBounds();
      if (!l.targets.empty() && l.targets.front().kind < 3 && b.size.x > 6) {
        b.pos.x += 3;
        b.size.x -= 6;
      }
      check(b);
    }
    std::printf(
        "CASE %d %d %.0f %d %d %d %d %d %d %d %d\n", 100 + n, count,
        panel->box.size.x / 15, index, panel->customization.moduleLabelSize,
        panel->customization.paramLabelSize, int(panel->controlLabels.size()),
        missing, tiny, overlap, outside);
    require(!missing, "Unreadable control label");
    require(!overlap, "Overlapping controls or labels");
    require(!outside, "Control or text outside panel");
    auto geometry = [&] {
      std::vector<Rect> result;
      for (auto& b : panel->groupedSections[0]) result.push_back(b.block);
      for (auto& p : panel->parameters) result.push_back(p.knob->box);
      for (auto& p : panel->ports) result.push_back(p.face->box);
      for (auto& l : panel->controlLabels) result.push_back(l.bounds());
      return result;
    };
    std::array<std::vector<Rect>, 4> before;
    for (int view : {1, 2, 3, 0}) {
      panel->setPanelArrangement(view);
      before[view] = geometry();
      panel->geometry().engineVersion = 77;
    }
    panel->saveGroup();
    auto* saved = json_deep_copy(panel->getModule<beekapoo::Module>()->group);
    panel->restore(saved);
    json_decref(saved);
    for (int view : {0, 3, 2, 1}) {
      panel->setPanelArrangement(view);
      auto after = geometry();
      require(panel->geometry().engineVersion == 77,
              "Preserve compatible geometry across engine revisions");
      require(after.size() == before[view].size(),
              "Layout count changed on reload");
      for (size_t i = 0; i < after.size(); ++i)
        require((after[i].pos - before[view][i].pos).norm() < .02f &&
                    (after[i].size - before[view][i].size).norm() < .02f,
                "Saved geometry moved");
    }
    if (n == 52) {
      parent->removeChild(panel);
      panel->box.pos = Vec();
      capture(panel, output + "/geometry-reloaded.png", scale, false);
      parent->addChild(panel);
    }
    // Compare the same control in the same block, changing only its size.
    for (auto& p : panel->parameters) {
      beekapoo::LabelKey key{p.id, 0, p.paramId};
      if (panel->controlSize(key) != beekapoo::HugeSize) continue;
      auto huge = p.knob->box.size.x;
      panel->setControlSize({key}, beekapoo::LargeSize);
      std::printf("PAIR %d %.1f %.1f\n", 100 + n, huge, p.knob->box.size.x);
      break;
    }
    // Keep the original RNG stream intact for before/after comparisons.
    std::mt19937 style(3000 + n);
    auto& looks = panel->customization.looks;
    looks.grouping = n % 4;
    looks.finish = n % 3;
    const auto& themes = beekapoo::faceCatalog();
    looks.theme = themes[n % themes.size()].id;
    looks.customPalette[3] = 0x154000 + n;
    for (auto& p : panel->parameters) {
      auto& o = looks.overrides[{p.id, 0, p.paramId}];
      o.finish = (n + p.paramId) % 4 - 1;
      o.hidden = style() % 5 == 0;
      o.grouping = int(style() % 5) - 1;
      auto& faces = themes;
      if (style() % 2) o.face = faces[style() % faces.size()].id;
    }
    for (auto& p : panel->ports)
      looks.overrides[{p.id, p.input ? 1 : 2, p.portId}].hidden = style() % 2;
    for (int view : {1, 2, 3, 0}) {
      panel->setPanelArrangement(view);
      if (view == 1 || view == 3)
        for (auto& section : panel->groupedSections[0]) {
          auto& o = looks.overrides[{section.memberId,
                                     view == 3 ? beekapoo::customHeadingLabel
                                               : beekapoo::moduleHeadingLabel,
                                     0}];
          o.color = beekapoo::presetPalette(n % 3)[style() % 6];
          o.hidden = style() % 4 == 0;
          o.weight = style() % 5;
        }
      panel->repackBlocks();
      before[view] = geometry();
      for (auto& l : panel->controlLabels)
        for (auto k : l.targets)
          require(!looks.get(k).hidden, "Hidden caption appeared");
      for (auto& p : panel->parameters) {
        auto r = p.knob->box;
        require(r.size.x > 0 && r.size.y > 0 && r.pos.x >= -1 &&
                    r.pos.y >= -1 && r.getRight() <= panel->box.size.x + 1 &&
                    r.getBottom() <= 381,
                "Invalid styled control");
      }
      if (view == n % 4) {
        parent->removeChild(panel);
        panel->box.pos = Vec();
        capture(panel, output + "/styled-" + std::to_string(n + 100) + ".png",
                scale, false);
        parent->addChild(panel);
      }
    }
    panel->saveGroup();
    saved = json_deep_copy(panel->getModule<beekapoo::Module>()->group);
    panel->restore(saved);
    json_decref(saved);
    require(looks.finish == n % 3, "Panel finish survives reload");
    for (auto& p : panel->parameters)
      require(looks.get({p.id, 0, p.paramId}).finish == (n + p.paramId) % 4 - 1,
              "Individual finish survives reload");
    require(looks.theme == themes[n % themes.size()].id &&
                looks.customPalette[3] == 0x154000 + n &&
                looks.grouping == n % 4,
            "Palette and labels round trip");
    for (int view : {0, 3, 2, 1}) {
      panel->setPanelArrangement(view);
      auto after = geometry();
      require(after.size() == before[view].size(),
              "Styled layout count changed");
      for (size_t i = 0; i < after.size(); i++)
        require((after[i].pos - before[view][i].pos).norm() < .02f &&
                    (after[i].size - before[view][i].size).norm() < .02f,
                "Styled geometry moved");
    }
  }
  rack->clear();
  APP->history->clear();
}
