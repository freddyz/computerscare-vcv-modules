#pragma once

// A single, immediately focused native Rack field. ZoomWidget scales both the
// drawing and mouse coordinates, preserving Rack's selection/clipboard logic.
struct BeekNameEditor : ui::MenuOverlay {
  struct Field : computerscare::type::Field {
    BeekNameEditor* editor = nullptr;
    void onDoubleClick(const DoubleClickEvent& e) override {
      selectAll();
      e.consume(this);
    }
    void onSelectKey(const SelectKeyEvent& e) override {
      if (e.key == GLFW_KEY_TAB &&
          !(e.mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER | GLFW_MOD_ALT)) &&
          !editor->keys.empty()) {
        e.consume(this);
        if (e.action == GLFW_PRESS) editor->advance(e.mods & GLFW_MOD_SHIFT);
        return;
      }
      if (e.action == GLFW_PRESS &&
          (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER ||
           e.key == GLFW_KEY_ESCAPE)) {
        e.consume(this);
        editor->close(e.key != GLFW_KEY_ESCAPE);
        return;
      }
      ui::TextField::onSelectKey(e);
    }
  };
  struct Choice : ActionButton {
    FaceKind sample = Generated;
    bool switchPreview = false;
    int finish = AutoFinish;
    int swatch = -1;
    void draw(const DrawArgs& args) override {
      ActionButton::draw(args);
      if (swatch >= 0) {
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 4, 4, box.size.x - 8, box.size.y - 8);
        nvgFillColor(args.vg, faceRGB(swatch));
        nvgFill(args.vg);
      }
      if (sample != Generated) {
        nvgSave(args.vg);
        nvgTranslate(args.vg, (box.size.x - 24) * .5f, (box.size.y - 24) * .5f);
        paintControlFace(args.vg, sample, -.63f, 2, darkFace(faceColor),
                         switchPreview, true, finish);
        nvgRestore(args.vg);
      }
    }
  };
  struct Panel : widget::OpaqueWidget {
    BeekNameEditor* editor;
    phlooper::WarpedBlock* frame;
    explicit Panel(BeekNameEditor* owner) : editor(owner) {
      frame = new phlooper::WarpedBlock;
      frame->configure(Rect(), 3, .8f, 1079, nvgRGB(204, 204, 204));
      addChild(frame);
    }
    Rect sourceArea;
    const char* navigationHint() const {
      return "[Tab] : Next label     [Shift+Tab] : Previous label     "
             "Switching labels saves changes.";
    }
    void draw(const DrawArgs& args) override {
      widget::OpaqueWidget::draw(args);
      nvgFontFaceId(args.vg, computerscare::type::handle());
      nvgFillColor(args.vg,
                   editor->dark ? nvgRGB(235, 235, 235) : nvgRGB(32, 32, 32));
      nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      nvgFontSize(args.vg, 19);
      nvgTextBox(args.vg, 16, 12, box.size.x - 32, editor->heading.c_str(),
                 nullptr);
      if (!editor->keys.empty()) {
        nvgFontSize(args.vg, 16);
        nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
        nvgTextBox(args.vg, sourceArea.pos.x, sourceArea.pos.y,
                   sourceArea.size.x, editor->source.c_str(), nullptr);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        nvgFontSize(args.vg, 14);
        if (editor->sizing()) {
          nvgText(args.vg, 16, editor->sizeButtons.front()->box.pos.y - 17,
                  "Control size", nullptr);
          auto r = editor->sizeButtons.front()->box;
          nvgBeginPath(args.vg);
          nvgMoveTo(args.vg, r.getRight() + 9, r.pos.y + 1);
          nvgLineTo(args.vg, r.getRight() + 8, r.getBottom() - 2);
          nvgStrokeWidth(args.vg, 1.5f);
          nvgStrokeColor(args.vg, editor->dark ? nvgRGB(201, 201, 201)
                                               : nvgRGB(70, 70, 70));
          nvgStroke(args.vg);
        }
        for (auto& h : editor->headings)
          nvgText(args.vg, h.second.x, h.second.y, h.first.c_str(), nullptr);
        nvgTextBox(args.vg, 16, editor->saveButton->box.getBottom() + 10,
                   box.size.x - 36, navigationHint(), nullptr);
      }
    }
  };
  std::string heading = "Beekapoo Module Name:";
  std::string source;
  std::vector<LabelKey> keys;
  std::string original;
  WeakPtr<Beekapoo> owner;
  WeakPtr<widget::Widget> previousFocus;
  Panel* panel;
  widget::ZoomWidget* zoom;
  Field* field;
  ActionButton *saveButton, *cancelButton, *resetButton;
  std::array<ActionButton*, HugeSize + 1> sizeButtons{};
  bool sizing() const { return !keys.empty() && keys.front().kind == 0; }
  std::vector<Choice*> choices;
  std::vector<std::pair<std::string, Vec>> headings;
  void rememberRanks() {
    if (!tabRanks.empty()) return;
    for (auto index : readingOrder())
      for (auto k : owner->controlLabels[index].targets)
        tabRanks[k] = tabRanks.size();
  }
  int palette = 0;
  float options(float top, float width) {
    headings.clear();
    size_t used = 0;
    float start = top;
    auto row = [&](std::string title, int count, float height = 28.f) {
      headings.emplace_back(title, Vec(16, top + 3));
      top += 21;
      float y = top;
      top += height + 6;
      return [&, count, height, y](int i, std::string name, bool selected,
                                   std::function<void()> apply) -> Choice* {
        if (used == choices.size()) {
          auto* c = new Choice;
          c->configure(40, 28, 1.4f, .8f, .5f, 1200 + used);
          c->textSize = 14;
          panel->addChild(c);
          choices.push_back(c);
        }
        auto* c = choices[used++];
        c->visible = true;
        float step = (width - 32) / count;
        c->box = Rect(16 + i * step, y, step - 5, height);
        c->faceColor =
            selected ? COLOR_COMPUTERSCARE_GREEN : saveButton->faceColor;
        c->textColor = selected ? nvgRGB(10, 17, 14) : saveButton->textColor;
        c->swatch = -1;
        c->sample = Generated;
        c->text = name;
        c->help = [name] { return name; };
        c->action = [this, apply] {
          if (!owner) return;
          rememberRanks();
          apply();
          APP->event->setSelectedWidget(field);
        };
        return c;
      };
    };
    auto& looks = owner->customization.looks;
    if (sizing()) {
      bool sw = owner->switchKey(keys.front());
      auto& styles = faceCatalog();
      auto& face = looks.get(keys.front()).face;
      auto add = row(std::string(sw ? "Switch" : "Knob") + " style    /    " +
                         looks.style(keys.front()).title,
                     styles.size() + 1, 34);
      add(0, "Panel", face.empty(), [this] { owner->chooseStyle(keys, ""); });
      int i = 1;
      for (auto& s : styles) {
        std::string id = s.id;
        auto* c = add(i++, s.title, face == id,
                      [this, id] { owner->chooseStyle(keys, id); });
        c->sample = s.kind;
        c->switchPreview = sw;
        c->finish = looks.knobFinish(keys.front());
        if (s.kind != Generated) c->text = "";
      }
    }
    if (!keys.empty() && keys.front().kind >= moduleHeadingLabel) {
      auto key = keys.front();
      auto size = row("Block size on repack", 6);
      for (int i = 0; i <= 4; i++)
        size(i, controlSizeName(i), looks.get(key).weight == i, [this, key, i] {
          owner->changeLooks(
              [&](PanelLooks& c) { c.overrides[key].weight = i; });
        });
      size(5, "Repack", false, [this] { owner->repackBlocks(); });
      auto pick = row("Palette", 4);
      const char* names[] = {"Lake", "Harvest", "Paper", "Custom"};
      for (int i = 0; i < 4; i++)
        pick(i, names[i], palette == i, [this, i] { palette = i; });
      auto& colors =
          palette == 3 ? looks.customPalette : presetPalette(palette);
      auto color = row("Block color", 7);
      for (int i = -1; i < 6; i++) {
        int rgb = i < 0 ? -1 : colors[i];
        auto* c = color(i + 1, i < 0 ? "Auto" : "", looks.get(key).color == rgb,
                        [this, key, rgb] {
                          owner->changeLooks([&](PanelLooks& l) {
                            l.overrides[key].color = rgb;
                          });
                        });
        c->swatch = rgb;
      }
    }
    if (!keys.empty()) {
      auto key = keys.front();
      bool knob = sizing() && !owner->switchKey(key);
      float headingY = top + 3;
      auto visibility = row(knob ? "Knob finish" : "Label", knob ? 6 : 2, 24);
      if (knob) {
        headings.emplace_back("Label",
                              Vec(16 + 4 * (width - 32) / 6, headingY));
        for (int i = PanelFinish; i <= DarkFinish; i++)
          visibility(i + 1, finishName(i), looks.get(key).finish == i,
                     [this, i] { owner->chooseFinish(keys, i); });
      }
      for (int i = 0; i < 2; i++)
        visibility((knob ? 4 : 0) + i, i ? "Hide" : "Show",
                   looks.get(key).hidden == bool(i), [this, i] {
                     owner->changeLooks([&](PanelLooks& c) {
                       for (auto k : keys) c.overrides[k].hidden = i;
                     });
                   });
      if (sizing()) {
        auto group = row("Repeated controls", 5, 25);
        for (int i = -1; i <= Plain; i++)
          group(i + 1, i < 0 ? "Panel" : captionName(i),
                looks.get(key).grouping == i, [this, key, i] {
                  auto family = owner->labelTargets(key, true);
                  owner->changeLooks([&](PanelLooks& c) {
                    for (auto k : family) c.overrides[k].grouping = i;
                  });
                });
      }
    }
    for (size_t i = used; i < choices.size(); ++i) choices[i]->visible = false;
    return top - start;
  }
  bool dark = false, closed = false, focused = false;

  explicit BeekNameEditor(Beekapoo* module) : owner(module) {
    dark = module->darkPanel();
    previousFocus = APP->event->getSelectedWidget();
    bgColor = nvgRGBA(0, 0, 0, 65);
    panel = new Panel(this);
    panel->frame->faceColor = dark ? nvgRGB(48, 48, 48) : nvgRGB(204, 204, 204);
    addChild(panel);
    zoom = new widget::ZoomWidget;
    zoom->setZoom(1.8f);
    panel->addChild(zoom);
    field = new Field;
    field->editor = this;
    field->setText(module->getModule<Module>()->displayPatchName(
        module->appearance.modules));
    field->placeholder = "Beekapoo";
    field->selectAll();
    zoom->addChild(field);
    auto button = [&](const char* label, bool save) {
      auto* result = new ActionButton;
      result->text = label;
      result->textSize = 16;
      result->configure(96, 29, 1.5f, 1.f, .6f, save ? 1081 : 1083);
      result->faceColor = dark ? nvgRGB(83, 83, 83) : nvgRGB(228, 228, 228);
      result->textColor = dark ? nvgRGB(239, 239, 239) : nvgRGB(30, 30, 30);
      result->help = [save] {
        return save ? "Save name [Enter]" : "Cancel [Esc]";
      };
      result->action = [this, save] { close(save); };
      panel->addChild(result);
      return result;
    };
    for (int i = AutoSize; i <= HugeSize; ++i) {
      auto* b = sizeButtons[i] = button(controlSizeName(i), false);
      b->visible = false;
      b->textSize = 15;
      b->help = [i] {
        return std::string("Control size: ") + controlSizeName(i);
      };
      b->action = [this, i] {
        if (!owner || !sizing()) return;
        if (tabRanks.empty()) {
          auto order = readingOrder();
          for (auto index : order)
            for (auto key : owner->controlLabels[index].targets)
              tabRanks[key] = tabRanks.size();
        }
        owner->setControlSize(keys, i);
        APP->event->setSelectedWidget(field);
      };
    }
    saveButton = button("Save", true);
    cancelButton = button("Cancel", false);
    resetButton = button("Use Fingerprint name", false);
    resetButton->help = [] {
      return "Restore the generated name for this patch fingerprint";
    };
    resetButton->action = [this] {
      if (owner) owner->useFingerprintName();
      close(false);
    };
  }
  bool targets(LabelKey key) const {
    for (const auto& k : keys)
      if (!(k < key) && !(key < k)) return true;
    return false;
  }
  void showCaption(std::vector<LabelKey> targets) {
    hoverBox = Rect();
    keys = std::move(targets);
    auto key = keys.front();
    static const char* const titles[] = {"Rename Param", "Rename Input",
                                         "Rename Output", "Rename Module",
                                         "Rename Block"};
    heading = titles[key.kind];
    source = key.kind == customHeadingLabel ? "Custom"
                                            : owner->renameSource(key.module);
    field->placeholder = owner->sourceLabel(key);
    if (key.kind < moduleHeadingLabel) source += " - " + field->placeholder;
    original = owner->controlLabel(key, field->placeholder);
    field->setText(original);
    field->selectAll();
  }
  void saveCaption() {
    if (field->text != original) owner->setControlLabels(keys, field->text);
  }
  void switchCaption(std::vector<LabelKey> next) {
    // Saving rebuilds the layout. Only carry stable keys across that change.
    saveCaption();
    showCaption(std::move(next));
  }
  // Once sizing starts, keep visiting the controls in the order the user
  // started with, even if a larger knob changes the row breaks.
  std::map<LabelKey, size_t> tabRanks;
  std::vector<int> readingOrder() {
    // Finish each block before moving to the next one. Shared jack rows
    // sit below the module blocks, independent of their source module.
    const auto& labels = owner->controlLabels;
    using Position = std::pair<float, float>;
    std::map<int64_t, Position> blocks;
    for (const auto& region : owner->groupedSections[0])
      blocks[region.memberId] = {region.block.pos.y, region.block.pos.x};
    std::map<Position, std::vector<int>> sections;
    for (int i = 0; i < int(labels.size()); ++i) {
      if (labels[i].targets.empty()) continue;
      auto key = labels[i].targets.front();
      auto block =
          blocks.find(owner->customization.custom.active && key.kind == 0
                          ? owner->customization.custom.owner(
                                {key.module, PanelKey::Param, key.index})
                          : key.module);
      bool shared =
          !owner->groupPortsByModule && (key.kind == 1 || key.kind == 2);
      Position section = shared || block == blocks.end() ? Position{INFINITY, 0}
                                                         : block->second;
      sections[section].push_back(i);
    }
    std::vector<int> order;
    for (auto& section : sections) {
      auto& indices = section.second;
      std::stable_sort(indices.begin(), indices.end(), [&](int a, int b) {
        return labels[a].bounds().pos.y < labels[b].bounds().pos.y;
      });
      // Caption baselines can differ slightly within a row. Anchor each
      // row to its topmost caption instead of rounding coordinates.
      for (auto first = indices.begin(); first != indices.end();) {
        float middle = labels[*first].bounds().getCenter().y;
        auto end = std::find_if(first + 1, indices.end(), [&](int i) {
          return labels[i].bounds().pos.y >= middle;
        });
        std::stable_sort(first, end, [&](int a, int b) {
          return labels[a].bounds().getCenter().x <
                 labels[b].bounds().getCenter().x;
        });
        order.insert(order.end(), first, end);
        first = end;
      }
    }
    return order;
  }
  void advance(bool reverse) {
    if (!owner || closed) return;
    auto order = readingOrder();
    const auto& labels = owner->controlLabels;
    if (!tabRanks.empty()) {
      auto rank = [&](int i) {
        auto it = tabRanks.find(labels[i].targets.front());
        return it == tabRanks.end() ? tabRanks.size() : it->second;
      };
      std::stable_sort(order.begin(), order.end(),
                       [&](int a, int b) { return rank(a) < rank(b); });
    }
    if (order.empty()) return;
    if (reverse) std::reverse(order.begin(), order.end());
    auto it = std::find(order.begin(), order.end(), owner->editingCaption());
    if (it == order.end() && !keys.empty() && tabRanks.count(keys.front())) {
      auto rank = tabRanks.at(keys.front());
      it = std::find_if(order.begin(), order.end(), [&](int i) {
        auto r = tabRanks.find(labels[i].targets.front());
        return r != tabRanks.end() &&
               (reverse ? r->second < rank : r->second > rank);
      });
    } else if (it != order.end())
      ++it;
    if (it == order.end()) it = order.begin();
    switchCaption(labels[*it].targets);
  }
  void restoreFocus() {
    if (!focused || !APP || !APP->event) return;
    for (auto* w = APP->event->getSelectedWidget(); w; w = w->parent)
      if (w == this) {
        APP->event->setSelectedWidget(previousFocus.get());
        break;
      }
    focused = false;
  }
  ~BeekNameEditor() override { restoreFocus(); }
  void close(bool save) {
    if (closed) return;
    closed = true;
    if (save && owner) {
      if (!keys.empty())
        saveCaption();
      else
        owner->rename(field->text);
    }
    if (owner) owner->nameEditor = nullptr;
    restoreFocus();
    hide();
    requestDelete();
  }
  void step() override {
    if (closed || !parent) return;
    if (!owner) {
      close(false);
      return;
    }
    box = parent->box.zeroPos();
    float width = std::min(560.f, std::max(160.f, box.size.x - 24));

    auto* vg = APP->window->vg;
    nvgSave(vg);
    nvgFontFaceId(vg, computerscare::type::handle());
    nvgFontSize(vg, 19);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    float bounds[4];
    nvgTextBoxBounds(vg, 0, 0, width - 32, heading.c_str(), nullptr, bounds);
    float fieldTop = std::max(43.f, bounds[3] - bounds[1] + 24.f);
    if (!keys.empty()) {
      float left =
          16 + nvgTextBounds(vg, 0, 0, heading.c_str(), nullptr, nullptr) + 18;
      float top = 14;
      if (width - left < 150) {
        left = 16;
        top = fieldTop - 7;
      }
      nvgFontSize(vg, 16);
      float available = width - left - 20;
      nvgTextBoxBounds(vg, 0, 0, available, source.c_str(), nullptr, bounds);
      float height = bounds[3] - bounds[1];
      panel->sourceArea = Rect(left, top, available, height);
      fieldTop = std::max(fieldTop, top + height + 10);
    }
    const float sizeRowHeight = sizing() ? 54.f : 0.f;
    float optionsHeight = options(fieldTop + 55 + sizeRowHeight, width);
    Vec size(width, fieldTop + 103.f + sizeRowHeight + optionsHeight);
    if (!keys.empty()) {
      nvgFontSize(vg, 14);
      nvgTextBoxBounds(vg, 0, 0, width - 36, panel->navigationHint(), nullptr,
                       bounds);
      size.y += bounds[3] - bounds[1] + 10;
    }
    nvgRestore(vg);
    auto top =
        owner->getRelativeOffset(Vec(owner->box.size.x * .5f, 0), parent);
    Vec position = top - Vec(width * .5f, size.y + 8);
    if (position.y < 12) {
      float below = owner->getRelativeOffset(owner->box.size, parent).y + 8;
      if (below + size.y <= box.size.y - 12)
        position.y = below;
      else {
        float right = owner->getRelativeOffset(owner->box.size, parent).x + 8;
        float left = owner->getRelativeOffset(Vec(), parent).x - width - 8;
        if (right + width <= box.size.x - 12)
          position.x = right;
        else if (left >= 12)
          position.x = left;
      }
    }
    position.x =
        clamp(position.x, 12.f, std::max(12.f, box.size.x - width - 12));
    position.y =
        clamp(position.y, 12.f, std::max(12.f, box.size.y - size.y - 12));
    panel->box = Rect(position, size);
    panel->frame->box = Rect(Vec(), size);
    zoom->box = Rect(Vec(16, fieldTop), Vec(width - 36, 47));
    field->box = Rect(Vec(), zoom->box.size / zoom->getZoom());
    for (int i = AutoSize; i <= HugeSize; ++i) {
      auto* b = sizeButtons[i];
      b->visible = sizing();
      if (!b->visible) continue;
      float step = (width - 42) / sizeButtons.size();
      b->box = Rect(16 + i * step + (i == AutoSize ? 0 : 12), fieldTop + 74,
                    step - 6, 27);
      bool chosen = std::all_of(keys.begin(), keys.end(), [&](LabelKey k) {
        return owner->controlSize(k) == i;
      });
      b->faceColor = chosen ? COLOR_COMPUTERSCARE_GREEN : saveButton->faceColor;
      b->textColor = chosen ? nvgRGB(16, 20, 18) : saveButton->textColor;
    }
    fieldTop += sizeRowHeight + optionsHeight;
    float buttonWidth = resetButton->visible
                            ? std::min(96.f, (width - 53) * 96.f / 422.f)
                            : std::min(96.f, (width - 44) * .5f);
    saveButton->box.size.x = cancelButton->box.size.x = buttonWidth;
    saveButton->box.pos = Vec(width - buttonWidth - 21, fieldTop + 61);
    cancelButton->box.pos = Vec(width - buttonWidth * 2 - 29, fieldTop + 61);
    resetButton->box =
        Rect(Vec(16, fieldTop + 61),
             Vec(std::min(230.f, width - 53 - 2 * buttonWidth), 29));
    if (!focused) {
      APP->event->setSelectedWidget(field);
      APP->event->setHoveredWidget(nullptr);
      focused = true;
    }
    widget::Widget::step();
  }
  Rect screenBox(widget::Widget* w) const {
    return Rect(w->getRelativeOffset(Vec(), parent),
                w->box.size * w->getRelativeZoom(parent));
  }
  void draw(const DrawArgs& args) override {
    if (!owner || keys.empty()) return ui::MenuOverlay::draw(args);
    // Edit mode already dims exactly the modules outside the subpatch.
    if (!owner->editSession) {
      auto r = screenBox(owner.get()).intersect(box.zeroPos());
      nvgBeginPath(args.vg);
      nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
      if (r.size.x > 0 && r.size.y > 0) {
        nvgRect(args.vg, r.pos.x, r.pos.y, r.size.x, r.size.y);
        nvgPathWinding(args.vg, NVG_HOLE);
      }
      nvgFillColor(args.vg, bgColor);
      nvgFill(args.vg);
    }
    if (hoverBox.size.x > 0) {
      auto vg = args.vg;
      nvgSave(vg);
      nvgBeginPath(vg);
      nvgRoundedRect(vg, hoverBox.pos.x, hoverBox.pos.y, hoverBox.size.x,
                     hoverBox.size.y, 2);
      nvgFillColor(vg, nvgRGBA(25, 210, 164, 60));
      nvgFill(vg);
      nvgStrokeColor(vg, nvgRGB(13, 37, 32));
      nvgStrokeWidth(vg, 3.5f);
      nvgStroke(vg);
      nvgStrokeColor(vg, COLOR_COMPUTERSCARE_GREEN);
      nvgStrokeWidth(vg, 2);
      nvgStroke(vg);
      nvgRestore(vg);
    }
    widget::OpaqueWidget::draw(args);
  }
  Rect hoverBox;
  void onHover(const HoverEvent& e) override {
    hoverBox = Rect();
    if (owner && !closed && !keys.empty() && !panel->box.contains(e.pos)) {
      Rect hit;
      auto next = captionAt(e.pos, &hit);
      if (!next.empty() && !targets(next.front())) hoverBox = hit;
    }
    widget::OpaqueWidget::onHover(e);
  }
  std::vector<LabelKey> captionAt(Vec pos, Rect* hitBox = nullptr) {
    auto& labels = owner->controlLabels;
    auto mapped = [&](LabelKey key,
                      widget::Widget* face) -> std::vector<LabelKey> {
      if (hitBox) *hitBox = screenBox(face);
      for (auto& label : labels)
        for (auto& k : label.targets)
          if (!(key < k) && !(k < key)) return label.targets;
      return {};
    };
    if (owner->visible && screenBox(owner.get()).contains(pos)) {
      Vec local =
          (pos - screenBox(owner.get()).pos) / owner->getRelativeZoom(parent);
      for (auto& label : labels)
        if (owner->hitsCaption(label, local)) {
          if (hitBox)
            *hitBox = Rect(
                owner->getRelativeOffset(label.renameBounds().pos, parent),
                label.renameBounds().size * owner->getRelativeZoom(parent));
          return label.targets;
        }
      for (auto& p : owner->parameters)
        if (p.knob && p.knob->visible && screenBox(p.knob).contains(pos))
          return mapped({p.id, 0, p.paramId}, p.knob);
      for (auto& p : owner->ports)
        if (p.face && p.face->visible && screenBox(p.face).contains(pos))
          return mapped({p.id, p.input ? 1 : 2, p.portId}, p.face);
      return {};
    }
    if (!owner->editSession) return {};
    for (auto& member : owner->members) {
      auto* source = member.widget.get();
      if (!source || !source->visible || !screenBox(source).contains(pos))
        continue;
      auto hit = [&](widget::Widget* w) {
        for (auto* item = w; item && item != source; item = item->parent)
          if (!item->visible) return false;
        return screenBox(w).contains(pos);
      };
      for (auto* param : source->getParams())
        if (hit(param)) return mapped({member.id, 0, param->paramId}, param);
      for (auto* port : source->getPorts()) {
        if (!hit(port)) continue;
        bool input = port->type == engine::Port::INPUT;
        for (const auto& p : owner->ports)
          if (p.input == input && p.targets(member.id, port->portId))
            return mapped({p.id, input ? 1 : 2, p.portId}, port);
        return {};
      }
      return mapped({member.id, moduleHeadingLabel, 0}, source);
    }
    return {};
  }
  void onButton(const ButtonEvent& e) override {
    if (owner && !closed && !keys.empty() && e.action == GLFW_PRESS &&
        e.button == GLFW_MOUSE_BUTTON_LEFT && !panel->box.contains(e.pos)) {
      auto next = captionAt(e.pos);
      if (!next.empty()) {
        if (targets(next.front()))
          field->selectAll();
        else
          switchCaption(std::move(next));
        e.consume(field);
        return;
      }
    }
    if (owner && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT)
      for (auto* b : choices)
        if (b->visible && b->box.contains(e.pos - panel->box.pos)) {
          auto apply = b->action;
          apply();
          e.consume(field);
          return;
        }
    if (owner && sizing() && e.action == GLFW_PRESS &&
        e.button == GLFW_MOUSE_BUTTON_LEFT) {
      for (auto* b : sizeButtons)
        if (b->visible && b->box.contains(e.pos - panel->box.pos)) {
          b->action();
          e.consume(field);
          return;
        }
    }
    widget::OpaqueWidget::onButton(e);
    if (e.action == GLFW_PRESS && (!e.isConsumed() || e.getTarget() == this))
      close(true);
    if (!e.isConsumed()) e.consume(this);
  }
  void onAction(const ActionEvent&) override { close(false); }
};

void Beekapoo::editName() {
  if (!module) return;
  if (auto* open = dynamic_cast<BeekNameEditor*>(nameEditor.get())) {
    APP->event->setSelectedWidget(open->field);
    return;
  }
  auto* editor = new BeekNameEditor(this);
  nameEditor = editor;
  APP->scene->addChild(editor);
  editor->step();
}
