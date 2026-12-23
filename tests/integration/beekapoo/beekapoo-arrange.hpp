#pragma once
template <class Add, class Require>
void testBeekArrange(const std::string& output, float scale, Add add,
                     Require require, plugin::Model* gainModel) {
  using K = beekapoo::PanelKey;
  auto* rack = APP->scene->rack;
  rack->clear();
  APP->history->clear();
  auto* a = add(gainModel, Vec());
  auto* b = add(gainModel, Vec(150, 0));
  auto* owner =
      static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(420, 0)));
  rack->select(a, true);
  rack->select(b, true);
  owner->collapse();
  auto x = a->module->id, y = b->module->id;
  for (int i : {3, 0, 1}) owner->exposeParameter(x, i);
  owner->exposeParameter(y, 2);
  for (int i : {0, 1}) {
    owner->expose(a, a->getInput(i));
    owner->expose(b, b->getOutput(i));
  }
  owner->requestedWidth = 330;
  owner->arrangeByModule = owner->groupPortsByModule = true;
  owner->layoutControls();
  owner->saveGroup();
  owner->step();
  auto key = [&](int code) {
    widget::EventContext ctx;
    widget::Widget::HoverKeyEvent e;
    e.context = &ctx;
    e.action = GLFW_PRESS;
    e.mods = 0;
    e.key = code;
    if (owner->editSession)
      owner->editSession->onHoverKey(e);
    else
      owner->onHoverKey(e);
  };
  auto click = [&](Vec pos, int action) {
    widget::EventContext ctx;
    widget::Widget::ButtonEvent e;
    e.context = &ctx;
    e.action = action;
    e.mods = 0;
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.pos = pos;
    owner->onButton(e);
  };
  auto box = [&](K k) {
    for (auto& s : owner->arrangeSlots)
      if (s.key == k) return s.box;
    require(false, "Missing arrangement slot");
    return Rect();
  };
  auto start = [&](K k) {
    auto r = box(k);
    click(k.kind == K::Block ? r.pos + Vec(6, 7) : r.getCenter(), GLFW_PRESS);
    require(owner->arrangeFrom >= 0 &&
                owner->arrangeSlots[owner->arrangeFrom].key == k,
            "Drag targets source control");
    const auto& opening = owner->arrangeOpening;
    require(opening.size.x >= r.size.x && opening.size.y >= r.size.y,
            "A lifted control keeps at least its original cutout size");
    if (k.kind != K::Param)
      require(opening.size == r.size, "Only parameter openings grow");
    else
      require(std::abs(opening.getBottom() - r.getBottom()) < .001f,
              "Larger holes leave room for captions");
  };
  auto before = [&](K k) {
    auto r = box(k);
    return r.getCenter() - Vec(r.size.x * .32f, 0);
  };
  auto move = [&](K k, K t) {
    start(k);
    click(before(t), GLFW_RELEASE);
  };
  key(GLFW_KEY_A);
  require(owner->arranging && owner->customization.order.saved.empty(),
          "Arrange starts automatic");
  for (auto& slot : owner->arrangeSlots) {
    owner->updateSectionAddButtons(slot.box.getCenter());
    for (int i = 0; i < 3; i++)
      require(!owner->sectionAddButtons[i]->visible &&
                  !owner->sectionRemoveButtons[i]->visible &&
                  !owner->sectionRerollButtons[i]->visible,
              "No hover exposure buttons while arranging");
  }
  K first(x, K::Param, 0), last(x, K::Param, 3);
  start(last);
  key(GLFW_KEY_ESCAPE);
  click(before(first), GLFW_RELEASE);
  move(last, K(y, K::Param, 2));
  require(owner->customization.order.saved.empty(),
          "Cancel and invalid drops keep automatic order");
  start(last);
  click(box(first).getCenter(), GLFW_RELEASE);
  require(owner->customization.order.saved ==
              std::vector<K>({last, K(x, K::Param, 1), first}),
          "Center drop exchanges only the two parameters");
  APP->history->undo();
  owner->step();
  require(owner->customization.order.saved.empty(),
          "Undo swap restores automatic order");
  if (!owner->arranging) owner->toggleArrange();
  start(last);
  Vec gap = box(first).getCenter() - Vec(box(first).size.x * .5f + 8, 0);
  widget::Widget::DragMoveEvent drag;
  drag.mouseDelta = (gap - owner->arrangePointer) * owner->getAbsoluteZoom();
  owner->arrangeDrag->onDragMove(drag);
  require(owner->arrangeOver >= 0 &&
              owner->arrangeSlots[owner->arrangeOver].key == first &&
              owner->placement == beekapoo::PanelOrder::Drop::Before,
          "Pointer follows drag into the gap next to a control");
  auto* parent = owner->parent;
  auto pos = owner->box.pos;
  parent->removeChild(owner);
  owner->box.pos = Vec();
  capture(owner, output + "/arrange.png", scale, false);
  owner->cancelPanelDrag();
  start(first);
  owner->aimArrangement(box(last).getCenter() + Vec(27, -6));
  capture(owner, output + "/arrange-knob.png", scale, false);
  owner->aimArrangement(box(last).getCenter());
  capture(owner, output + "/arrange-swap.png", scale, false);
  owner->cancelPanelDrag();
  start(K(x, K::Block));
  owner->aimArrangement(box(K(y, K::Block)).getCenter());
  require(owner->placement == beekapoo::PanelOrder::Drop::Swap,
          "Center of another module swaps blocks");
  capture(owner, output + "/arrange-block.png", scale, false);
  widget::Widget mounted;
  mounted.box.size = owner->box.size;
  auto* rails = new app::RailWidget;
  rails->box.size = mounted.box.size;
  mounted.addChild(rails);
  rails->step();
  mounted.addChild(owner);
  capture(&mounted, output + "/arrange-rails.png", scale, false);
  mounted.removeChild(owner);
  owner->cancelPanelDrag();
  start(last);
  owner->aimArrangement(gap);
  owner->box.pos = pos;
  parent->addChild(owner);
  click(gap, GLFW_RELEASE);
  require(owner->customization.order.saved.size() == 3 &&
              owner->customization.order.saved.front() == last,
          "Only dragged list is customized");
  APP->history->undo();
  owner->step();
  require(owner->customization.order.saved.empty(),
          "Undo restores automatic order");
  APP->history->redo();
  owner->step();
  require(owner->customization.order.saved.size() == 3 &&
              owner->customization.order.saved.front() == last,
          "Redo restores control order");
  if (!owner->arranging) owner->toggleArrange();
  auto* source = owner->find(x);
  owner->toggleParameter(source->getParam(3));
  owner->toggleParameter(source->getParam(3));
  owner->toggleParameter(source->getParam(5));
  owner->toggleParameter(source->getParam(2));
  std::vector<int> ids;
  for (auto& slot : owner->arrangeSlots)
    if (slot.key.sameList(first)) ids.push_back(slot.key.index);
  require(ids == std::vector<int>({3, 0, 1, 5, 2}),
          "Re-exposed controls retain order and new controls append");
  start(K(y, K::Block));
  click(box(K(x, K::Block)).getCenter(), GLFW_RELEASE);
  require(owner->groupedSections[0].front().memberId == y, "Reorder blocks");
  move(K(x, K::Input, 1), K(x, K::Input, 0));
  move(K(y, K::Output, 1), K(y, K::Output, 0));
  require(owner->customization.order.saved.size() == 11, "Separate jack lists");
  owner->requestedWidth = 240;
  owner->layoutControls();
  require(owner->groupedSections[0].front().memberId == y,
          "Resize preserves order");
  key(GLFW_KEY_ESCAPE);
  owner->editSubpatch();
  owner->step();
  key(GLFW_KEY_A);
  require(owner->arranging, "Edit mode supports arranging");
  auto* session =
      static_cast<beekapoo::RackEditSession*>(owner->editSession.get());
  session->layoutToolbar(900);
  require(!session->exposeButton->visible, "Hide Expose while arranging");
  move(first, last);
  require(owner->customization.order.saved.front() == first,
          "Reorder in edit mode");
  key(GLFW_KEY_ESCAPE);
  require(!owner->arranging && owner->editSession, "Escape stays in edit mode");
  session->layoutToolbar(900);
  require(session->exposeButton->visible, "Restore Expose after arranging");
  session->finish(true);
  owner->groupPortsByModule = false;
  owner->layoutControls();
  owner->saveGroup();
  key(GLFW_KEY_A);
  move(K(x, K::CommonInput, 1), K(x, K::CommonInput, 0));
  auto saved = owner->customization.order.saved;
  require(saved.size() == 13, "Shared jack order independent of grouped jacks");
  owner->resetPanelOrder();
  require(owner->customization.order.saved.empty(), "Reset all lists");
  APP->history->undo();
  owner->step();
  require(owner->customization.order.saved == saved,
          "Undo reset restores all orders");
  if (owner->arranging) owner->toggleArrange();
  owner->duplicateAction(false);
  owner->step();
  beekapoo::Beekapoo* copy = nullptr;
  for (auto* w : rack->getModules())
    if (w != owner && dynamic_cast<beekapoo::Beekapoo*>(w))
      copy = static_cast<beekapoo::Beekapoo*>(w);
  require(copy, "Duplicate creates another Beekapoo");
  copy->step();
  auto& copied = copy->customization.order.saved;
  require(copied.size() == saved.size(), "Duplicate retains all order entries");
  std::map<int64_t, int64_t> remap;
  for (size_t i = 0; i < saved.size(); ++i) {
    auto expected = saved[i];
    expected.module =
        remap.emplace(expected.module, copied[i].module).first->second;
    require(copied[i] == expected &&
                copy->contains(APP->engine->getModule(expected.module)) &&
                expected.module != x && expected.module != y,
            "Duplicate remaps stable identities and keeps every list in order");
  }
  require(remap.size() == 2 && remap[x] != remap[y],
          "Duplicated members stay distinct");
  auto addToBlock = [&](int64_t id) {
    owner->updateSectionAddButtons(Vec(-1, -1));
    for (auto& section : owner->groupedSections[0])
      if (section.memberId == id)
        owner->updateSectionAddButtons(section.hit.getCenter());
    auto* plus = owner->sectionAddButtons[0];
    require(plus->visible && owner->hoveredGroupMember == id,
            "Hover the requested parameter block");
    owner->updateSectionAddButtons(plus->box.getCenter());
    plus->action();
  };
  auto beforeAdd = owner->parameters.size();
  addToBlock(y);
  require(owner->parameters.size() == beforeAdd + 1 &&
              owner->parameters.back().id == y,
          "Parameter plus targets its own module");
  auto remaining = owner->sectionCandidates(true, x);
  for (auto* param : remaining.parameters)
    owner->exposeParameter(x, param->paramId);
  require(!owner->sectionCandidates(true, y).parameters.empty(),
          "Another module still has spare parameters");
  beforeAdd = owner->parameters.size();
  addToBlock(x);
  require(owner->parameters.size() == beforeAdd,
          "An exhausted module never adds a parameter from another block");
  rack->clear();
  APP->history->clear();
}
