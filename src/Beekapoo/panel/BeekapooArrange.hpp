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
    if (!arrangeByModule) {
      auto* action = beginAction("group Beekapoo parameters by module");
      arrangeByModule = true;
      groupPortsByModule = false;
      layoutControls();
      saveGroup();
      finishAction(action);
      return;
    }
  }
  layoutControls();
}

void resetPanelOrder() {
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
      arranging         ? "Finish Arrange/Rename"
      : arrangeByModule ? "Arrange/Rename"
                        : "Arrange/Rename by module",
      panelShortcutsDisabled() ? "" : "[A]",
      [live] {
        if (live) live->toggleArrange();
      },
      members.empty()));
  if (!customization.order.saved.empty())
    menu->addChild(createMenuItem("Reset panel order", "", [live] {
      if (live) live->resetPanelOrder();
    }));
}

// Bridge only the space directly between a knob and its caption. The
// surrounding blank panel remains available for moving the module.
void linkArrangeCaptions() {
  std::map<PanelKey, int> slots;
  for (int i = 0; i < int(arrangeSlots.size()); ++i)
    if (arrangeSlots[i].key.kind == PanelKey::Param)
      slots.emplace(arrangeSlots[i].key, i);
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
      if (distance >= nearest ||
          !arrangeSlots[arrangeFrom].key.sameList(slot.key))
        continue;
      nearest = distance;
      arrangeOver = i;
      continue;
    }
    if (arrangeFrom >= 0 && !arrangeSlots[arrangeFrom].key.sameList(slot.key)) {
      if (slot.key.kind != PanelKey::Block &&
          arrangeSlots[arrangeFrom].key.kind != PanelKey::Block) {
        arrangeOver = -1;
        return;
      }
      continue;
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
  if (arrangeOver >= 0) {
    auto from = arrangeSlots[arrangeFrom].key;
    auto to = arrangeSlots[arrangeOver].key;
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

void arrangeButton(const ButtonEvent& e) {
  if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
    cancelPanelDrag();
    appendArrangeMenu(createMenu());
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
      if (arrangeEditBox().contains(e.pos))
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
