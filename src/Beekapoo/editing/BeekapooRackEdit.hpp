#pragma once
// A nonmodal session over the actual Rack. No proxy modules or cable aliases.
struct RackEditSession;
struct EditedInputDeleteItem : ui::MenuItem {
  WeakPtr<Beekapoo> owner;
  WeakPtr<app::PortWidget> port;
  void onAction(const ActionEvent&) override {
    if (!owner || !port) return;
    owner->withInputCablePresentation(port.get(), [&] {
      ScopedVisiblePortCables hidden(owner->homeRack, port.get(), true);
      port->deleteTopCableAction();
    });
  }
};
struct RackEditHighlight : widget::TransparentWidget {
  WeakPtr<RackEditSession> session;
  WeakPtr<app::ModuleWidget> sourceModule;
  WeakPtr<widget::Widget> arrowTarget;
  unsigned arrowSeed = 0;
  void drawActive(NVGcontext* vg, Rect r, bool whole, bool arrow);
  void drawLayer(const DrawArgs& args, int layer) override;
  void draw(const DrawArgs& args) override;
};
// Rack caches browser results and uses the same visible entries for clicks
// and Enter. Re-run its current query without changing user library settings.
struct EditBrowserFilter : widget::TransparentWidget {
  plugin::Model* model = nullptr;
  bool filtering = false;
  bool used = false;
  void refresh() {
    if (auto* field = parent->getFirstDescendantOfType<ui::TextField>())
      field->onChange(ChangeEvent{});
  }
  void begin() {
    if (!model || model->hidden) return;
    filtering = used = true;
    model->hidden = true;
    refresh();
  }
  void release() {
    if (filtering) model->hidden = false;
    filtering = false;
  }
  void onShow(const ShowEvent&) override { begin(); }
  void onHide(const HideEvent&) override { release(); }
  ~EditBrowserFilter() override { release(); }
  void finish() {
    release();
    model = nullptr;
    if (used && parent && APP->window) refresh();
    used = false;
  }
};
struct RackEditSession : widget::Widget {
  WeakPtr<Beekapoo> owner;
  Vec previousOffset, previousPanelPosition, lastPanelPosition;
  float previousZoom;
  RackLayoutSnapshot previousSelection;
  std::set<int64_t> known, admitted;
  bool exposeMode = false, randomLockMode = false, showPanel = true,
       showMembers = true, finished = false, showKeyboard = false;
  bool panelDocked = true;
  float toolbarHeight = 52;
  Vec descriptionPosition;
  widget::SvgWidget memberLogo;
  struct MemberTag {
    Vec corners[4];
    float tilt, shear, width, height;
    MemberTag() {
      auto vary = [](float amount) {
        return (random::uniform() * 2 - 1) * amount;
      };
      const Vec base[] = {Vec(0, 2), Vec(22, 0), Vec(24, 22), Vec(1, 24)};
      for (int i = 0; i < 4; ++i)
        corners[i] = base[i] + Vec(vary(1.2f), vary(1.2f));
      tilt = vary(.085f);
      shear = vary(.055f);
      width = 18 * (1 + vary(.045f));
      height = 18 * (1 + vary(.045f));
    }
  };
  // One fresh variation per member per editing session, never per frame.
  std::map<int64_t, MemberTag> memberTags;
  ActionButton *done, *exposeButton, *removeButton, *nearButton, *farButton,
      *randomLockButton, *optionsButton, *setsButton;
  std::array<ActionButton*, 5> transportButtons;
  std::vector<WeakPtr<RackEditHighlight>> highlights;
  WeakPtr<EditBrowserFilter> browserFilter;
  explicit RackEditSession(Beekapoo* group)
      : owner(group),
        previousPanelPosition(group->box.pos),
        lastPanelPosition(group->box.pos) {
    auto* browser = APP->scene->browser;
    // The hidden browser does not step, so reuse its observer across sessions.
    EditBrowserFilter* filter = nullptr;
    for (auto* child : browser->children)
      if ((filter = dynamic_cast<EditBrowserFilter*>(child))) break;
    if (!filter) {
      filter = new EditBrowserFilter;
      browser->addChild(filter);
    }
    filter->model = group->module->model;
    browserFilter = filter;
    if (browser->visible) filter->begin();
    showMembers = group->markMembers;
    if (auto* m = group->getModule<Module>())
      showPanel = group->arranging || m->showEditPanel.load();
    memberLogo.setSvg(APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/Beekapoo/computerscare-logo.svg")));
    auto* scroll = APP->scene->rackScroll;
    previousOffset = scroll->getGridOffset();
    previousZoom = scroll->getZoom();
    previousSelection.capture();
    for (auto id : APP->engine->getModuleIds()) known.insert(id);
    for (auto& member : group->members) admitted.insert(member.id);
    auto addButton = [this](const std::string& label, float x, float width,
                            std::function<void()> action) {
      auto* button = new ActionButton;
      button->text = label;
      button->textSize = 21;
      button->configure(width, 35, 3, 2, .8f, int(x) + 975);
      button->box.pos = Vec(x, 7);
      button->action = std::move(action);
      addChild(button);
      return button;
    };
    done = addButton("Done", 10, 78, [this] {
      if (owner) owner->finishPanelMode();
    });
    done->help = [this] {
      return owner && owner->arranging      ? "Finish Arrange/Rename"
             : exposeMode || randomLockMode ? "Return to Edit"
                                            : "Finish editing [esc]";
    };
    exposeButton = addButton("Expose", 100, 94, [this] {
      exposeMode = !exposeMode;
      randomLockMode = false;
      if (owner) owner->saveGroup();
    });
    exposeButton->pressed = [this] { return exposeMode; };
    exposeButton->help = [] { return "Switch Adjust / Expose [E / X]"; };
    randomLockButton = addButton("Lock", 196, 112, [this] {
      randomLockMode = !randomLockMode;
      exposeMode = false;
      if (owner) owner->saveGroup();
    });
    randomLockButton->pressed = [this] { return randomLockMode; };
    randomLockButton->help = [] {
      return "Click modules or parameters to lock randomization, wiggle and "
             "sequencing [L]";
    };
    setsButton = addButton("Module sets", 870, 144, [this] {
      if (owner) owner->editModuleSets();
    });
    setsButton->help = [] {
      return "Choose modules for new patches and growth";
    };
    optionsButton = addButton("...", 820, 38, [this] {
      auto group = owner;
      if (!group) return;
      optionsButton->clearTooltip();
      auto* menu = createMenu<ButtonMenu>();
      menu->box.pos =
          optionsButton->getAbsoluteOffset(Vec(0, optionsButton->box.size.y));
      WeakPtr<RackEditSession> session = this;
      menu->addChild(createCheckMenuItem(
          "Show Beekapoo panel", "[P]",
          [session] { return session && session->showPanel; },
          [session] {
            if (session) session->togglePanel();
          }));
      menu->addChild(createCheckMenuItem(
          "New modules inside", "[N]",
          [group] { return group && group->captureNewModules; },
          [session] {
            if (session) session->toggleNewModulesInside();
          }));
      menu->addChild(createCheckMenuItem(
          "Mark members", "",
          [session] { return session && session->showMembers; },
          [session] {
            if (session) session->toggleMemberMarks();
          }));
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createMenuLabel("Controls"));
      menu->addChild(createMenuItem(group->arranging ? "Finish Arrange/Rename"
                                    : group->arrangeByModule
                                        ? "Arrange/Rename"
                                        : "Arrange/Rename by module",
                                    "[A]", [session] {
                                      if (!session || !session->owner) return;
                                      if (!session->showPanel)
                                        session->togglePanel();
                                      session->owner->toggleArrange();
                                    }));
      group->appendClearExposureMenu(menu);
      menu->addChild(createMenuItem(
          "Unlock all params", "",
          [group] {
            if (group) group->unlockRandomization();
          },
          group->randomLocks.empty()));
      menu->addChild(createMenuItem(
          "Clear all custom labels", "",
          [group] {
            if (group) group->clearCustomLabels();
          },
          group->customization.labels.empty()));
      menu->addChild(new ui::MenuSeparator);
      menu->addChild(createSubmenuItem("Sequencer", group->sequenceStatus(),
                                       [group](ui::Menu* sub) {
                                         if (group)
                                           group->appendSequenceMenu(sub);
                                       }));
    });
    optionsButton->help = [] { return "Edit options"; };
    nearButton = addButton("Near", 456, 66, [this] {
      if (owner) owner->moveEditedMembers(true);
    });
    farButton = addButton("Far", 534, 60, [this] {
      if (owner) owner->moveEditedMembers(false);
    });
    nearButton->help = [] {
      return "Move this Subpatch near Beekapoo [Shift+F]";
    };
    farButton->help = [] { return "Move the Subpatch somewhere quiet [F]"; };
    removeButton = addButton("Remove", 718, 96, [this] {
      if (owner) owner->removeSelection();
    });
    removeButton->help = [] { return "Remove selected modules from Beekapoo"; };
    removeButton->visible = false;
    const StripControl transportOrder[] = {ClockEnabled, AdvanceStep,
                                           SaveNewStep, UpdateStep, RecallStep};
    for (size_t i = 0; i < transportButtons.size(); ++i) {
      auto* button = group->createSequenceButton(transportOrder[i]);
      float size = done->box.size.y;
      button->configure(size, size, 3, 2, .8f, button->shapeSeed);
      button->iconMagnification = 1.45f;
      transportButtons[i] = button;
      addChild(button);
    }
    layoutToolbar(APP->scene->box.size.x);
  }
  void layoutToolbar(float width) {
    constexpr float margin = 10, rowSpacing = 48, gap = 12, transportGap = 6;
    const float right = width - margin;
    float x = margin, y = 7;
    auto wrap = [&](float itemWidth) {
      if (x > margin && x + itemWidth > right) {
        x = margin;
        y += rowSpacing;
      }
    };
    auto place = [&](ActionButton* button, float gap) {
      wrap(button->box.size.x);
      button->box.pos = Vec(x, y);
      x += button->box.size.x + gap;
    };
    exposeButton->visible = !owner || !owner->arranging;
    if (!exposeButton->visible) {
      exposeMode = false;
      exposeButton->clearTooltip();
    }
    place(done, gap);
    float transportWidth = (transportButtons.size() - 1) * transportGap;
    for (auto* button : transportButtons) transportWidth += button->box.size.x;
    wrap(transportWidth);
    for (auto* button : transportButtons) place(button, transportGap);
    x += gap - transportGap;
    for (auto* button :
         {exposeButton, randomLockButton, nearButton, farButton, removeButton})
      if (button->visible) place(button, gap);
    wrap(setsButton->box.size.x + gap + optionsButton->box.size.x);
    place(setsButton, gap);
    place(optionsButton, gap);
    toolbarHeight = y + 45;
    descriptionPosition = Vec(x + 5, y + 25);
  }
  void togglePanel() {
    if (!owner) return;
    if (showPanel && owner->arranging) owner->toggleArrange();
    showPanel = !showPanel;
    owner->getModule<Module>()->showEditPanel.store(showPanel);
    if (showPanel) {
      panelDocked = true;
      lastPanelPosition = owner->box.pos;
    } else
      restorePanelPosition();
    owner->moveEditedMembers(false, false, true);
  }
  void toggleNewModulesInside() {
    if (!owner) return;
    owner->captureNewModules = !owner->captureNewModules;
    owner->saveGroup();
  }
  void toggleMemberMarks() {
    if (!owner) return;
    showMembers = !showMembers;
    owner->markMembers = showMembers;
    owner->saveGroup();
  }
  bool canAdopt(app::ModuleWidget* w) const {
    return owner && w && w->module && w != owner.get() &&
           !dynamic_cast<Beekapoo*>(w) && !owner->ownedElsewhere(w->module);
  }
  bool pendingInside(app::ModuleWidget* w) const {
    return owner && owner->captureNewModules && w && w->module &&
           !known.count(w->module->id) && canAdopt(w);
  }
  void adoptNewModules() {
    if (!owner) return;
    if (!owner->captureNewModules) {
      for (auto* w : owner->homeRack->getModules())
        if (w->module) known.insert(w->module->id);
      return;
    }
    if (APP->scene->browser->visible || APP->event->getDraggedWidget()) return;
    std::vector<app::ModuleWidget*> added;
    for (auto* w : owner->homeRack->getModules()) {
      if (!w->module) continue;
      auto id = w->module->id;
      bool isNew = known.insert(id).second;
      if (!isNew && !admitted.count(id)) continue;
      // Grow has already registered its module as a member.
      if (owner->contains(w->module)) {
        admitted.insert(id);
        continue;
      }
      if (canAdopt(w)) added.push_back(w);
    }
    if (added.empty()) return;
    auto* first = firstMember();
    auto* action = owner->beginAction("add modules to Beekapoo");
    for (auto* w : added) {
      owner->members.push_back({w->module->id, w->box.pos, w, nullptr});
      admitted.insert(w->module->id);
    }
    if (first && first != firstMember()) panelDocked = false;
    owner->syncBoundaryPorts();
    owner->layoutControls();
    owner->saveGroup();
    owner->finishAction(action);
  }
  app::ModuleWidget* firstMember() const {
    app::ModuleWidget* first = nullptr;
    for (const auto& member : owner->members)
      if (auto* w = member.widget.get())
        if (!first || w->box.pos.y < first->box.pos.y ||
            (w->box.pos.y == first->box.pos.y &&
             w->box.pos.x < first->box.pos.x))
          first = w;
    return first;
  }
  Vec panelPosition(const app::ModuleWidget* first) const {
    return first->box.pos - Vec(owner->box.size.x + RACK_GRID_WIDTH, 0);
  }
  void restorePanelPosition() {
    auto* rack = owner->homeRack;
    if (owner->parent != rack->getModuleContainer()) {
      owner->box.pos = previousPanelPosition;
      return;
    }
    if (!rack->requestModulePos(owner.get(), previousPanelPosition))
      rack->setModulePosNearest(owner.get(), previousPanelPosition);
  }
  void finish(bool collapse) {
    if (finished) return;
    finished = true;
    if (browserFilter) browserFilter->finish();
    for (auto& highlight : highlights)
      if (highlight) {
        highlight->hide();
        highlight->requestDelete();
      }
    highlights.clear();
    if (!APP->window) {
      // Rack destroys the graphics context before the scene. During that
      // teardown, detach the session without rebuilding fonts, panel artwork,
      // or the viewport as a normal Done/Escape operation would.
      if (owner) {
        owner->editSession = nullptr;
        owner->editPreview = false;
      }
      hide();
      requestDelete();
      return;
    }
    if (owner) {
      owner->editSession = nullptr;
      owner->editPreview = false;
      if (collapse && owner->expanded) {
        if (owner->members.empty()) {
          owner->expanded = false;
          owner->controls->visible = true;
          owner->saveGroup();
        } else
          owner->collapse();
      }
      restorePanelPosition();
      owner->layoutControls();
      if (collapse) owner->returnHighlight = .8f;
    }
    auto* scroll = APP->scene->rackScroll;
    scroll->setZoom(previousZoom);
    scroll->setGridOffset(previousOffset);
    auto* rack = APP->scene->rack;
    rack->deselectAll();
    for (auto id : previousSelection.selected)
      if (auto* w = rack->getModule(id))
        if (w->visible) rack->select(w, true);
    hide();
    requestDelete();
  }
  template <class F>
  void forControls(F visit) {
    if (!owner) return;
    float zoom = APP->scene->rackScroll->getZoom();
    for (auto& member : owner->members)
      if (auto* w = member.widget.get()) {
        for (auto* p : w->getPorts())
          visit(Rect(p->getAbsoluteOffset(Vec()) - box.pos, p->box.size * zoom),
                p, static_cast<app::ParamWidget*>(nullptr));
        for (auto* p : w->getParams())
          if (p->module && p->paramId >= 0)
            visit(
                Rect(p->getAbsoluteOffset(Vec()) - box.pos, p->box.size * zoom),
                static_cast<app::PortWidget*>(nullptr), p);
      }
  }
  computerscare::shortcuts::HelpKeys helpKeys;
  void onHoverKey(const HoverKeyEvent& e) override {
    bool blocked = !owner || owner->keyboardBlocked();
    int mods = e.mods & RACK_MOD_MASK;
    if (!blocked && !mods &&
        (e.key == GLFW_KEY_A ||
         (owner->arranging && e.key == GLFW_KEY_ESCAPE))) {
      if (!showPanel && e.action == GLFW_PRESS) togglePanel();
      if (owner->arrangeKey(e)) {
        e.consume(this);
        return;
      }
    }
    if (helpKeys.event(e.key, mods, e.action)) {
      if (blocked) helpKeys.clear();
      showKeyboard = helpKeys.any();
      if (!blocked) e.consume(this);
      return;
    }
    if (!blocked) {
      if (!mods && (e.key == GLFW_KEY_P || e.key == GLFW_KEY_N)) {
        if (e.action == GLFW_PRESS) {
          if (e.key == GLFW_KEY_P)
            togglePanel();
          else
            toggleNewModulesInside();
        }
        e.consume(this);
        return;
      }
      ActionButton* button = nullptr;
      if (!mods) {
        switch (e.key) {
          case GLFW_KEY_E:
          case GLFW_KEY_X:
            if (!owner->arranging) button = exposeButton;
            break;
          case GLFW_KEY_L:
            button = randomLockButton;
            break;
          case GLFW_KEY_F:
            button = farButton;
            break;
        }
      } else if (mods == GLFW_MOD_SHIFT && e.key == GLFW_KEY_F)
        button = nearButton;
      if (button) {
        if (e.action == GLFW_PRESS) button->action();
        e.consume(this);
        return;
      }
    }
    if ((e.action == GLFW_PRESS || e.action == GLFW_REPEAT) &&
        e.key == GLFW_KEY_A && (e.mods & RACK_MOD_MASK) == RACK_MOD_CTRL &&
        !blocked) {
      owner->homeRack->deselectAll();
      for (const auto& member : owner->members)
        if (auto* w = member.widget.get())
          if (w->visible) owner->homeRack->select(w, true);
      e.consume(this);
      return;
    }
    if (e.action == GLFW_PRESS && e.key == GLFW_KEY_ESCAPE &&
        !APP->scene->browser->visible) {
      finish(true);
      e.consume(this);
      return;
    }
    widget::Widget::onHoverKey(e);
  }
  void onButton(const ButtonEvent& e) override {
    widget::Widget::onButton(e);
    if (e.isConsumed() || !owner || e.action != GLFW_PRESS ||
        (e.button != GLFW_MOUSE_BUTTON_LEFT &&
         e.button != GLFW_MOUSE_BUTTON_RIGHT) ||
        e.pos.y < toolbarHeight)
      return;
    if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {
      bool modified = e.mods & RACK_MOD_MASK;
      forControls([&](Rect r, app::PortWidget*, app::ParamWidget* param) {
        if (modified || e.isConsumed() || !param || !param->isVisible() ||
            !r.contains(e.pos))
          return;
        // Let the original parameter build its menu, including plugin items.
        auto& children = APP->scene->children;
        auto* previous = children.back();
        auto click = e;
        click.pos = (e.pos - r.pos) / APP->scene->rackScroll->getZoom();
        param->onButton(click);
        if (children.back() == previous) return;
        if (auto* overlay = dynamic_cast<ui::MenuOverlay*>(children.back()))
          for (auto* child : overlay->children)
            if (auto* menu = dynamic_cast<ui::Menu*>(child)) {
              owner->appendLabelMenu(
                  menu, {param->module->id, 0, param->paramId}, true);
              break;
            }
      });
      if (e.isConsumed()) return;
      forControls([&](Rect r, app::PortWidget* port, app::ParamWidget*) {
        if (e.isConsumed() || !port || !port->isVisible() || !r.contains(e.pos))
          return;
        bool exposed = owner->exposed(port);
        bool input = port->type == engine::Port::INPUT;
        if (modified ? (!input || !exposed || exposeMode || randomLockMode)
                     : false)
          return;
        auto open = [&] {
          auto& children = APP->scene->children;
          auto* previous = children.back();
          port->onButton(e);
          if (children.back() == previous) return;
          if (auto* overlay = dynamic_cast<ui::MenuOverlay*>(children.back()))
            for (auto* child : overlay->children)
              if (auto* menu = dynamic_cast<ui::Menu*>(child)) {
                if (input && exposed && menu->children.size() > 1) {
                  if (auto* item = dynamic_cast<ui::MenuItem*>(
                          *std::next(menu->children.begin()))) {
                    auto* safe = new EditedInputDeleteItem;
                    safe->owner = owner;
                    safe->port = port;
                    safe->text = item->text;
                    safe->rightText = item->rightText;
                    safe->disabled = item->disabled;
                    menu->addChildAbove(safe, item);
                    menu->removeChild(item);
                    delete item;
                  }
                }
                owner->appendLabelMenu(
                    menu, {port->module->id, input ? 1 : 2, port->portId});
                break;
              }
        };
        if (input && exposed)
          owner->withInputCablePresentation(port, [&] {
            ScopedVisiblePortCables hidden(owner->homeRack, port, true);
            open();
          });
        else
          open();
      });
      if (e.isConsumed()) return;
    }
    if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (!exposeMode && !randomLockMode) {
      forControls([&](Rect r, app::PortWidget* port, app::ParamWidget*) {
        if (e.isConsumed() || !port || !r.contains(e.pos) ||
            port->type != engine::Port::INPUT || !owner->exposed(port))
          return;
        // Only visible musical cables belong in Rack's native plug stack.
        // The invisible shared-input bridge must never be picked up by this
        // gesture.
        owner->withInputCablePresentation(port, [&] {
          ScopedVisiblePortCables hidden(owner->homeRack, port, true);
          port->onButton(e);
          if (e.context && e.context->target == port)
            APP->event->setDraggedWidget(port, e.button);
        });
      });
      return;
    }
    if (randomLockMode) {
      forControls([&](Rect r, app::PortWidget*, app::ParamWidget* param) {
        if (!e.isConsumed() && param && r.contains(e.pos)) {
          owner->toggleParameterLock(param->module->id, param->paramId);
          e.consume(this);
        }
      });
      if (!e.isConsumed()) {
        float zoom = APP->scene->rackScroll->getZoom();
        for (const auto& member : owner->members)
          if (auto* w = member.widget.get()) {
            Rect r(w->getAbsoluteOffset(Vec()) - box.pos, w->box.size * zoom);
            if (!e.isConsumed() && r.contains(e.pos)) {
              owner->toggleRandomLock(member.id, -1);
              e.consume(this);
            }
          }
      }
      return;
    }
    forControls([&](Rect r, app::PortWidget* port, app::ParamWidget* param) {
      if (e.isConsumed() || !r.contains(e.pos)) return;
      if (port)
        owner->toggleMapping({port->module->id,
                              port->type == engine::Port::INPUT ? 1 : 2,
                              port->portId});
      else if (param)
        owner->toggleMapping({param->module->id, 0, param->paramId});
      e.consume(this);
    });
  }
  void step() override {
    if (finished) return;
    if (!owner) {
      finish(false);
      return;
    }
    adoptNewModules();
    removeButton->visible = false;
    for (auto* selected : owner->homeRack->getSelected())
      if (owner->contains(selected->module)) removeButton->visible = true;
    for (auto& member : owner->members)
      if (auto* w = member.widget.get()) {
        bool found = false;
        for (auto& highlight : highlights)
          if (highlight && highlight->sourceModule.get() == w) {
            highlight->box.size = w->box.size;
            found = true;
          }
        if (found) continue;
        auto* highlight = new RackEditHighlight;
        highlight->session = this;
        highlight->sourceModule = w;
        highlight->box.size = w->box.size;
        w->addChild(highlight);
        highlights.push_back(highlight);
      }

    box.pos = Vec(0, APP->scene->menuBar->box.getBottom());
    box.size = APP->scene->box.size - box.pos;
    layoutToolbar(box.size.x);
    if (showPanel && !APP->event->getDraggedWidget()) {
      auto* first = firstMember();
      if (owner->box.pos != lastPanelPosition) {
        // Rack can also restore the entire docked layout during Undo/Redo.
        panelDocked &= first && owner->box.pos == panelPosition(first);
        lastPanelPosition = owner->box.pos;
        if (!panelDocked) owner->saveGroup();
      }
      if (panelDocked && first) {
        Vec position = panelPosition(first);
        if (owner->box.pos != position) {
          if (!owner->homeRack->requestModulePos(owner.get(), position)) {
            owner->homeRack->setModulePosNearest(owner.get(), position);
            panelDocked = false;
            owner->saveGroup();
          }
          lastPanelPosition = owner->box.pos;
        }
      }
    }
    widget::Widget::step();
  }
  void paintTag(const DrawArgs& args, int64_t id, NVGcolor color) {
    const auto& tag = memberTags[id];
    auto& logo = memberLogo;
    nvgBeginPath(args.vg);
    nvgMoveTo(args.vg, tag.corners[0].x, tag.corners[0].y);
    for (int i = 1; i < 4; ++i)
      nvgLineTo(args.vg, tag.corners[i].x, tag.corners[i].y);
    nvgClosePath(args.vg);
    nvgFillColor(args.vg, color);
    nvgFill(args.vg);
    nvgStrokeColor(args.vg, nvgRGB(20, 24, 21));
    nvgStrokeWidth(args.vg, .8f);
    nvgStroke(args.vg);
    nvgTranslate(args.vg, 12, 12);
    nvgRotate(args.vg, tag.tilt);
    nvgSkewX(args.vg, tag.shear);
    nvgScale(args.vg, tag.width / logo.box.size.x,
             tag.height / logo.box.size.y);
    nvgTranslate(args.vg, -logo.box.size.x * .5f, -logo.box.size.y * .5f);
    logo.draw(args);
  }
  void paintKeyboard(const DrawArgs& args) {
    using namespace computerscare::shortcuts;
    for (const auto& hint : std::vector<std::pair<ActionButton*, const char*>>{
             {done, "Esc"},
             {exposeButton, "E / X"},
             {randomLockButton, "L"},
             {nearButton, "Shift+F"},
             {farButton, "F"}})
      badge(args, this, hint.first, hint.second);
    guide(args, this, "Beekapoo",
          {{"Esc", "Done"},
           {"E / X", "Expose controls"},
           {"L", "Lock controls"},
           {"P", "Show panel"},
           {"A", "Arrange/Rename"},
           {"N", "Add new modules inside"},
           {"F", "Move far"},
           {"Shift+F", "Move near"}},
          true, Vec(10, toolbarHeight + 12));
  }
  void draw(const DrawArgs& args) override {
    if (owner && !finished) {
      nvgSave(args.vg);
      nvgIntersectScissor(args.vg, 0, toolbarHeight, box.size.x,
                          box.size.y - toolbarHeight);
      float zoom = APP->scene->rackScroll->getZoom();
      for (auto* module : owner->homeRack->getModules()) {
        if (!module->visible || !module->module || module == owner.get() ||
            owner->contains(module->module) || pendingInside(module))
          continue;
        Vec position = module->getAbsoluteOffset(Vec()) - box.pos;
        nvgBeginPath(args.vg);
        nvgRect(args.vg, position.x, position.y, module->box.size.x * zoom,
                module->box.size.y * zoom);
        nvgFillColor(args.vg, nvgRGBAf(0, 0, 0, .6063257456f));
        nvgFill(args.vg);
      }
      nvgRestore(args.vg);
    }
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0, 0, box.size.x, toolbarHeight);
    nvgFillColor(args.vg, nvgRGB(60, 76, 70));
    nvgFill(args.vg);
    auto font = computerscare::type::font();
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 18);
    nvgFillColor(args.vg, nvgRGB(214, 225, 218));
    const char* description = owner && owner->arranging ? "Arranging panel"
                              : randomLockMode
                                  ? "Click modules or parameters to lock"
                              : exposeMode ? "Click controls to expose"
                                           : "Editing Beekapoo";
    float textWidth =
        nvgTextBounds(args.vg, 0, 0, description, nullptr, nullptr);
    if (descriptionPosition.x + textWidth <= box.size.x - 10)
      nvgText(args.vg, descriptionPosition.x, descriptionPosition.y,
              description, nullptr);
    if (owner) {
      auto mark = [&](app::ModuleWidget* module, NVGcolor color) {
        if (!module || !module->visible || !module->module) return;
        float zoom = APP->scene->rackScroll->getZoom();
        Vec position =
            module->getAbsoluteOffset(Vec(module->box.size.x - 22, -2)) -
            box.pos;
        nvgSave(args.vg);
        nvgIntersectScissor(args.vg, 0, toolbarHeight, box.size.x,
                            box.size.y - toolbarHeight);
        nvgTranslate(args.vg, position.x, position.y);
        nvgScale(args.vg, zoom, zoom);
        paintTag(args, module->module->id, color);
        nvgRestore(args.vg);
      };
      if (showMembers)
        for (auto& member : owner->members)
          mark(member.widget.get(), COLOR_COMPUTERSCARE_YELLOW);
      for (const auto& member : owner->members)
        if (owner->randomLocks.count({member.id, -1}))
          if (auto* w = member.widget.get()) {
            Vec p = w->getAbsoluteOffset(Vec(w->box.size.x - 46, -2)) - box.pos;
            float zoom = APP->scene->rackScroll->getZoom();
            nvgSave(args.vg);
            nvgIntersectScissor(args.vg, 0, toolbarHeight, box.size.x,
                                box.size.y - toolbarHeight);
            nvgTranslate(args.vg, p.x, p.y);
            nvgScale(args.vg, zoom, zoom);
            nvgBeginPath(args.vg);
            nvgMoveTo(args.vg, 0, 2);
            nvgLineTo(args.vg, 22, 0);
            nvgLineTo(args.vg, 24, 22);
            nvgLineTo(args.vg, 1, 24);
            nvgClosePath(args.vg);
            nvgFillColor(args.vg, nvgRGB(169, 177, 173));
            nvgFill(args.vg);
            nvgStrokeColor(args.vg, nvgRGB(24, 29, 26));
            nvgStrokeWidth(args.vg, 1);
            nvgStroke(args.vg);
            drawRandomLock(args.vg, Vec(12, 12), 16);
            nvgRestore(args.vg);
          }
      mark(owner.get(), COLOR_COMPUTERSCARE_GREEN);
    }
    widget::Widget::draw(args);
    if (showKeyboard && owner && !owner->keyboardBlocked()) paintKeyboard(args);
  }
};
bool Beekapoo::mappingHoverEnabled(bool allowExpose) {
  auto* session = dynamic_cast<RackEditSession*>(editSession.get());
  return expanded && session && !session->finished &&
         (!session->exposeMode || allowExpose) && !session->randomLockMode &&
         !frontLockMode;
}
// One raised frame per linked control. Keep the arrow's shape and angle
// stable until the pointer or the rename editor changes targets.
void RackEditHighlight::drawActive(NVGcontext* vg, Rect r, bool whole,
                                   bool arrow) {
  const auto ink = nvgRGB(12, 11, 7), yellow = nvgRGB(255, 218, 17);
  float s = std::min(1.f, .14f + std::min(r.size.x, r.size.y) / 50.f);
  nvgSave(vg);
  nvgTranslate(vg, r.pos.x, r.pos.y);
  nvgLineJoin(vg, NVG_BEVEL);
  auto polygon = [&](std::initializer_list<Vec> points, NVGcolor color) {
    nvgBeginPath(vg);
    nvgMoveTo(vg, points.begin()->x, points.begin()->y);
    for (auto it = points.begin() + 1; it != points.end(); ++it)
      nvgLineTo(vg, it->x, it->y);
    nvgClosePath(vg);
    nvgFillColor(vg, color);
    nvgFill(vg);
  };
  auto stroke = [&](NVGcolor color, float width) {
    nvgStrokeColor(vg, color);
    nvgStrokeWidth(vg, width);
    nvgStroke(vg);
  };
  float w = r.size.x, h = r.size.y;
  Vec a(-3 * s, 0), b(w + s, -3 * s), c(w + 3 * s, h - s), d(-s, h + 2 * s),
      depth(4 * s, 4 * s);
  polygon({b, b + depth, c + depth, c}, nvgRGB(156, 111, 10));
  stroke(ink, 1.5f * s);
  polygon({c, c + depth, d + depth, d}, nvgRGB(88, 71, 19));
  stroke(ink, 1.5f * s);
  polygon({a, b, c, d}, nvgRGBA(255, 224, 0, 38));
  stroke(ink, 6 * s);
  stroke(yellow, 3 * s);
  if (arrow) {
    unsigned seed = arrowSeed;
    auto jitter = [&]() {
      seed = 1664525u * seed + 1013904223u;
      return float(seed >> 16) / 32768.f - 1.f;
    };
    // Point in from a free side, keeping the tip off the pointer and jack
    // center.
    bool left = jitter() < 0;
    bool top = jitter() < 0;
    if (!whole) {
      if (r.pos.x < 24 * s) left = false;
      if (box.size.x - r.getRight() < 24 * s) left = true;
      if (r.pos.y < 14 * s) top = false;
      if (box.size.y - r.getBottom() < 14 * s) top = true;
    }
    float dx = whole ? -3.f : 5 * s;
    float dy = whole ? 32.f : 6 * s;
    nvgTranslate(vg, left ? dx : w - dx, top ? dy : h - dy);
    float arrowScale = whole ? 1.6f : s;
    nvgScale(vg, left ? arrowScale : -arrowScale,
             top ? arrowScale : -arrowScale);
    nvgRotate(vg, (whole ? .58f : .42f) + jitter() * .24f);
    float tail = -25 + 3 * jitter();
    Vec head(-14 + 2 * jitter(), -10 + 2 * jitter()),
        shoulder(-12, -4 + jitter());
    Vec back(tail, -5 + 2 * jitter()), heel(tail + 3 * jitter(), 4 + jitter());
    Vec neck(-13, 3 + jitter()), wing(-12 + 2 * jitter(), 9 + 2 * jitter());
    Vec shadow(2, 2);
    polygon({shadow, head + shadow, shoulder + shadow, back + shadow,
             heel + shadow, neck + shadow, wing + shadow},
            ink);
    polygon({Vec(), head, shoulder, back, heel, neck, wing}, yellow);
    stroke(ink, 1.8f);
  }
  nvgRestore(vg);
}
void RackEditHighlight::drawLayer(const DrawArgs& args, int layer) {
  // Paint outside the panel after adjacent module faces have been drawn.
  if (layer == 1 && sourceModule && arrowTarget.get() == sourceModule.get() &&
      session && !session->finished)
    drawActive(args.vg, sourceModule->box.zeroPos().grow(Vec(4, 4)), true,
               true);
}
void RackEditHighlight::draw(const DrawArgs& args) {
  if (!session || session->finished || !session->owner || !sourceModule ||
      !sourceModule->module)
    return;
  auto* group = session->owner.get();
  auto* module = sourceModule.get();
  if (!group->contains(module->module)) return;
  bool panelTarget = group->arranging || group->nameEditor;
  widget::Widget* active = nullptr;
  auto highlight = [&](widget::Widget* target, Rect bounds) {
    bool first = !active;
    if (first) {
      active = target;
      if (arrowTarget.get() != target) arrowSeed = random::u32();
    }
    drawActive(args.vg, bounds, false, first);
  };
  auto overlay = [&](Rect r, int index, bool randomLocked) {
    unsigned seed =
        unsigned(module->module->id) ^ unsigned(index + 1) * 2654435761u;
    // Stable per-control corner variation, without jitter while hovering.
    auto irregular = [&]() {
      seed ^= seed << 13;
      seed ^= seed >> 17;
      seed ^= seed << 5;
      return float(seed % 1024) / 1023.f * 2.8f - 1.4f;
    };
    Vec corners[] = {
        r.pos + Vec(-4 + irregular(), -4 + irregular()),
        Vec(r.getRight() + 4 + irregular(), r.pos.y - 4 + irregular()),
        Vec(r.getRight() + 4 + irregular(), r.getBottom() + 4 + irregular()),
        Vec(r.pos.x - 4 + irregular(), r.getBottom() + 4 + irregular())};
    // Keep the original control visible beneath a full-size mapping overlay.
    nvgBeginPath(args.vg);
    nvgMoveTo(args.vg, corners[0].x, corners[0].y);
    for (int i = 1; i < 4; ++i) nvgLineTo(args.vg, corners[i].x, corners[i].y);
    nvgClosePath(args.vg);
    NVGcolor color =
        randomLocked ? nvgRGBA(165, 177, 170, 90) : nvgRGBA(247, 214, 65, 60);
    nvgFillColor(args.vg, color);
    nvgFill(args.vg);
    color.a = .95f;
    nvgStrokeColor(args.vg, color);
    nvgStrokeWidth(args.vg, 1.6f);
    nvgStroke(args.vg);
  };
  if (panelTarget &&
      group->highlightsSource({module->module->id, moduleHeadingLabel, 0})) {
    active = module;
    if (arrowTarget.get() != module) arrowSeed = random::u32();
  }
  auto paint = [&](widget::Widget* control, int index, bool selected,
                   bool locked) {
    if (!control->visible) return;
    for (auto* parent = control->parent; parent && parent != module;
         parent = parent->parent)
      if (!parent->visible) return;
    auto* hovered = APP->event->getHoveredWidget();
    bool hovering = false;
    for (auto* p = hovered; p; p = p->parent)
      if (p == control) {
        hovering = true;
        break;
      }
    Rect r(control->getRelativeOffset(Vec(), module), control->box.size);
    if (!r.pos.isFinite() || !r.size.isFinite()) return;
    bool randomLocked = index >= 0 &&
                        dynamic_cast<app::ParamWidget*>(control) &&
                        group->randomLocks.count({module->module->id, index});
    bool mapped = session->exposeMode && (selected || locked);
    LabelKey key{module->module->id, 0, index};
    if (auto* port = dynamic_cast<app::PortWidget*>(control))
      key = {module->module->id, port->type == engine::Port::INPUT ? 1 : 2,
             port->portId};
    bool linked = panelTarget ? group->highlightsSource(key)
                              : selected && group->mappingHoverEnabled() &&
                                    group->mappingHovered(key, true);
    hovering &= session->exposeMode || session->randomLockMode;
    hovering |= linked;
    if (!hovering && !mapped && !randomLocked) return;
    if (!session->exposeMode && !randomLocked && !linked &&
        !dynamic_cast<app::ParamWidget*>(control))
      return;
    if (session->exposeMode && hovering && !selected && !locked) {
      float radius =
          std::min(10.f, std::max(6.f, std::min(r.size.x, r.size.y) * .3f));
      drawing::drawMembershipBadge(args.vg, Vec(r.getRight() - 2, r.pos.y + 2),
                                   radius, false, group->canToggleMapping(key));
      return;
    }
    if (hovering)
      highlight(control, r);
    else
      overlay(r, index, randomLocked);
    if (randomLocked)
      drawRandomLock(args.vg, Vec(r.getRight() - 1, r.pos.y + 1), 10);
    if (session->exposeMode && hovering) {
      float radius =
          std::min(10.f, std::max(6.f, std::min(r.size.x, r.size.y) * .3f));
      drawing::drawMembershipBadge(args.vg, Vec(r.getRight() - 2, r.pos.y + 2),
                                   radius, selected,
                                   group->canToggleMapping(key));
    }
  };
  for (auto* p : module->getParams())
    if (p->module && p->paramId >= 0)
      paint(p, p->paramId, group->exposed(p), false);
  for (auto* p : module->getPorts())
    paint(p, 1000 + p->portId + int(p->type) * 100, group->exposed(p),
          group->boundaryPort(p));
  if (active != arrowTarget.get()) arrowTarget = active;
}
void Beekapoo::forgetEditedMembers(const std::set<int64_t>& removed) {
  auto* session = dynamic_cast<RackEditSession*>(editSession.get());
  if (!session) return;
  for (auto id : removed) {
    session->admitted.erase(id);
    // Chomp and Remove can both happen before adoptNewModules() observes a
    // newly created module. Removal is an explicit membership decision, not
    // another new-module event on the next frame.
    session->known.insert(id);
  }
  for (auto it = session->highlights.begin();
       it != session->highlights.end();) {
    auto* highlight = it->get();
    auto* source = highlight ? highlight->sourceModule.get() : nullptr;
    if (!source || removed.count(source->module->id)) {
      if (highlight) {
        highlight->hide();
        highlight->requestDelete();
      }
      it = session->highlights.erase(it);
    } else
      ++it;
  }
}
Beekapoo::PanelMode Beekapoo::panelMode() const {
  if (arranging) return PanelMode::Arrange;
  if (auto* session = static_cast<RackEditSession*>(editSession.get())) {
    if (session->exposeMode) return PanelMode::Expose;
    if (session->randomLockMode) return PanelMode::SubpatchLock;
    return PanelMode::Normal;
  }
  return frontLockMode ? PanelMode::FrontLock : PanelMode::Normal;
}

void Beekapoo::finishPanelMode() {
  if (arranging) return toggleArrange();
  if (auto* session = static_cast<RackEditSession*>(editSession.get())) {
    if (session->exposeMode || session->randomLockMode) {
      session->exposeMode = session->randomLockMode = false;
      frontLockHover = {-1, -1};
      saveGroup();
    } else
      session->finish(true);
  } else
    setFrontLockMode(false);
}

bool Beekapoo::panelLockActive() const {
  if (auto* session = static_cast<RackEditSession*>(editSession.get()))
    return session->showPanel && session->randomLockMode;
  return frontLockMode;
}

void Beekapoo::closeEditSession() {
  if (auto* session = dynamic_cast<RackEditSession*>(editSession.get()))
    session->finish(false);
}
void Beekapoo::editSubpatch() {
  setFrontLockMode(false);
  if (editSession) {
    static_cast<RackEditSession*>(editSession.get())->finish(true);
    return;
  }
  // One active editing target, so automatic membership is unambiguous.
  for (auto* w : homeRack->getModules())
    if (auto* group = dynamic_cast<Beekapoo*>(w))
      if (group != this && group->editSession)
        static_cast<RackEditSession*>(group->editSession.get())->finish(true);
  closeView();
  auto* session = new RackEditSession(this);
  revealMembers(false);
  // Restore originals as direct Rack children. Native movement, hotkeys,
  // module menus, selection and browser placement now use their real widgets.
  for (auto& member : members)
    if (auto* holder = member.holder.get()) {
      auto* w = member.widget.get();
      homeRack->select(holder, false);
      auto* parent = holder->parent;
      Vec position = holder->box.pos;
      holder->removeChild(w);
      parent->removeChild(holder);
      w->box.pos = position;
      w->visible = true;
      parent->addChild(w);
      member.holder = nullptr;
      delete holder;
    }
  homeRack->deselectAll();
  expanded = true;
  editPreview = true;
  editSession = session;
  layoutControls();
  APP->scene->addChildBelow(session, APP->scene->browser);
  moveEditedMembers(false, false, hasEditPlacement);
}

void Beekapoo::finishPanelResize() {
  if (auto* session = static_cast<RackEditSession*>(editSession.get())) {
    auto* first = session->firstMember();
    // A manual resize fixes the opposite edge. Do not snap the panel back
    // beside the first member after the handle is released.
    session->panelDocked &= first && box.pos == session->panelPosition(first);
    session->lastPanelPosition = box.pos;
    saveGroup();
  }
}

void Beekapoo::restoreRegenerationView(Vec panelPosition, Vec offset,
                                       float zoom) {
  box.pos = panelPosition;
  if (auto* session = static_cast<RackEditSession*>(editSession.get())) {
    auto* first = session->firstMember();
    session->panelDocked = first && box.pos == session->panelPosition(first);
    session->lastPanelPosition = box.pos;
  }
  auto* scroll = APP->scene->rackScroll;
  scroll->setZoom(zoom);
  scroll->setGridOffset(offset);
}

Vec Beekapoo::editHomePosition() const {
  if (auto* session = static_cast<RackEditSession*>(editSession.get()))
    return session->previousPanelPosition;
  return box.pos;
}

void Beekapoo::focusEditedMembers(app::ModuleWidget* reveal) {
  if (!editSession) return;
  Vec origin(INFINITY, INFINITY);
  Vec end(-INFINITY, -INFINITY);
  for (auto& member : members)
    if (auto* w = member.widget.get()) {
      origin.x = std::min(origin.x, w->box.pos.x);
      origin.y = std::min(origin.y, w->box.pos.y);
      end.x = std::max(end.x, w->box.getRight());
      end.y = std::max(end.y, w->box.getBottom());
    }
  auto* session = static_cast<RackEditSession*>(editSession.get());
  if (session->showPanel) {
    origin.x = std::min(origin.x, box.pos.x);
    origin.y = std::min(origin.y, box.pos.y);
    end.x = std::max(end.x, box.getRight());
    end.y = std::max(end.y, box.getBottom());
  }
  if (!origin.isFinite()) {
    origin = box.pos + Vec(0, 4 * RACK_GRID_HEIGHT);
    end = origin;
  }
  auto* scroll = APP->scene->rackScroll;
  session->layoutToolbar(scroll->box.size.x);
  Vec viewportCenter(scroll->box.size.x * .5f,
                     (scroll->box.size.y + session->toolbarHeight) * .5f);
  Vec center = (origin + end) * .5f;
  if (reveal) {
    const Vec margin(24, 24);
    Vec available = (scroll->box.size - Vec(0, session->toolbarHeight) - margin)
                        .max(Vec(1, 1));
    Vec size = (end - origin).max(Vec(1, 1));
    float fit = std::min(available.x / size.x, available.y / size.y);
    if (fit < scroll->getZoom()) scroll->setZoom(fit);
    if (fit < scroll->getZoom()) center = reveal->box.getCenter();
  } else if (session->showPanel) {
    center.x = std::min(
        center.x, box.pos.x + (viewportCenter.x - 12) / scroll->getZoom());
  }
  scroll->setGridOffset(
      (center - viewportCenter / scroll->getZoom() - RACK_OFFSET) /
      RACK_GRID_SIZE);
}
void Beekapoo::moveEditedMembers(bool near, bool recordHistory,
                                 bool keepPosition) {
  if (!editSession) return;
  auto* action = recordHistory ? beginAction(near ? "move Subpatch near"
                                                  : "move Subpatch far")
                               : nullptr;
  Vec minimum(INFINITY, INFINITY), maximum(-INFINITY, -INFINITY);
  for (auto& member : members)
    if (auto* w = member.widget.get()) {
      minimum.x = std::min(minimum.x, w->box.pos.x);
      minimum.y = std::min(minimum.y, w->box.pos.y);
      maximum.x = std::max(maximum.x, w->box.getRight());
      maximum.y = std::max(maximum.y, w->box.getBottom());
    }
  auto* session = static_cast<RackEditSession*>(editSession.get());
  auto* first = session->firstMember();
  bool dockPanel = session->showPanel && session->panelDocked &&
                   (box.pos == session->lastPanelPosition ||
                    (first && box.pos == session->panelPosition(first)));
  const Vec home = session->previousPanelPosition;
  const Rect homePanel(home, box.size);
  Vec origin(near ? std::ceil((homePanel.getRight() + RACK_GRID_WIDTH) /
                              RACK_GRID_WIDTH) *
                        RACK_GRID_WIDTH
                  : std::floor(home.x / RACK_GRID_WIDTH) * RACK_GRID_WIDTH,
             (std::floor(home.y / RACK_GRID_HEIGHT) + (near ? 0 : 4)) *
                 RACK_GRID_HEIGHT);
  if (keepPosition && first) origin = minimum;
  if (first) {
    auto outsideModules = homeRack->getModules();
    Rect footprint(Vec(), maximum - minimum);
    if (dockPanel)
      footprint = footprint.expand(
          Rect(session->panelPosition(first) - minimum, box.size));
    auto intersects = [&](app::ModuleWidget* outside, Vec position) {
      return outside->visible && !contains(outside->module) &&
             (outside != this || !dockPanel) &&
             Rect(position + footprint.pos, footprint.size)
                 .intersects(outside->box);
    };
    if (near && !keepPosition) {
      Vec size = footprint.size;
      float best = INFINITY;
      // Search away from each side, rather than always pushing right.
      for (int side = 0; side < 4; ++side) {
        Vec candidate = origin;
        if (side == 1)
          candidate.x = home.x - size.x - RACK_GRID_WIDTH - footprint.pos.x;
        if (side >= 2) {
          candidate.x = home.x - footprint.pos.x;
          candidate.y = side == 2 ? home.y - size.y : homePanel.getBottom();
        }
        bool collision;
        do {
          collision = false;
          for (auto* outside : outsideModules)
            if (intersects(outside, candidate)) {
              if (side == 0)
                candidate.x =
                    outside->box.getRight() + RACK_GRID_WIDTH - footprint.pos.x;
              else if (side == 1)
                candidate.x = outside->box.pos.x - size.x - RACK_GRID_WIDTH -
                              footprint.pos.x;
              else if (side == 2)
                candidate.y = outside->box.pos.y - size.y;
              else
                candidate.y = outside->box.getBottom();
              candidate = (candidate / RACK_GRID_SIZE).round() * RACK_GRID_SIZE;
              collision = true;
              break;
            }
        } while (collision);
        Vec distance =
            candidate + footprint.getCenter() - homePanel.getCenter();
        float score = distance.x * distance.x + distance.y * distance.y;
        if (score < best) {
          best = score;
          origin = candidate;
        }
      }
    }
    bool blocked;
    do {
      blocked = false;
      for (auto* outside : outsideModules)
        if (intersects(outside, origin)) {
          if (near && !keepPosition)
            origin.x = std::ceil((outside->box.getRight() + RACK_GRID_WIDTH -
                                  footprint.pos.x) /
                                 RACK_GRID_WIDTH) *
                       RACK_GRID_WIDTH;
          else
            origin.y += RACK_GRID_HEIGHT;
          blocked = true;
          break;
        }
    } while (blocked);
    Vec delta = origin - minimum;
    for (auto& member : members)
      if (auto* w = member.widget.get()) w->box.pos += delta;
    if (dockPanel)
      box.pos = session->lastPanelPosition = session->panelPosition(first);
    // All members are already in their non-colliding positions. Refresh native
    // expander neighbors through Rack's public placement API.
    for (auto& member : members)
      if (auto* w = member.widget.get()) {
        homeRack->requestModulePos(w, w->box.pos);
        break;
      }
    syncMemberPositions();
  }
  hasEditPlacement = true;
  saveGroup();
  focusEditedMembers();
  if (action) finishAction(action);
}

void Beekapoo::revealEditedModule(app::ModuleWidget* widget) {
  auto* session = static_cast<RackEditSession*>(editSession.get());
  if (!session || !widget) return;
  auto* scroll = APP->scene->rackScroll;
  const Vec offset = scroll->getGridOffset();
  float zoom = scroll->getZoom();
  Vec origin = offset * RACK_GRID_SIZE + RACK_OFFSET;
  Vec topLeft = origin + Vec(12, session->toolbarHeight + 12) / zoom;
  Vec bottomRight = origin + (scroll->box.size - Vec(12, 12)) / zoom;
  auto shift = [](float start, float size, float first, float last) {
    if (start < first) return start - first;
    return std::max(0.f,
                    start + std::min(size, std::max(0.f, last - first)) - last);
  };
  Vec delta(
      shift(widget->box.pos.x, widget->box.size.x, topLeft.x, bottomRight.x),
      shift(widget->box.pos.y, widget->box.size.y, topLeft.y, bottomRight.y));
  if (delta != Vec()) scroll->setGridOffset(offset + delta / RACK_GRID_SIZE);
}

json_t* Beekapoo::editSessionState() {
  auto* session = dynamic_cast<RackEditSession*>(editSession.get());
  if (!session || session->finished) return nullptr;
  auto* saved = json_pack(
      "{s:f,s:f,s:f,s:b,s:b}", "x", double(session->previousOffset.x), "y",
      double(session->previousOffset.y), "zoom", double(session->previousZoom),
      "panel", session->showPanel, "expose", session->exposeMode);
  json_object_set_new(
      saved, "panelPosition",
      json_pack("[f,f]", double(session->previousPanelPosition.x),
                double(session->previousPanelPosition.y)));
  if (session->showPanel &&
      (!session->panelDocked || box.pos != session->lastPanelPosition))
    json_object_set_new(
        saved, "undockedPanelPosition",
        json_pack("[f,f]", double(box.pos.x), double(box.pos.y)));
  json_object_set_new(saved, "members", json_boolean(session->showMembers));
  json_object_set_new(saved, "randomLock",
                      json_boolean(session->randomLockMode));
  auto* selected = json_array();
  for (auto id : session->previousSelection.selected)
    json_array_append_new(selected, json_integer(id));
  json_object_set_new(saved, "selected", selected);
  return saved;
}
void Beekapoo::resumeEditSession(json_t* saved) {
  auto* session = new RackEditSession(this);
  auto* panelPosition = json_object_get(saved, "panelPosition");
  if (json_array_size(panelPosition) == 2) {
    Vec position(json_number_value(json_array_get(panelPosition, 0)),
                 json_number_value(json_array_get(panelPosition, 1)));
    if (position.isFinite()) session->previousPanelPosition = position;
  }
  Vec offset(json_number_value(json_object_get(saved, "x")),
             json_number_value(json_object_get(saved, "y")));
  double zoom = json_number_value(json_object_get(saved, "zoom"));
  if (offset.isFinite()) session->previousOffset = offset;
  if (std::isfinite(zoom) && zoom > 0)
    session->previousZoom = clamp(float(zoom), .1f, 4.f);
  if (auto* panel = json_object_get(saved, "panel"))
    session->showPanel = !json_is_false(panel);
  getModule<Module>()->showEditPanel.store(session->showPanel);
  session->exposeMode = json_is_true(json_object_get(saved, "expose"));
  session->randomLockMode = json_is_true(json_object_get(saved, "randomLock"));
  session->randomLockMode |=
      json_is_true(json_object_get(saved, "sequenceLock"));
  if (session->randomLockMode) session->exposeMode = false;
  session->showMembers = !json_is_false(json_object_get(saved, "members"));
  session->previousSelection.selected.clear();
  auto* selected = json_object_get(saved, "selected");
  for (size_t i = 0; i < json_array_size(selected); ++i)
    session->previousSelection.selected.push_back(
        json_integer_value(json_array_get(selected, i)));
  for (auto& member : members)
    if (auto* holder = member.holder.get()) {
      auto* w = member.widget.get();
      auto* parent = holder->parent;
      Vec position = holder->box.pos;
      homeRack->select(holder, false);
      holder->removeChild(w);
      parent->removeChild(holder);
      w->box.pos = position;
      w->visible = true;
      parent->addChild(w);
      member.holder = nullptr;
      delete holder;
    }
  editSession = session;
  layoutControls();
  auto* undocked = json_object_get(saved, "undockedPanelPosition");
  if (session->showPanel && json_array_size(undocked) == 2) {
    Vec position(json_number_value(json_array_get(undocked, 0)),
                 json_number_value(json_array_get(undocked, 1)));
    if (position.isFinite()) {
      if (!homeRack->requestModulePos(this, position))
        homeRack->setModulePosNearest(this, position);
      session->panelDocked = false;
      session->lastPanelPosition = box.pos;
    }
  }
  APP->scene->addChildBelow(session, APP->scene->browser);
  saveGroup();
}
