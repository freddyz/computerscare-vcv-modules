#pragma once
// Scene handles selection Copy before dispatching hover keys to its children.
// Scope that native command at the event root so its regular selection
// serializer includes contained modules and routes exposed cable endpoints.
// Selected text receives keys before the event root and keeps normal Copy.
// All other events pass through unchanged to the existing root widget.
struct BeekapooSelectionEvents : widget::Widget {
  widget::EventState* events = nullptr;
  WeakPtr<widget::Widget> next;

  void install() {
    if (!APP->event || !APP->event->rootWidget ||
        APP->event->rootWidget == this)
      return;
    // Another event layer may already forward to us. Do not insert this
    // widget into that chain again and create a forwarding cycle.
    if (events && APP->event->rootWidget != next.get()) return;
    events = APP->event;
    next = events->rootWidget;
    events->rootWidget = this;
  }
  ~BeekapooSelectionEvents() override {
    if (events && events->rootWidget == this) events->rootWidget = next.get();
  }
  void onHoverKey(const HoverKeyEvent& e) override {
    if (!next) return;
    if ((e.action == GLFW_PRESS || e.action == GLFW_REPEAT) &&
        e.key == GLFW_KEY_C && (e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL &&
        !ScopedGroupCopyPolicy::selected().empty()) {
      try {
        PortableSelectionScope scope;
        next->onHoverKey(e);
      } catch (const std::exception& error) {
        osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, error.what());
        e.consume(this);
      }
    } else {
      next->onHoverKey(e);
    }
  }
  void onButton(const ButtonEvent& e) override {
    if (next) next->onButton(e);
  }
  void onDragHover(const DragHoverEvent& e) override {
    if (next) next->onDragHover(e);
  }
  void onHover(const HoverEvent& e) override {
    if (next) next->onHover(e);
  }
  void onHoverScroll(const HoverScrollEvent& e) override {
    if (next) next->onHoverScroll(e);
  }
  void onPathDrop(const PathDropEvent& e) override {
    if (next) next->onPathDrop(e);
  }
  void onHoverText(const HoverTextEvent& e) override {
    if (next) next->onHoverText(e);
  }
  void onDirty(const DirtyEvent& e) override {
    if (next) next->onDirty(e);
  }
};
