#pragma once
template <class Add, class Require>
void testBeekArrange(const std::string& output, float scale, Add add,
                     Require require, plugin::Model* gainModel) {
  using K = beekapoo::PanelKey;
  auto* rack = APP->scene->rack;
  rack->clear();
  APP->history->clear();
  auto* a = add(gainModel, Vec());
  // One patch and unchanged values across the entire theme catalog.
  {
    auto* panel = static_cast<beekapoo::Beekapoo*>(
        add(modelBeekapooPreview, Vec(420, 0)));
    auto* source = a->module;
    panel->chooseFinish({}, beekapoo::DarkFinish);
    auto* emptySettings =
        json_deep_copy(panel->getModule<beekapoo::Module>()->group);
    require(emptySettings, "Empty panel keeps appearance settings");
    panel->restore(emptySettings);
    json_decref(emptySettings);
    require(panel->customization.looks.finish == beekapoo::DarkFinish,
            "Restore empty panel finish");
    panel->chooseFinish({}, beekapoo::AutoFinish);
    rack->select(a, true);
    panel->collapse();
    auto* state = panel->getModule<beekapoo::Module>();
    state->hideControls.store(true);
    state->panelTheme.store(1);
    const int ids[] = {0, 4, 6, 7, 1, 2};
    const int sizes[] = {4, 3, 2, 1, 2, 2};
    const float values[] = {1.32f, 1.32f, 1.32f, 1.32f, 0, 1};
    for (int i = 0; i < 6; ++i) {
      int id = ids[i];
      if (i < 4)
        source->getParamQuantity(id)->name =
            beekapoo::controlSizeName(sizes[i]);
      source->params[id].setValue(values[i]);
      panel->exposeParameter(source->id, id);
      panel->customization.sizes[{source->id, 0, id}] = sizes[i];
    }
    panel->expose(a, a->getInput(0));
    panel->expose(a, a->getOutput(0));
    panel->requestedWidth = 180;
    panel->setPanelArrangement(1);
    panel->step();
    struct ThemeRow : widget::Widget {
      const char* title;
      NVGcolor background, foreground;
      beekapoo::ParametricKnob* knobs[4]{};
      void draw(const DrawArgs& args) override {
        auto* v = args.vg;
        nvgBeginPath(v);
        nvgRect(v, 0, 0, box.size.x, box.size.y);
        nvgFillColor(v, background);
        nvgFill(v);
        nvgFontFaceId(v, computerscare::type::handle());
        nvgFontSize(v, 20);
        nvgFillColor(v, foreground);
        nvgTextAlign(v, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(v, 18, 60, title, nullptr);
        const float centers[] = {176, 290, 378, 454};
        for (int i = 0; i < 4; i++) {
          auto* k = knobs[i];
          float d = k->box.size.x;
          nvgSave(v);
          nvgTranslate(v, centers[i] - d / 2, 60 - d / 2);
          nvgScale(v, d / 24, d / 24);
          k->drawControl(args);
          nvgRestore(v);
        }
      }
    } row;
    row.box.size = Vec(500, 120);
    std::map<int, Rect> positions;
    for (auto& theme : beekapoo::faceCatalog()) {
      panel->chooseStyle({}, theme.id);
      for (auto& p : panel->parameters) {
        auto key = beekapoo::LabelKey{p.id, 0, p.paramId};
        auto* knob = dynamic_cast<beekapoo::ParametricKnob*>(p.knob);
        auto* sw = dynamic_cast<beekapoo::ExposedSwitch*>(p.knob);
        require((knob && knob->faceKind == theme.kind &&
                 knob->faceSize == panel->controlSize(key)) ||
                    (sw && sw->faceKind == theme.kind &&
                     sw->faceSize == panel->controlSize(key)),
                "Theme and size reach the live control");
        if (knob) row.knobs[4 - knob->faceSize] = knob;
        auto prev = positions.emplace(p.paramId, p.knob->box);
        require(prev.first->second.pos.equals(p.knob->box.pos) &&
                    prev.first->second.size.equals(p.knob->box.size),
                "Style preserves placement");
      }
      row.title = theme.title;
      for (auto* knob : row.knobs) require(knob, "Missing knob size");
      for (bool dark : {false, true}) {
        state->panelTheme.store(dark ? 2 : 1);
        panel->applyTheme(true);
        row.background = panel->memberFrames.front()->faceColor;
        row.foreground = dark ? nvgRGB(236, 236, 236) : nvgRGB(41, 41, 41);
        for (auto* knob : row.knobs)
          require(knob->dark == dark, "Knob follows panel contrast");
        capture(
            &row,
            output + (dark ? "/dark-row-" : "/light-row-") + theme.id + ".png",
            scale, false);
        auto* parent = panel->parent;
        auto origin = panel->box.pos;
        parent->removeChild(panel);
        panel->box.pos = Vec();
        capture(panel,
                output + (dark ? "/dark-panel-" : "/light-panel-") + theme.id +
                    ".png",
                scale, false);
        panel->box.pos = origin;
        parent->addChild(panel);
      }
    }
    beekapoo::LabelKey gain{source->id, 0, 0};
    beekapoo::LabelKey header{source->id, beekapoo::moduleHeadingLabel, 0};
    panel->changeLooks([&](beekapoo::PanelLooks& c){c.overrides[header].color=0xf0f0f0;});
    require(!row.knobs[0]->lightFinish(),"Auto responds to a light block on a dark panel");
    panel->setPanelArrangement(0);
    require(row.knobs[0]->lightFinish(),"Flat view restores panel contrast");
    panel->setPanelArrangement(1);
    panel->chooseFinish({},beekapoo::LightFinish);
    panel->chooseFinish({gain},beekapoo::DarkFinish);
    require(!row.knobs[0]->lightFinish() && row.knobs[1]->lightFinish(),"Individual finish wins");
    panel->chooseFinish({gain},beekapoo::PanelFinish);
    require(row.knobs[0]->lightFinish(),"Panel follows the current default");
    APP->history->undo();
    panel->step();
    require(panel->customization.looks.knobFinish(gain)==beekapoo::DarkFinish,"Undo finish override");
    require(positions.size()==6 && positions[0].size.x>positions[4].size.x &&
            positions[4].size.x>positions[6].size.x && positions[6].size.x>positions[7].size.x,
            "Theme gallery shows four distinct sizes");
    rack->clear();
    APP->history->clear();
    a = add(gainModel, Vec());
  }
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
    if (!k.isParam())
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
  auto renameCaption = [&](int kind, bool save) {
    for (const auto& label : owner->controlLabels) {
      if (label.targets.empty() || label.targets.front().kind != kind) continue;
      auto targets = label.targets;
      auto pos = label.renameBounds().getCenter();
      click(pos, GLFW_PRESS);
      click(pos, GLFW_RELEASE);
      auto* editor = dynamic_cast<beekapoo::BeekNameEditor*>(owner->nameEditor.get());
      require(editor && owner->arrangeFrom < 0, "Click caption without lifting a block");
      const char* titles[] = {"Rename Param","Rename Input","Rename Output","Rename Module"};
      require(editor->heading == titles[kind] &&
              (kind == 3 || editor->source.find(" - ") != std::string::npos),
              "Rename dialog separates the action and source");
      if (kind == 0 && save) {
        editor->field->setText("Custom");
        widget::EventContext dc;
        widget::Widget::DoubleClickEvent dbl;
        dbl.context = &dc;
        editor->field->onDoubleClick(dbl);
        require(editor->field->getSelectedText() == "Custom", "Double click selects the name");
        auto tab = [&](int mods) {
          widget::EventContext ctx;
          widget::Widget::SelectKeyEvent e;
          e.context = &ctx;
          e.key = GLFW_KEY_TAB;
          e.mods = mods;
          e.action = GLFW_PRESS;
          editor->field->onSelectKey(e);
          require(e.isConsumed() && owner->editingCaption() >= 0, "Tab keeps a highlighted caption");
        };
        tab(0);
        require(owner->controlLabel(targets.front(),"") == "Custom" &&
                editor->field->text != "Custom", "Tab commits and moves");
        tab(GLFW_MOD_SHIFT);
        require(editor->field->getSelectedText() == "Custom", "Shift Tab returns and selects");
        widget::Widget stage;
        stage.box.size = Vec(610,850);
        auto* parent = owner->parent;
        auto* scene = editor->parent;
        auto origin = owner->box.pos;
        parent->removeChild(owner);
        scene->removeChild(editor);
        owner->box.pos = Vec(140,450);
        stage.addChild(owner);
        stage.addChild(editor);
        editor->step();
        require(editor->panel->box.getBottom() < owner->box.pos.y, "Editor sits above the panel");
        auto switchTo = [&](Vec point) {
          widget::EventContext ctx;
          widget::Widget::ButtonEvent e;
          e.context = &ctx;
          e.button = GLFW_MOUSE_BUTTON_LEFT;
          e.action = GLFW_PRESS;
          e.pos = owner->box.pos + point;
          editor->onButton(e);
          require(e.getTarget()==editor->field && !editor->closed &&
                  editor->field->getSelectedText()==editor->field->text,
                  "One click switches and selects the next label");
        };
        Vec heading;
        for (const auto& l : owner->controlLabels)
          if (l.targets.front().kind == beekapoo::moduleHeadingLabel)
            heading = l.renameBounds().getCenter();
        editor->field->setText("Level");
        switchTo(heading);
        require(owner->controlLabel(targets.front(),"")=="Level" &&
                editor->keys.front().kind==beekapoo::moduleHeadingLabel,
                "Switch commits before a caption reflow");
        editor->step();
        capture(&stage,output+"/customize-block.png",scale,false);
        switchTo(box(K(targets.front().module,K::Param,targets.front().index)).getCenter());
        require(editor->field->text=="Level","Switch from heading to knob");
        widget::EventContext hoverContext;
        widget::Widget::HoverEvent hover;
        hover.context=&hoverContext;
        hover.pos=owner->box.pos+heading;
        editor->onHover(hover);
        require(editor->hoverBox.contains(hover.pos) && editor->field->text=="Level",
                "Preview a second label without changing the active edit");
        editor->step();
        require(editor->choices.size()>=5,"Control style choices are available");
        editor->choices[2]->action();
        editor->step();
        require(!owner->customization.looks.get(editor->keys.front()).face.empty() &&
            APP->event->getSelectedWidget()==editor->field,"Choosing a style keeps focus");
        capture(&stage,output+"/rename-tab.png",scale,false);
        editor->choices[0]->action();
        stage.removeChild(editor);
        stage.removeChild(owner);
        owner->box.pos = origin;
        parent->addChild(owner);
        scene->addChild(editor);
      }
      editor->field->setText("Custom");
      editor->close(save);
      for (auto target : targets)
        require((owner->controlLabel(target, "") == "Custom") == save,
                "Caption save or cancel applies to its displayed keys");
      require(owner->arranging, "Stay in Arrange/Rename");
      if (save) {
        click(pos, GLFW_PRESS);
        click(pos, GLFW_RELEASE);
        editor = dynamic_cast<beekapoo::BeekNameEditor*>(owner->nameEditor.get());
        require(editor && editor->resetButton->visible,"Offer calculated name");
        editor->resetButton->action();
        for (auto target : targets) require(!owner->customization.labels.count(target), "Clear custom label");
      }
      return;
    }
    require(false, "Missing rename caption");
  };
  for (int kind : {0,1,2,3}) renameCaption(kind,true);
  auto checkReadingOrder = [&] {
    auto right = box(K(x,K::Block)).pos.x > box(K(y,K::Block)).pos.x ? x : y;
    auto left = right == x ? y : x;
    owner->editControlLabel({left,beekapoo::moduleHeadingLabel,0},false);
    auto* editor = dynamic_cast<beekapoo::BeekNameEditor*>(owner->nameEditor.get());
    std::vector<int> stops;
    bool rightBlock = false;
    for (size_t i=0;i<owner->controlLabels.size();++i) {
      int current = owner->editingCaption();
      require(current>=0 && std::find(stops.begin(),stops.end(),current)==stops.end(),
              "Visit every displayed caption once");
      const auto& label=owner->controlLabels[current];
      auto k=label.targets.front();
      if(k.kind==beekapoo::moduleHeadingLabel && k.module==right) rightBlock=true;
      require(k.module==(rightBlock?right:left),"Finish left block before right block");
      if(!stops.empty() && k.kind!=beekapoo::moduleHeadingLabel) {
        const auto& previous=owner->controlLabels[stops.back()];
        // A short switch and a tall knob can share a row even when
        // their captions have different baselines. Check the controls.
        auto prev=previous.targets.front();
        bool sameRow=std::abs(previous.pos.y-label.pos.y)<1.f;
        if(prev.kind==0 && k.kind==0)
          sameRow=std::abs(box(K(prev.module,K::Param,prev.index)).getCenter().y-
                           box(K(k.module,K::Param,k.index)).getCenter().y)<1.f;
        if (sameRow)
          require(previous.pos.x<label.pos.x,"Tab visits same-row labels left to right");
        else require(previous.pos.y<label.pos.y,"Tab visits rows top to bottom");
      }
      stops.push_back(current);
      editor->advance(false);
    }
    require(rightBlock && owner->editingCaption()==stops.front(),"Tab wraps to left heading");
    for(auto it=stops.rbegin();it!=stops.rend();++it) {
      editor->advance(true);
      require(owner->editingCaption()==*it,"Shift Tab reverses all stops");
    }
    editor->close(false);
  };
  checkReadingOrder();
  for (auto& slot : owner->arrangeSlots) {
    owner->updateSectionAddButtons(slot.box.getCenter());
    for (int i = 0; i < 3; i++)
      require(!owner->sectionAddButtons[i]->visible &&
                  !owner->sectionRemoveButtons[i]->visible &&
                  !owner->sectionRerollButtons[i]->visible,
              "No hover exposure buttons while arranging");
  }
  {
    const std::string wrapped = "Feedback amount for the second delay line before the filter";
    const std::string single = "OscillatorFrequencyModulationDepth";
    owner->setControlLabels({{y,0,2}}, wrapped);
    owner->setControlLabels({{x,0,0}}, single);
    auto* rackParent = owner->parent;
    auto position = owner->box.pos;
    rackParent->removeChild(owner);
    owner->box.pos = Vec();
    capture(owner, output + "/long-custom-labels.png", scale, false);
    owner->box.pos = position;
    rackParent->addChild(owner);
    bool lines = false, tiny = false;
    for (const auto& label : owner->controlLabels) {
      if (label.text == wrapped) lines = label.readable && label.lines.size() > 1;
      if (label.text == single) tiny = label.readable && label.lines.size() == 1;
    }
    require(lines && tiny, "Long custom labels wrap and unbroken words shrink");
    APP->history->undo();
    APP->history->undo();
    owner->step();
    require(owner->arranging && owner->customization.labels.empty(), "Undo rename stays in Arrange/Rename");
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
  require(owner->arranging, "History keeps Arrange/Rename active");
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
  for (const auto& label : owner->controlLabels) {
    if (!label.targets.empty() && label.targets.front().kind == 0) {
      owner->aimArrangement(label.renameBounds().getCenter());
      break;
    }
  }
  require(owner->hoveredCaption >= 0, "Hover identifies rename target");
  capture(owner, output + "/arrange-rename.png", scale, false);
  bool checkedHeading = false, checkedGap = false;
  for (const auto& label : owner->controlLabels) {
    if (label.targets.empty()) continue;
    auto r = label.renameBounds();
    if (label.targets.front().kind == beekapoo::moduleHeadingLabel &&
        r.size.x + 12 < label.bounds().size.x) {
      owner->aimArrangement(Vec(r.pos.x - 4, r.getCenter().y));
      require(owner->hoveredCaption == -1 && owner->arrangeOver >= 0 &&
              owner->arrangeSlots[owner->arrangeOver].key.kind == K::Block,
              "Beside the title, the module remains draggable");
      owner->aimArrangement(r.getCenter());
      require(owner->hoveredCaption >= 0, "Heading text remains clickable");
      if (!checkedHeading)
        capture(owner, output + "/arrange-heading.png", scale, false);
      checkedHeading = true;
    }
    if (label.paramSlot < 0) continue;
    auto knob = owner->arrangeSlots[label.paramSlot].box;
    if (knob.getBottom() >= r.pos.y) continue;
    Vec point(knob.getCenter().x, (knob.getBottom() + r.pos.y) * .5f);
    owner->aimArrangement(point);
    require(owner->hoveredCaption >= 0 && owner->arrangeOver == label.paramSlot,
            "Between the knob and caption the module never takes hover");
    click(point, GLFW_PRESS);
    require(owner->arrangeFrom == label.paramSlot, "Drag below knob targets that parameter");
    owner->cancelPanelDrag();
    checkedGap = true;
  }
  require(checkedHeading && checkedGap, "Exercise both caption hit regions");
  for (const auto& slot : owner->arrangeSlots) {
    if (slot.key.kind != K::Block) continue;
    Vec blank(slot.box.pos.x + 3, slot.box.getBottom() - 8);
    widget::EventState events;
    events.rootWidget = owner;
    Vec header = slot.box.pos + Vec(3, 9);
    events.handleHover(header, Vec());
    require(owner->arrangeCursor.shape == beekapoo::Beekapoo::ArrangeCursor::moveShape, "Header shows a move cursor");
    events.handleHover(blank, Vec());
    require(owner->arrangeCursor.shape && owner->hoveredCaption < 0 &&
            owner->arrangeOver >= 0 && owner->arrangeSlots[owner->arrangeOver].key == slot.key &&
            owner->highlightsSource({slot.key.module, beekapoo::moduleHeadingLabel, 0}),
            "Below the parameters, hover highlights the block and source module");
    capture(owner, output + "/arrange-body-hover.png", scale, false);
    click(blank, GLFW_PRESS);
    require(owner->arrangeFrom >= 0 && owner->arrangeSlots[owner->arrangeFrom].key == slot.key,
            "Blank panel space starts a module drag");
    owner->cancelPanelDrag();
    for (const auto& label : owner->controlLabels) {
      if (label.paramSlot < 0) continue;
      events.handleHover(label.renameBounds().getCenter(), Vec());
      require(owner->hoveredCaption >= 0 && !owner->arrangeCursor.shape,
              "Rename labels use the normal pointer");
      require(label.renameBounds().size.y <= label.lines.size()*label.lineHeight+1.01f,
              "Highlight ends at the last rendered line");
      break;
    }
    events.setHoveredWidget(nullptr);
    break;
  }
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
  require(owner->arranging && owner->customization.order.saved.empty(),
          "Undo restores automatic order in Arrange/Rename");
  APP->history->redo();
  owner->step();
  require(owner->customization.order.saved.size() == 3 &&
              owner->customization.order.saved.front() == last,
          "Redo restores control order");
  require(owner->arranging, "History keeps Arrange/Rename active");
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
  {
    widget::EventState events;
    events.rootWidget = owner;
    Vec from = box(K(y,K::Block)).pos + Vec(5,7);
    Vec to = box(K(x,K::Block)).getCenter();
    events.handleHover(from, Vec());
    events.handleButton(from, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
    require(events.getDraggedWidget() == owner->arrangeDrag, "Rack captures the header drag");
    events.handleHover(to, (to-from)*owner->getAbsoluteZoom());
    events.handleButton(to, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
    events.setHoveredWidget(nullptr);
  }
  require(owner->groupedSections[0].front().memberId == y, "Reorder blocks");
  move(K(x, K::Input, 1), K(x, K::Input, 0));
  move(K(y, K::Output, 1), K(y, K::Output, 0));
  checkReadingOrder();
  require(owner->customization.order.saved.size() == 11, "Separate jack lists");
  owner->requestedWidth = 240;
  owner->layoutControls();
  require(owner->groupedSections[0].front().memberId == y,
          "Resize preserves order");
  key(GLFW_KEY_E);
  owner->step();
  require(owner->arranging && owner->editSession && owner->arrangeEdit.isPressed(),
          "E opens Edit without leaving Arrange");
  click(owner->arrangeEditBox().getCenter(), GLFW_PRESS);
  require(!owner->editSession && owner->arranging, "Eye leaves Edit while arranging");
  click(owner->arrangeEditBox().getCenter(), GLFW_PRESS);
  owner->step();
  require(owner->arranging && owner->editSession, "Eye opens Edit while arranging");
  auto* session =
      static_cast<beekapoo::RackEditSession*>(owner->editSession.get());
  renameCaption(0,false);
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
  require(owner->arranging, "Undo reset stays in Arrange/Rename");
  owner->toggleArrange();
  owner->setPanelArrangement(0);
  key(GLFW_KEY_A);
  require(owner->arranging && owner->panelArrangement() == 0,
          "Arrange stays flat");
  K flatX(x, K::CommonParam, 0), flatY(y, K::CommonParam, 2);
  // Swapping always changes order, even when Y already precedes X.
  start(flatY);
  click(box(flatX).getCenter(), GLFW_RELEASE);
  require(owner->customization.order.flatOrdered(), "Flat drag across modules");
  saved = owner->customization.order.saved;
  owner->setPanelArrangement(3);
  auto& custom = owner->customization.custom;
  K px(x, K::Param, 0), py(y, K::Param, 2);
  auto bx = custom.owner(px), by = custom.owner(py);
  require(custom.blocks.size() == 2 && bx != by && bx > 0 && by > 0,
          "Custom starts by module from flat");
  start(px);
  click(box(py).getCenter(), GLFW_RELEASE);
  require(custom.owner(px) == by && custom.owner(py) == bx,
          "Swap across custom blocks");
  move(py, px);
  require(custom.owner(py) == by && custom.find(by)->params.front() == py,
          "Insert across blocks");
  auto targetBox = owner->newBlockBox();
  auto capturePanel = [&](std::string name) {
    auto* rackParent = owner->parent;
    auto position = owner->box.pos;
    rackParent->removeChild(owner);
    owner->box.pos = Vec();
    capture(owner, output + "/" + name + ".png", scale, false);
    owner->box.pos = position;
    rackParent->addChild(owner);
  };
  capturePanel("custom-idle");
  click(targetBox.getCenter(), GLFW_PRESS);
  click(targetBox.getCenter(), GLFW_RELEASE);
  require(custom.blocks.size()==3 && custom.blocks.back().placeholder &&
              owner->groupedSections[0].size()==3,"Click creates visible empty block");
  auto emptyId=custom.blocks.back().id;
  capturePanel("custom-empty");
  APP->history->undo();
  owner->step();
  require(custom.blocks.size()==2,"Undo empty block");
  APP->history->redo();
  owner->step();
  require(custom.find(emptyId)&&custom.find(emptyId)->placeholder,"Restore placeholder");
  start(py);
  click(box(K(emptyId,K::Block)).getCenter(),GLFW_RELEASE);
  require(custom.owner(py)==emptyId&&!custom.find(emptyId)->placeholder,"Drop into empty block");
  APP->history->undo();owner->step();
  APP->history->undo();owner->step();
  require(custom.blocks.size()==2 && custom.owner(py)==by,"Undo placeholder and drop");
  start(py);
  owner->aimArrangement(box(px).getCenter());
  capturePanel("custom-available");
  owner->aimArrangement(targetBox.getCenter());
  require(owner->newBlockBox().pos == targetBox.pos &&
              owner->newBlockBox().size == targetBox.size &&
              targetBox.getRight() <= owner->arrangeEditBox().pos.x &&
              owner->titleFrame->box.contains(targetBox.getCenter()) &&
              owner->arrangeOver < 0,
          "New block stays in the header without a competing drop");
  capturePanel("custom-lift");
  click(owner->newBlockBox().getCenter(), GLFW_RELEASE);
  require(custom.blocks.size() == 3, "New block from drag");
  APP->history->undo();
  owner->step();
  require(
      owner->arranging && custom.blocks.size() == 2 && custom.owner(py) == by,
      "Undo custom drag");
  APP->history->redo();
  owner->step();
  auto fresh = custom.owner(py);
  require(custom.blocks.size() == 3 && fresh != by, "Redo custom drag");
  owner->setControlLabels({{fresh, beekapoo::customHeadingLabel, 0}}, "Motion");
  owner->setControlLabels({{y, 0, 2}}, "Depth");
  capturePanel("custom");
  move(K(fresh, K::Block), K(custom.blocks.front().id, K::Block));
  require(custom.blocks.front().id == fresh, "Custom blocks reorder");
  start(py);
  click(box(K(by, K::Block)).pos + Vec(5, 5), GLFW_RELEASE);
  require(custom.blocks.size() == 2 && custom.find(by)->params.back() == py,
          "Drop on header appends and removes empty block");
  APP->history->undo();
  owner->step();
  owner->setPanelArrangement(0);
  require(owner->controlLabel({y, 0, 2}, "") == "Depth" &&
              owner->customization.order.saved == saved,
          "Shared name, independent order");
  owner->setPanelArrangement(3);
  require(custom.find(fresh) && custom.find(fresh)->name == "Motion",
          "Custom survives view changes");
  owner->toggleArrange();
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
  require(
      copy->customization.custom.active &&
          copy->customization.custom.owner({remap[y], K::Param, 2}) == fresh,
      "Custom membership remapped on duplicate");
  owner->setPanelArrangement(1);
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

  // Six blocks at 37 HP. The fifth block loses one of five parameters.
  std::vector<app::ModuleWidget*> sources;
  for (int i = 0; i < 6; ++i)
    sources.push_back(add(gainModel, Vec(i * 240, 0)));
  owner = static_cast<beekapoo::Beekapoo*>(
      add(modelBeekapooPreview, Vec(1600, 0)));
  rack->deselectAll();
  for (auto* w : sources) rack->select(w, true);
  owner->collapse();
  owner->requestedWidth = 555;
  int counts[] = {4, 3, 1, 4, 5, 4};
  int indices[] = {2, 0, 5, 1, 7};
  for (int i = 0; i < 6; ++i)
    for (int j = 0; j < counts[i]; ++j)
      owner->exposeParameter(sources[i]->module->id, indices[j]);
  owner->setPanelArrangement(3);
  owner->step();
  auto frames = [&] {
    std::vector<float> result;
    for (const auto& section : owner->groupedSections[0]) {
      auto r = section.block;
      result.insert(result.end(), {r.pos.x, r.pos.y, r.size.x, r.size.y});
    }
    return result;
  };
  auto baseline = frames();
  require(baseline.size() == 24 && owner->parameters.size() == 21,
          "Six visible blocks with 21 params");
  capturePanel("blocks-before");
  owner->chooseStyle({},"bouman");
  int knobs=0,buttons=0;
  for(auto& p:owner->parameters){
    beekapoo::LabelKey k{p.id,0,p.paramId};
    bool sw=owner->switchKey(k);
    auto& styles=beekapoo::faceCatalog();
    int& next=sw?buttons:knobs;
    if(next<int(styles.size())-1)
      owner->chooseStyle({k},styles[++next].id);
  }
  require(baseline==frames(),"Style changes preserve block positions");
  capturePanel("style-gallery");
  owner->changeLooks([&](beekapoo::PanelLooks& c){
    int i=0;
    for(auto& s:owner->groupedSections[0])
      c.overrides[{s.memberId,beekapoo::customHeadingLabel,0}].color=beekapoo::presetPalette(0)[i++%6];
  });
  require(baseline==frames(),"Colors preserve block positions");
  require(std::abs(owner->memberFrames.front()->faceColor.r-32.f/255)<.001f,"Custom color applied");
  capturePanel("block-colors");
  auto blockId=owner->groupedSections[0].front().memberId;
  owner->changeLooks([&](beekapoo::PanelLooks& c){
    c.overrides[{blockId,beekapoo::customHeadingLabel,0}].weight=4;
  });
  require(frames()==baseline,"Size preference waits for repack");
  owner->repackBlocks();
  require(frames()!=baseline,"Repack honors size preference");
  capturePanel("weighted-block");
  APP->history->undo();
  owner->step();
  require(frames()==baseline,"Undo restores packed layout");
  owner->changeLooks([](beekapoo::PanelLooks& c){c=beekapoo::PanelLooks{};});
  auto fifth=sources[4]->module->id;
  beekapoo::LabelKey sizedKey{fifth,0,0};
  owner->toggleArrange();
  auto oldDiameter=box(K(fifth,K::Param,0)).size.x;
  owner->editControlLabel(sizedKey,false);
  auto* sizeEditor=dynamic_cast<beekapoo::BeekNameEditor*>(owner->nameEditor.get());
  sizeEditor->step();
  sizeEditor->field->setText("Draft");
  widget::EventContext sizeContext;
  widget::Widget::ButtonEvent resize;
  resize.context=&sizeContext;
  resize.button=GLFW_MOUSE_BUTTON_LEFT;
  resize.action=GLFW_PRESS;
  resize.pos=sizeEditor->panel->box.pos+sizeEditor->sizeButtons[beekapoo::HugeSize]->box.getCenter();
  sizeEditor->onButton(resize);
  require(resize.getTarget()==sizeEditor->field,"Sizing keeps the text field selected");
  require(sizeEditor->field->text=="Draft" && APP->event->getSelectedWidget()==sizeEditor->field &&
          owner->controlSize(sizedKey)==beekapoo::HugeSize && frames()==baseline,"Size keeps draft, focus and block boundaries");
  require(box(K(fifth,K::Param,0)).size.x>oldDiameter,"Huge increases the knob");
  capturePanel("custom-size");
  for (const auto& label : owner->controlLabels)
    if (!label.targets.empty() && label.targets.front().kind == 0)
      require(label.fontSize == 11.f && label.preparedSize <= label.fontSize,
              "Mixed control sizes share one preferred caption size");
  sizeEditor->advance(false);
  require(!sizeEditor->targets(sizedKey)&&owner->controlLabel(sizedKey,"")=="Draft","Tab saves after sizing");
  sizeEditor->advance(true);
  require(sizeEditor->targets(sizedKey),"Reverse Tab returns after sizing");
  sizeEditor->close(false);
  owner->toggleArrange();
  owner->setPanelArrangement(1);
  require(owner->controlSize(sizedKey)==beekapoo::HugeSize,"Size follows the parameter across views");
  auto checkReroll=[&](int64_t group){
    std::set<std::pair<int64_t,int>> before,after;
    for(auto& p:owner->parameters)if(p.id!=fifth)before.emplace(p.id,p.paramId);
    owner->hoveredGroupMember=group;
    owner->sectionControlAction(0,1);
    for(auto& p:owner->parameters)if(p.id!=fifth)after.emplace(p.id,p.paramId);
    require(before==after&&owner->parameters.size()==21,"Dice changes only the selected block and keeps the count");
    APP->history->undo();owner->step();
  };
  checkReroll(fifth);
  owner->setPanelArrangement(3);
  require(owner->controlSize(sizedKey)==beekapoo::HugeSize,"Restore custom control size");
  checkReroll(owner->customization.custom.owner({fifth,K::Param,0}));
  require(owner->controlSize(sizedKey)==beekapoo::HugeSize,"Undo restores saved sizing");
  owner->setControlSize({sizedKey},beekapoo::AutoSize);
  require(frames()==baseline,"Return to auto without repacking");
  owner->toggleParameter(sources[4]->getParam(1));
  require(owner->parameters.size() == 20 && frames() == baseline,
          "Unexposing a parameter keeps every Custom boundary");
  capturePanel("blocks-after");
  owner->repackBlocks();
  auto repacked = frames();
  require(repacked != baseline && repacked.size() == baseline.size(),
          "Repack redistributes space using current counts");
  APP->history->undo();
  owner->step();
  require(frames() == baseline && owner->parameters.size() == 20,
          "Undo repack restores the saved geometry");
  APP->history->redo();
  owner->step();
  require(frames() == repacked, "Redo restores repacked geometry");
  owner->requestedWidth = 405;
  owner->layoutControls();
  require(frames() != repacked && frames().size() == 24,
          "Custom reflows on resize");
  rack->clear();
  APP->history->clear();
}
