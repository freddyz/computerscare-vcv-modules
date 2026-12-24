// Included inside Beekapoo. Keep the drag target alive across panel reflows.
// A drop changes only display order, never a source widget or cable mapping.
struct ArrangeSlot {
  PanelKey key;
  Rect box;
  WeakPtr<widget::Widget> face;
};
std::vector<ArrangeSlot> arrangeSlots;
struct ArrangeCursor {
  // GLFW maps the move cursor to NSCursor.closedHandCursor on macOS.
#ifdef GLFW_RESIZE_ALL_CURSOR
  static constexpr int moveShape = GLFW_RESIZE_ALL_CURSOR;
#else
  static constexpr int moveShape = GLFW_HAND_CURSOR;
#endif
  std::unique_ptr<GLFWcursor, decltype(&glfwDestroyCursor)> handle{
      nullptr, glfwDestroyCursor};
  int shape = 0;
  void set(int next = 0) {
    if (shape == next) return;
    handle.reset();
    shape = 0;
    if (!next || !APP || !APP->window || !APP->window->win) return;
    handle.reset(glfwCreateStandardCursor(next));
    if (handle) {
      shape = next;
      glfwSetCursor(APP->window->win, handle.get());
    }
  }
};
ArrangeCursor arrangeCursor;
void onContextDestroy(const ContextDestroyEvent& e) override {
  arrangeCursor.set();
  ModuleWidget::onContextDestroy(e);
}
bool arranging = false;
int arrangeFrom = -1, arrangeOver = -1;
using Drop = PanelOrder::Drop;
Drop placement = Drop::Before;
Vec arrangePointer, captionPress;
int hoveredCaption = -1;
int editingCaption() const;
bool highlightsSource(LabelKey key) const;
std::string renameSource(int64_t id) {
  auto* w = find(id);
  auto* plugin = w && w->model ? w->model->plugin : nullptr;
  auto brand = plugin ? plugin->getBrand() : "";
  return brand.empty() ? memberName(id) : brand + "/" + memberName(id);
}
std::vector<LabelKey> pressedCaption;
Rect arrangeOpening;

void paintArrangeSnapshot(const DrawArgs& args);
struct ArrangeDrag : widget::FramebufferWidget {
  struct Surface : widget::Widget {
    ArrangeDrag* drag;
    void draw(const DrawArgs& args) override {
      drag->owner->paintArrangeSnapshot(args);
    }
  };
  Surface* surface = new Surface;
  bool ready = false;
  ArrangeDrag() {
    surface->drag = this;
    addChild(surface);
  }
  // Only render explicitly. Rack still owns the framebuffer's context lifetime.
  void draw(const DrawArgs&) override {}
  void drawLayer(const DrawArgs&, int) override {}
  void onContextDestroy(const ContextDestroyEvent& e) override {
    ready = false;
    widget::FramebufferWidget::onContextDestroy(e);
  }
  Beekapoo* owner = nullptr;
  void onDragMove(const DragMoveEvent& e) override {
    owner->aimArrangement(owner->arrangePointer +
                          e.mouseDelta / owner->getAbsoluteZoom());
    if (owner->arrangeFrom >= 0 && owner->pressedCaption.empty())
      owner->arrangeCursor.set(ArrangeCursor::moveShape);
  }
  void onDragEnd(const DragEndEvent&) override { owner->cancelPanelDrag(); }
};
ArrangeDrag* arrangeDrag = nullptr;
void cancelPanelDrag() {
  arrangeCursor.set();
  hoveredCaption = -1;
  pressedCaption.clear();
  arrangeFrom = arrangeOver = -1;
}

void toggleArrange() {
  if (!module) return;
  cancelPanelDrag();
  arranging = !arranging;
  if (arranging) {
    setFrontLockMode(false);
    updateSectionAddButtons(Vec(-1, -1));
    releaseButtonKeys();
  }
  layoutControls();
}

int panelArrangement() const {
  return customization.custom.active ? 3
         : groupPortsByModule        ? 2
         : arrangeByModule           ? 1
                                     : 0;
}
void seedCustomBlocks() {
  auto& custom = customization.custom;
  for (auto it = customization.looks.overrides.begin();
       it != customization.looks.overrides.end();)
    if (it->first.kind == customHeadingLabel)
      it = customization.looks.overrides.erase(it);
    else
      ++it;
  custom = CustomLayout{};
  std::vector<widget::Widget*> knobs;
  std::map<widget::Widget*, PanelKey> keys;
  for (auto& p : parameters) {
    keys[p.knob] = {p.id, PanelKey::Param, p.paramId};
    knobs.push_back(p.knob);
  }
  std::sort(knobs.begin(), knobs.end(),
            [&](widget::Widget* a, widget::Widget* b) {
              return keys.at(a) < keys.at(b);
            });
  customization.order.orderAndAppend(
      knobs, [&](widget::Widget* w) { return keys.at(w); });
  for (auto& g : panelModuleGroups(knobs, {}, {})) {
    auto& b = custom.add(
        controlLabel({g.id, moduleHeadingLabel, 0}, memberName(g.id)));
    for (auto* item : g.params) b.params.push_back(keys.at(item));
  }
}
void setPanelArrangement(int mode, bool reset = false) {
  if (mode == panelArrangement() && !reset) return;
  auto* action = beginAction("arrange Beek panel");
  cancelPanelDrag();
  arrangeByModule = mode != 0;
  groupPortsByModule = mode == 2;
  if (mode == 3 && (reset || customization.custom.blocks.empty()))
    seedCustomBlocks();
  customization.custom.active = mode == 3;
  layoutControls();
  saveGroup();
  finishAction(action);
}
void appendArrangementMenu(ui::Menu* menu) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(
      createSubmenuItem("Panel arrangement", "", [live](ui::Menu* sub) {
        static const char* const modes[] = {"By control type",
                                            "Parameters by module",
                                            "All controls by module", "Custom"};
        for (int mode = 0; mode < 4; ++mode)
          sub->addChild(createCheckMenuItem(
              modes[mode], "",
              [live, mode] { return live && live->panelArrangement() == mode; },
              [live, mode] {
                if (live) live->setPanelArrangement(mode);
              }));
        sub->addChild(new ui::MenuSeparator);
        sub->addChild(createMenuItem("Repack blocks", "", [live] {
          if (live) live->repackBlocks();
        }));
        if (live && live->customization.custom.active) {
          sub->addChild(createMenuItem("Reset custom layout", "", [live] {
            if (live) live->setPanelArrangement(3, true);
          }));
        }
      }));
}
void repackBlocks() {
  auto* action = beginAction("repack Beekapoo blocks");
  geometry() = PanelGeometry{};
  previousModuleFaces = {};
  previousParamCenters.clear();
  if (customization.custom.active) customization.custom.bounds = BlockBounds{};
  layoutControls();
  saveGroup();
  finishAction(action);
}
void resetPanelOrder() {
  previousModuleFaces = {};
  previousParamCenters.clear();
  if (customization.order.saved.empty()) return;
  auto* action = beginAction("reset Beekapoo panel order");
  customization.order.saved.clear();
  layoutControls();
  saveGroup();
  finishAction(action);
}

void appendArrangeMenu(ui::Menu* menu) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(createMenuItem(
      arranging ? "Finish Arrange/Rename" : "Arrange/Rename",
      panelShortcutsDisabled() ? "" : "[A]",
      [live] {
        if (live) live->toggleArrange();
      },
      members.empty()));
  if (!customization.custom.active && !customization.order.saved.empty())
    menu->addChild(createMenuItem("Reset panel order", "", [live] {
      if (live) live->resetPanelOrder();
    }));
}

// Bridge only the space directly between a knob and its caption. The
// surrounding blank panel remains available for moving the module.
void linkArrangeCaptions() {
  std::map<PanelKey, int> slots;
  for (int i = 0; i < int(arrangeSlots.size()); ++i)
    if (arrangeSlots[i].key.isParam())
      slots.emplace(arrangeSlots[i].key.source(), i);
  for (auto& label : controlLabels) {
    if (label.targets.size() != 1 || label.targets.front().kind != 0) continue;
    const auto& k = label.targets.front();
    auto found = slots.find(PanelKey(k.module, PanelKey::Param, k.index));
    if (found != slots.end()) label.paramSlot = found->second;
  }
}

bool hitsCaption(const ControlLabel& label, Vec pos) const {
  if (label.targets.empty()) return false;
  auto r = label.renameBounds();
  if (r.contains(pos)) return true;
  if (label.paramSlot < 0 || label.paramSlot >= int(arrangeSlots.size()))
    return false;
  auto knob = arrangeSlots[label.paramSlot].box;
  return pos.y >= knob.getBottom() && pos.y < r.pos.y &&
         pos.x >= std::max(knob.pos.x, r.pos.x) &&
         pos.x <= std::min(knob.getRight(), r.getRight());
}

bool customParamDrag() const {
  return customization.custom.active && arrangeFrom >= 0 &&
         pressedCaption.empty() && arrangeSlots[arrangeFrom].key.isParam();
}
bool acceptsDrop(PanelKey to) const {
  auto from = arrangeSlots[arrangeFrom].key;
  return from.sameList(to) ||
         (customParamDrag() && (to.isParam() || to.kind == PanelKey::Block));
}
void moveCustom(PanelKey from, PanelKey to, Drop drop, bool create = false) {
  if (!customization.custom.active) return;
  auto next = customization.custom;
  if (create) to = PanelKey(next.add().id, PanelKey::Block);
  if (!next.move(from, to, drop)) return;
  auto* action = beginAction(create ? "create Beekapoo block"
                                    : "rearrange Beekapoo blocks");
  customization.custom = std::move(next);
  layoutControls();
  saveGroup();
  finishAction(action);
}
void aimArrangement(Vec pos) {
  if (!pressedCaption.empty() &&
      (pos - captionPress).norm() * getAbsoluteZoom() > 4.f)
    pressedCaption.clear();
  hoveredCaption = -1;
  if (arrangeFrom < 0 || !pressedCaption.empty()) {
    for (int i = 0; i < int(controlLabels.size()); ++i) {
      const auto& label = controlLabels[i];
      if (hitsCaption(label, pos)) {
        hoveredCaption = i;
        break;
      }
    }
  }
  arrangePointer = pos;
  arrangeOver = -1;
  if (!Rect(Vec(), box.size).contains(pos)) return;
  if (hoveredCaption >= 0 && controlLabels[hoveredCaption].paramSlot >= 0) {
    arrangeOver = controlLabels[hoveredCaption].paramSlot;
    return;
  }
  if (customParamDrag() && newBlockBox().contains(pos)) return;
  // Allow near misses around small jacks without crossing a section boundary.
  float nearest = 18.f;
  for (int i = int(arrangeSlots.size()) - 1; i >= 0; --i) {
    const auto& slot = arrangeSlots[i];
    if (!slot.box.contains(pos)) {
      if (arrangeFrom < 0 || slot.key.kind == PanelKey::Block) continue;
      auto center = slot.box.getCenter();
      float dx =
          std::max(0.f, std::abs(pos.x - center.x) - slot.box.size.x * .5f);
      float dy =
          std::max(0.f, std::abs(pos.y - center.y) - slot.box.size.y * .5f);
      float distance = std::hypot(dx, dy);
      if (distance >= nearest || !acceptsDrop(slot.key)) continue;
      nearest = distance;
      arrangeOver = i;
      continue;
    }
    if (arrangeFrom >= 0 && !acceptsDrop(slot.key)) {
      if (slot.key.kind != PanelKey::Block &&
          arrangeSlots[arrangeFrom].key.kind != PanelKey::Block) {
        arrangeOver = -1;
        return;
      }
      continue;
    }
    if (customParamDrag() && slot.key.kind == PanelKey::Block) {
      if (arrangeOver < 0 &&
          customization.custom.owner(arrangeSlots[arrangeFrom].key) !=
              slot.key.module) {
        arrangeOver = i;
        placement = Drop::After;
        return;
      }
      break;
    }
    arrangeOver = i;
    break;
  }
  if (arrangeOver < 0) return;
  auto r = arrangeSlots[arrangeOver].box;
  float dx = pos.x - r.getCenter().x;
  // Only a direct hit swaps. Gaps and the outside quarters insert.
  if (r.contains(pos) && std::abs(dx) < r.size.x * .25f)
    placement = Drop::Swap;
  else
    placement =
        (std::abs(dx) < r.size.x * .18f ? arrangeFrom < arrangeOver : dx > 0)
            ? Drop::After
            : Drop::Before;
}

void dropArrangement(Vec pos) {
  if (arrangeFrom < 0) return;
  aimArrangement(pos);
  if (customParamDrag() && newBlockBox().contains(pos)) {
    moveCustom(arrangeSlots[arrangeFrom].key, {}, Drop::After, true);
  } else if (arrangeOver >= 0) {
    auto from = arrangeSlots[arrangeFrom].key;
    auto to = arrangeSlots[arrangeOver].key;
    if (customization.custom.active &&
        (from.isParam() || from.kind == PanelKey::Block)) {
      moveCustom(from, to, placement);
      cancelPanelDrag();
      return;
    }
    std::vector<PanelKey> visible;
    for (auto& slot : arrangeSlots)
      if (slot.key.sameList(from)) visible.push_back(slot.key);
    auto next = customization.order;
    if (next.move(visible, from, to, placement)) {
      auto* action =
          beginAction(placement == Drop::Swap ? "swap Beekapoo panel items"
                                              : "reorder Beekapoo panel");
      customization.order = std::move(next);
      layoutControls();
      saveGroup();
      finishAction(action);
    }
  }
  cancelPanelDrag();
}

int controlSize(LabelKey key) const { return customization.sizeFor(key); }
void setControlSize(const std::vector<LabelKey>& keys, int size) {
  if (size < AutoSize || size > HugeSize) return;
  GroupHistory* action = nullptr;
  for (auto key : keys) {
    if (key.kind != 0 || controlSize(key) == size || !find(key.module))
      continue;
    if (!action) action = beginAction("resize Beekapoo control");
    if (size == AutoSize)
      customization.sizes.erase(key);
    else
      customization.sizes[key] = size;
  }
  if (!action) return;
  layoutControls();
  saveGroup();
  finishAction(action);
}
void appendSizeMenu(ui::Menu* menu, LabelKey key) {
  WeakPtr<Beekapoo> live = this;
  menu->addChild(createSubmenuItem(
      "Size", controlSizeName(controlSize(key)), [live, key](ui::Menu* sub) {
        for (int i = AutoSize; i <= HugeSize; ++i) {
          if (i == SmallSize) sub->addChild(new ui::MenuSeparator);
          sub->addChild(createCheckMenuItem(
              controlSizeName(i), "",
              [live, key, i] { return live && live->controlSize(key) == i; },
              [live, key, i] {
                if (live) live->setControlSize({key}, i);
              }));
        }
      }));
}
void editEmptyBlock(int64_t id = -1) {
  auto& custom = customization.custom;
  if (!custom.active) return;
  auto* block = custom.find(id);
  if (id >= 0 && (!block || !block->placeholder)) return;
  auto* action = beginAction(id < 0 ? "add empty Beekapoo block"
                                    : "remove empty Beekapoo block");
  if (id < 0)
    custom.add().placeholder = true;
  else {
    block->placeholder = false;
    custom.prune();
  }
  layoutControls();
  saveGroup();
  finishAction(action);
}
void arrangeButton(const ButtonEvent& e) {
  if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
    cancelPanelDrag();
    aimArrangement(e.pos);
    auto* menu = createMenu();
    if (arrangeOver >= 0 && arrangeSlots[arrangeOver].key.isParam()) {
      auto k = arrangeSlots[arrangeOver].key;
      appendSizeMenu(menu, {k.module, 0, k.index});
    }
    if (arrangeOver >= 0) {
      auto k = arrangeSlots[arrangeOver].key;
      if (k.isParam() || k.kind == PanelKey::Block) {
        WeakPtr<Beekapoo> live = this;
        LabelKey target{
            k.module,
            k.isParam() ? 0
                        : (customization.custom.active ? customHeadingLabel
                                                       : moduleHeadingLabel),
            k.isParam() ? k.index : 0};
        menu->addChild(createMenuItem(
            k.isParam() ? "Customize control" : "Customize block", "",
            [live, target] {
              if (live) live->editCaption({target});
            }));
      }
    }
    if (customization.custom.active && arrangeOver >= 0 &&
        arrangeSlots[arrangeOver].key.isParam()) {
      auto key = arrangeSlots[arrangeOver].key;
      WeakPtr<Beekapoo> live = this;
      menu->addChild(createMenuItem("Move to new block", "", [live, key] {
        if (live) live->moveCustom(key, {}, Drop::After, true);
      }));
    }
    if (customization.custom.active && arrangeOver >= 0 &&
        arrangeSlots[arrangeOver].key.kind == PanelKey::Block) {
      auto id = arrangeSlots[arrangeOver].key.module;
      auto* b = customization.custom.find(id);
      if (b && b->placeholder) {
        WeakPtr<Beekapoo> live = this;
        menu->addChild(createMenuItem("Remove empty block", "", [live, id] {
          if (live) live->editEmptyBlock(id);
        }));
      }
    }
    appendArrangeMenu(menu);
    appendArrangementMenu(menu);
  } else if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
    if (e.action == GLFW_RELEASE) {
      if (!pressedCaption.empty() &&
          (e.pos - captionPress).norm() * getAbsoluteZoom() <= 4.f) {
        auto keys = std::move(pressedCaption);
        cancelPanelDrag();
        editCaption(std::move(keys));
      } else {
        dropArrangement(e.pos);
        pressedCaption.clear();
      }
    } else if (e.action == GLFW_PRESS) {
      if (customization.custom.active && newBlockBox().contains(e.pos))
        editEmptyBlock();
      else if (arrangeEditBox().contains(e.pos))
        editSubpatch();
      else if (modeDoneBox().contains(e.pos))
        toggleArrange();
      else {
        aimArrangement(e.pos);
        if (hoveredCaption >= 0) {
          captionPress = e.pos;
          pressedCaption = controlLabels[hoveredCaption].targets;
        }
        arrangeFrom = arrangeOver;
        if (arrangeFrom < 0 && !pressedCaption.empty()) {
          e.consume(arrangeDrag);
          return;
        }
        if (arrangeFrom >= 0) {
          arrangeOpening = openingFor(arrangeSlots[arrangeFrom]);
          arrangeDrag->ready = false;
          arrangeDrag->setDirty();
          e.consume(arrangeDrag);
          return;
        }
      }
    }
  }
  e.consume(nullptr);
}

bool arrangeKey(const HoverKeyEvent& e) {
  if (!module || keyboardBlocked() || (e.mods & RACK_MOD_MASK)) return false;
  if (e.key == GLFW_KEY_ESCAPE && arranging) {
    if (e.action == GLFW_PRESS) {
      if (arrangeFrom >= 0)
        cancelPanelDrag();
      else
        toggleArrange();
    }
    return true;
  }
  if (arranging && !editSession && e.key == GLFW_KEY_E &&
      !panelShortcutsDisabled()) {
    if (e.action == GLFW_PRESS && arrangeFrom < 0) editSubpatch();
    return true;
  }
  if (e.key != GLFW_KEY_A || (!editSession && panelShortcutsDisabled()) ||
      members.empty())
    return false;
  if (e.action == GLFW_PRESS) toggleArrange();
  return true;
}

#include "Beekapoo/drawing/BeekapooArrangeDrawing.hpp"
