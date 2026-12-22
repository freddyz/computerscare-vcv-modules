#pragma once
template<class Add, class Require>
void testBeekEditLifecycle(Add add, Require require) {
  auto* rack = APP->scene->rack;
  APP->scene->box.size = Vec(1200, 740);
  APP->scene->rackScroll->box = Rect(Vec(0, 30), Vec(1200, 710));
  APP->scene->rackScroll->setZoom(1.f);
  APP->scene->rackScroll->setGridOffset(Vec());
  // Native Delete destroys the widget immediately. Done/Escape may run
  // before the ordinary membership cleanup on the following frame.
  for (bool escape : {false, true}) {
    rack->clear(); APP->history->clear();
    auto* host = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, RACK_OFFSET));
    auto* child = add(plugin::getModel("Fundamental", "VCO"), RACK_OFFSET + Vec(900, 0));
    auto* other = add(plugin::getModel("Fundamental", "VCF"), RACK_OFFSET + Vec(1200, 0));
    auto id = child->module->id;
    rack->deselectAll(); rack->select(child, true); rack->select(other, true);
    host->groupAction(true, true);
    host->editSubpatch();
    auto* edit = static_cast<beekapoo::RackEditSession*>(host->editSession.get());
    rack->deselectAll();
    rack->getModule(id)->removeAction();
    if (escape) {
      widget::EventContext context; widget::Widget::HoverKeyEvent e;
      e.context = &context; e.action = GLFW_PRESS; e.key = GLFW_KEY_ESCAPE;
      edit->onHoverKey(e);
    } else edit->done->action();
    require(!host->expanded && !host->editSession && host->members.size() == 1 &&
                host->members.front().widget.get() == other && host->members.front().holder,
            "Immediate exit after native Delete must pack only the survivor");
    for (auto& param : host->parameters)
      require(param.id != id, "Deleted member must have no exposed controls");
    APP->history->undo(); host->step();
    require(host->members.size() == 2 && host->find(id), "Undo must restore deleted membership");
    APP->history->redo(); host->step();
    require(host->members.size() == 1 && !rack->getModule(id), "Redo must remove membership");
  }
  for (bool immediate : {false, true}) for (bool escape : {false, true}) {
    rack->clear(); APP->history->clear();
    auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, RACK_OFFSET));
    require(owner->generateDefaultPatch(4), "Lifecycle fixture needs a Subpatch");
    auto* outside = add(plugin::getModel("Fundamental", "LFO"), RACK_OFFSET + Vec(900, 0));
    auto outsideId = outside->module->id;
    rack->deselectAll(); rack->select(owner, true); rack->select(outside, true);
    owner->step();
    owner->addSelectionButton->action();
    require(owner->contains(outside->module), "Chomp must adopt the selected module");
    owner->editSubpatch();
    auto* session = static_cast<beekapoo::RackEditSession*>(owner->editSession.get());
    rack->deselectAll(); rack->select(rack->getModule(outsideId), true);
    if (!immediate) { owner->step(); session->step(); }
    session->removeButton->action();
    require(!owner->contains(outside->module), "Remove must release the selected member");
    if (!immediate) { owner->step(); session->step(); }
    if (escape) {
      widget::EventContext context; widget::Widget::HoverKeyEvent e;
      e.context = &context; e.action = GLFW_PRESS; e.key = GLFW_KEY_ESCAPE;
      session->onHoverKey(e);
    } else session->done->action();
    auto packed = [&] {
      require(!owner->expanded && !owner->editSession && !owner->editPreview,
              "Returning to Rack must finish the edit state");
      for (const auto& m : owner->members) {
        require(m.holder && m.holder->parent == rack->getModuleContainer() &&
                    rack->getModule(m.id) == m.holder.get() && !m.holder->visible &&
                    m.holder->box.size == Vec(RACK_GRID_WIDTH, 0) && !m.widget->visible,
                "Every retained member must remain packed after removal and movement");
        require(!rack->isSelected(m.holder.get()) && !rack->isSelected(m.widget.get()),
                "No hidden member may remain selected");
      }
      require(rack->getModule(outsideId)->visible, "Released module must stay outside");
    };
    packed();
    const auto moduleIds = APP->engine->getModuleIds();
    APP->event->setDraggedWidget(owner, GLFW_MOUSE_BUTTON_LEFT);
    require(rack->requestModulePos(owner, owner->box.pos - Vec(150, 0)), "Move owner in Rack");
    for (int frame=0; frame<4; ++frame) { owner->step(); packed(); }
    APP->event->setDraggedWidget(nullptr, GLFW_MOUSE_BUTTON_LEFT);
    APP->history->undo(); owner->step(); packed();
    APP->history->redo(); owner->step(); packed();
    require(APP->engine->getModuleIds() == moduleIds, "Move undo/redo must preserve all modules");
  }
  // Add and remove before the editor has polled its list of known modules.
  rack->clear(); APP->history->clear();
  auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, RACK_OFFSET));
  require(owner->generateDefaultPatch(4), "Lifecycle race needs a Subpatch");
  owner->editSubpatch();
  auto* session = static_cast<beekapoo::RackEditSession*>(owner->editSession.get());
  auto* outside = add(plugin::getModel("Fundamental", "LFO"), RACK_OFFSET + Vec(900, 0));
  rack->deselectAll(); rack->select(outside, true);
  owner->addSelection();
  owner->removeSelection();
  require(!owner->contains(outside->module), "Immediate remove releases the new member");
  session->step();
  require(!owner->contains(outside->module), "Editor must never readopt an explicitly released member");
  session->finish(true);
  // A merge may finish Edit, but must never leave an expanded owner without
  // its editor. Undo restores the original editing session as one action.
  owner->editSubpatch();
  auto* other = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, RACK_OFFSET + Vec(1500, 0)));
  require(other->generateDefaultPatch(3), "Merge lifecycle needs another Beek");
  auto otherId = other->module->id;
  rack->deselectAll(); rack->select(other, true);
  owner->addSelection();
  require(owner->editSession && rack->getModule(otherId), "Opening merge choices must leave Edit intact");
  auto* mergeOverlay = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
  require(mergeOverlay && !mergeOverlay->children.empty(), "Chomp should show exposure choices");
  auto* mergeMenu = dynamic_cast<ui::Menu*>(mergeOverlay->children.front());
  ui::MenuItem* keepAll = nullptr;
  for (auto* child : mergeMenu->children)
    if (auto* item = dynamic_cast<ui::MenuItem*>(child))
      if (item->text == "Keep all exposures") keepAll = item;
  require(keepAll, "Merge must offer to keep all exposures");
  keepAll->doAction();
  APP->scene->removeChild(mergeOverlay);
  delete mergeOverlay;
  require(!owner->editSession && !owner->expanded, "Chomp closing Edit must pack the surviving owner");
  for (const auto& m : owner->members)
    require(m.holder && !m.holder->visible && !rack->isSelected(m.holder.get()),
            "Merge must not release or select its surviving members");
  APP->history->undo(); owner->step();
  require(owner->editSession && owner->expanded && rack->getModule(otherId),
          "Undo merge restores the edit session and absorbed owner");
  APP->history->redo(); owner->step();
  require(!owner->editSession && !owner->expanded && !rack->getModule(otherId),
          "Redo merge returns to a packed main-rack owner");
  rack->clear(); APP->history->clear();
  std::puts("Beek edit lifecycle: chomp, remove, Done/Escape, immediate/deferred move and undo/redo passed");
}
