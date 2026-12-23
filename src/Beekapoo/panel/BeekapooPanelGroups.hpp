// Included inside Beekapoo. These are presentation blocks only: original
// controls, module IDs, parameter quantities and cable endpoints stay intact.
std::vector<PackedPanelBlock*> memberFrames, memberInputFrames,
    memberOutputFrames;
struct GroupedSection {
  Rect hit, block;
  int64_t memberId;
};
std::array<std::vector<GroupedSection>, 3> groupedSections;
Rect hoveredGroupRegion;
int64_t hoveredGroupMember = -1;
struct PanelModuleGroup {
  int64_t id;
  std::vector<widget::Widget*> params, inputs, outputs;
};
std::vector<PanelModuleGroup> panelModuleGroups(
    const std::vector<widget::Widget*>& knobs,
    const std::vector<widget::Widget*>& inputs,
    const std::vector<widget::Widget*>& outputs) {
  std::vector<PanelModuleGroup> groups;
  auto get = [&](int64_t id) -> PanelModuleGroup& {
    for (auto& g : groups)
      if (g.id == id) return g;
    groups.push_back({id, {}, {}, {}});
    return groups.back();
  };
  // Preserve the chosen order within each member.
  for (auto* item : knobs) {
    auto* p = static_cast<app::ParamWidget*>(item);
    if (p->module) get(p->module->id).params.push_back(item);
  }
  for (int kind = 0; kind < 2; ++kind)
    for (auto* item : kind ? outputs : inputs)
      for (const auto& p : ports)
        if (p.face == item) {
          auto& g = get(p.id);
          (kind ? g.outputs : g.inputs).push_back(item);
          break;
        }
  // Include jack-only members in spatial order, even when gathered last.
  std::map<int64_t, Vec> positions;
  for (const auto& member : members) {
    auto saved = subpatchPositions.find(member.id);
    positions[member.id] =
        saved == subpatchPositions.end() ? member.position : saved->second;
  }
  std::stable_sort(groups.begin(), groups.end(),
                   [&](const PanelModuleGroup& a, const PanelModuleGroup& b) {
                     const auto& left = positions.at(a.id);
                     const auto& right = positions.at(b.id);
                     return left.y == right.y ? left.x < right.x
                                              : left.y < right.y;
                   });
  customization.order.orderAndAppend(groups, [](const PanelModuleGroup& g) {
    return PanelKey(g.id, PanelKey::Block);
  });
  return groups;
}
void layoutGroupedControls(
    const std::vector<widget::Widget*>& knobs,
    const std::vector<widget::Widget*>& inputs,
    const std::vector<widget::Widget*>& outputs,
    const std::map<widget::Widget*, std::pair<std::string, std::string>>&
        names) {
  auto groups = panelModuleGroups(
      knobs, groupPortsByModule ? inputs : std::vector<widget::Widget*>{},
      groupPortsByModule ? outputs : std::vector<widget::Widget*>{});
  std::vector<ModuleGroupCount> counts;
  for (const auto& g : groups) {
    ModuleGroupCount c;
    c.params = g.params.size();
    c.inputs = g.inputs.size();
    c.outputs = g.outputs.size();
    counts.push_back(c);
  }
  float minimum = 45, groupTop = 0, groupBottom = 0;
  CompactPanelLayout portPlan;
  auto fits = [&](float width) {
    float ownBottom =
        headerLayout(width, module ? members.size() : browserMemberCount,
                     int(sequence.steps.size()), controlsHidden)
            .height +
        4 + tinyOwnHeight(width, controlsHidden);
    groupTop = ownBottom + 8;
    groupBottom = 374;
    if (!groupPortsByModule) {
      portPlan = compactPanelLayout(width, 368 - ownBottom, knobs.size(),
                                    inputs.size(), outputs.size());
      groupBottom = 368 - portPlan.portHeight - 8;
      if (!portPlan.fits) return false;
    }
    return !moduleGroupLayout(counts, width - 20, groupBottom - groupTop - 8)
                .empty();
  };
  while (minimum < 30000 && !fits(minimum)) minimum += 15;
  float width = std::max(minimum, std::ceil(requestedWidth / 15) * 15);
  while (width < 30000 && !fits(width)) width += 15;
  bool changed = box.size.x != width;
  box.size.x = width;
  lastLayoutWidth = width;
  layoutTier = width < 210 ? 0 : 2;
  jacksOnly = width < 210;
  if (auto* m = getModule<Module>()) m->panelWidth.store(requestedWidth);
  leftHandle->minWidth = rightHandle->minWidth = minimum;
  rightHandle->box.pos.x = width - rightHandle->box.size.x;
  controlLabels.clear();
  headings.clear();
  responsive = ResponsiveLayout();
  responsive.width = width;
  float ownTop = layoutHeaderControls(width) + 4;
  layoutOwnControls(width, ownTop);
  frame->box = Rect(Vec(6, groupTop), Vec(width - 12, groupBottom - groupTop));
  frame->visible = controls->visible;
  inputFrame->visible = outputFrame->visible = false;
  if (!groupPortsByModule) {
    float y = 368 - portPlan.portHeight;
    layoutPortBlock(
        inputs, inputFrame,
        Rect(Vec(6, y), Vec(portPlan.inputWidth, portPlan.inputHeight)));
    if (!portPlan.beside && !inputs.empty()) y += portPlan.inputHeight + 8;
    layoutPortBlock(
        outputs, outputFrame,
        Rect(Vec(portPlan.beside ? width - 6 - portPlan.outputWidth : 6, y),
             Vec(portPlan.outputWidth, portPlan.outputHeight)));
  }
  finishFrames();
  // Measure the area laid out by finishFrames without drawing a backing.
  // Each member block owns its border and content inset. Do not inset the
  // entire group a second time inside the hidden backing frame.
  Rect body = frame->box;
  frame->visible = false;
  auto cells = moduleGroupLayout(counts, body.size.x, body.size.y);
  std::vector<PortBlockLayout> portBlocks;
  if (!groupPortsByModule) {
    portBlocks.push_back({inputs, inputFrame, portPlan.inputColumns, false});
    portBlocks.push_back({outputs, outputFrame, portPlan.outputColumns, true});
  }
  for (auto* frames : {&memberFrames, &memberInputFrames, &memberOutputFrames})
    while (frames->size() < groups.size()) {
      auto* block = new PackedPanelBlock;
      block->configure(Rect(), 2, 1, 811, nvgRGB(204, 204, 204));
      block->visible = false;
      // Parameter/module backgrounds go behind both the shared jack sections
      // and per-module output faces, even when more groups are added later.
      addChildBelow(block, frames == &memberFrames
                               ? static_cast<widget::Widget*>(inputFrame)
                               : controls);
      frames->push_back(block);
    }
  for (size_t i = 0; i < groups.size() && i < cells.size(); ++i) {
    auto& g = groups[i];
    auto c = cells[i];
    Rect region(body.pos + Vec(c.x, c.y), Vec(c.width, c.height));
    auto portLayout =
        modulePortLayout(g.inputs.size(), g.outputs.size(), c.width);
    float portBudget =
        std::max(0.f, c.height - (g.params.empty() ? 30.f : 50.f));
    for (float rowHeight : {32.f, 24.f, 20.f}) {
      if (portLayout.height <= portBudget) break;
      portLayout = modulePortLayout(g.inputs.size(), g.outputs.size(), c.width,
                                    rowHeight);
    }
    float portHeight = portLayout.height;
    // With no parameters, let the jack faces fill everything below the title.
    if (g.params.empty() && portHeight > 0) portHeight = portBudget;
    auto* block = memberFrames[i];
    block->box = region;
    block->visible = controls->visible;
    stylePackedBlock(block, unsigned(i) + 20, true);
    block->faceColor = frame->faceColor;
    block->paintedOutput = false;
    block->outputColor = outputFrame->faceColor;
    Rect inner = frameContent(block);
    inner.size.y = std::max(0.f, inner.size.y - portHeight);
    float titleHeight = std::min(19.f, std::max(12.f, inner.size.y * .18f));
    if (g.params.empty()) titleHeight = inner.size.y;
    LabelKey title{g.id, moduleHeadingLabel, 0};
    controlLabels.push_back(
        {Vec(inner.getCenter().x, inner.pos.y), inner.size.x,
         controlLabel(title, memberName(g.id)), false, NVG_ALIGN_CENTER, 14,
         titleHeight, true, bool(customization.labels.count(title))});
    controlLabels.back().targets = {title};
    controlLabels.back().abbreviation = memberName(g.id, true);
    inner.pos.y += titleHeight + 2;
    inner.size.y = std::max(0.f, inner.size.y - titleHeight - 2);
    groupedSections[0].push_back({region, region, g.id});
    if (!g.params.empty())
      layoutMappedParameters(g.params, names, inner.pos.y, inner.getBottom(),
                             &inner);
    for (int kind = 0; kind < 2; ++kind) {
      const auto& jacks = kind ? g.outputs : g.inputs;
      auto* portBlock = kind ? memberOutputFrames[i] : memberInputFrames[i];
      if (jacks.empty()) continue;
      auto cell = kind ? portLayout.output : portLayout.input;
      float scaleY = portHeight / portLayout.height;
      portBlock->box = Rect(
          region.pos + Vec(cell.x, c.height - portHeight + cell.y * scaleY),
          Vec(cell.width, cell.height * scaleY));
      // Both frames only measure jack/caption placement. The output color is
      // painted onto the module's existing face and perspective walls.
      portBlock->visible = false;
      if (kind) {
        block->paintedOutput = true;
        block->outputStart = portBlock->box.pos - region.pos;
      }
      stylePackedBlock(portBlock, 100 + unsigned(i) * 2 + kind, true);
      portBlock->faceColor =
          kind ? outputFrame->faceColor : inputFrame->faceColor;
      portBlocks.push_back(
          {jacks, portBlock,
           kind ? portLayout.outputColumns : portLayout.inputColumns,
           kind != 0});
      groupedSections[kind + 1].push_back({portBlock->box, region, g.id});
    }
  }
  layoutPanelPorts(portBlocks, names);
  if (changed && !resizingPanel && !ejecting && !editSession &&
      parent == homeRack->getModuleContainer())
    homeRack->setModulePosForce(this, box.pos);
}
