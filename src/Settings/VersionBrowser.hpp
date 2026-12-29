#pragma once
#include "../ComputerscareTypeface.hpp"
#include "../Phlooper/Block.hpp"
#include "VersionFiles.hpp"

namespace cssettings {
struct VersionBrowser : ui::MenuOverlay {
  static constexpr int rowHeight = 28;
  VersionTree tree;
  Version *current = nullptr, *selected = nullptr;
  std::vector<Version*> rows;
  std::string query;
  bool refresh = true, focus = true;
  WeakPtr<widget::Widget> previous;
  struct Button : computerscare::type::Button {
    std::function<void()> action;
    bool enabled = true;
    void onAction(const ActionEvent&) override {
      if (enabled) action();
    }
    void draw(const DrawArgs& args) override {
      nvgSave(args.vg);
      if (!enabled) nvgGlobalAlpha(args.vg, .42f);
      computerscare::type::Button::draw(args);
      nvgRestore(args.vg);
    }
  };
  struct Search : ui::TextField {
    VersionBrowser* owner;
    void onSelectKey(const SelectKeyEvent& e) override {
      if (e.key == GLFW_KEY_UP || e.key == GLFW_KEY_DOWN ||
          e.key == GLFW_KEY_ESCAPE || e.key == GLFW_KEY_ENTER ||
          e.key == GLFW_KEY_KP_ENTER)
        owner->handle(e);
      else
        ui::TextField::onSelectKey(e);
    }
  };
  struct Panel : widget::OpaqueWidget {
    VersionBrowser* owner;
    void draw(const DrawArgs& args) override {
      widget::OpaqueWidget::draw(args);
      owner->drawPanel(args.vg);
    }
  };
  struct List : widget::OpaqueWidget {
    VersionBrowser* owner;
    Version* previousClick = nullptr;
    bool activate = false;
    int hover = -1;
    void draw(const DrawArgs& args) override { owner->drawRows(args, hover); }
    void onHover(const HoverEvent& e) override {
      hover = int(e.pos.y / rowHeight);
      e.consume(this);
    }
    void onLeave(const LeaveEvent&) override { hover = -1; }
    void onButton(const ButtonEvent& e) override {
      e.consume(this);
      if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
      activate = false;
      int i = int(e.pos.y / rowHeight);
      if (i < 0 || i >= int(owner->rows.size())) return;
      auto* row = owner->rows[i];
      owner->selected = row;
      bool toggle = owner->hierarchical() && !row->children.empty() &&
                    e.pos.x < owner->indent(row) + 19;
      activate = !toggle && previousClick == row;
      previousClick = toggle ? nullptr : row;
      if (toggle) {
        row->expanded = !row->expanded;
        owner->refresh = true;
      }
    }
    void onDoubleClick(const DoubleClickEvent& e) override {
      e.consume(this);
      if (activate) owner->load();
    }
  };
  Panel* panel = new Panel;
  phlooper::WarpedBlock* frame = new phlooper::WarpedBlock;
  ui::ScrollWidget* scroll = new ui::ScrollWidget;
  List* list = new List;
  Search* search = new Search;
  Button *treeTab, *recentTab, *open, *cancel, *loadButton;
  bool hierarchical() const { return !prefs.recent && query.empty(); }
  bool canLoad() const {
    return selected && selected != current && !selected->path.empty();
  }
  Button* button(const char* name, std::function<void()> action) {
    auto* b = new Button;
    b->action = action;
    b->text = name;
    panel->addChild(b);
    return b;
  }
  explicit VersionBrowser(const std::string& path) {
    bgColor = nvgRGBA(0, 0, 0, 150);
    panel->owner = this;
    addChild(panel);
    frame->configure(Rect(), 5, 1.4f, 1053, nvgRGB(184, 198, 190));
    panel->addChild(frame);
    treeTab = button("Tree", [this] { switchView(false); });
    recentTab = button("Recent", [this] { switchView(true); });
    search->owner = this;
    search->placeholder = "Search versions";
    panel->addChild(search);
    panel->addChild(scroll);
    list->owner = this;
    scroll->container->addChild(list);
    open = button(revealLabel(), [this] {
      if (selected && !selected->path.empty()) revealPatch(selected->path);
    });
    cancel = button("Cancel", [this] { dismiss(); });
    loadButton = button("Load", [this] { load(); });
    current = selected = scanVersions(tree, path);
  }
  void switchView(bool recent) {
    prefs.recent = recent;
    search->setText("");
    refresh = true;
    if (selected)
      for (auto* p = selected->parent; p; p = p->parent) p->expanded = true;
  }
  void dismiss() {
    hide();
    requestDelete();
    APP->event->setSelectedWidget(previous.get());
  }
  void load() {
    if (!canLoad() || requestedDelete) return;
    auto path = selected->path;
    if (!system::isFile(path)) {
      saves().showError("Patch no longer exists: " + path);
      return;
    }
    dismiss();
    APP->patch->loadPathDialog(path);
  }
  void select(int i) {
    if (rows.empty()) return;
    i = std::max(0, std::min(i, int(rows.size()) - 1));
    selected = rows[i];
    scroll->scrollTo(Rect(Vec(0, i * rowHeight), Vec(1, rowHeight)));
  }
  void rebuild() {
    query = search->text;
    rows = tree.list(prefs.recent, query);
    auto it = std::find(rows.begin(), rows.end(), selected);
    if (it == rows.end()) selected = rows.empty() ? nullptr : rows.front();
    refresh = false;
    list->previousClick = nullptr;
    list->hover = -1;
    if (selected) select(it == rows.end() ? 0 : int(it - rows.begin()));
  }
  void step() override {
    if (!parent || requestedDelete) return;
    if (focus) {
      previous = APP->event->getSelectedWidget();
      focus = false;
    }
    if (APP->event->getSelectedWidget() != search)
      APP->event->setSelectedWidget(this);
    box = parent->box.zeroPos();
    float w = std::min(784.f, box.size.x - 24),
          h = std::min(548.f, box.size.y - 24);
    panel->box = Rect((box.size - Vec(w, h)) * .5f, Vec(w, h));
    frame->box = panel->box.zeroPos();
    treeTab->box = Rect(Vec(20, 57), Vec(76, 26));
    recentTab->box = Rect(Vec(100, 57), Vec(86, 26));
    search->box = Rect(Vec(std::max(196.f, w - 274), 57),
                       Vec(std::max(0.f, std::min(250.f, w - 220)), 26));
    scroll->box = Rect(Vec(20, 119), Vec(w - 44, std::max(1.f, h - 208)));
    if (refresh || query != search->text) rebuild();
    list->box.size = Vec(
        w - 58, std::max(scroll->box.size.y, float(rows.size() * rowHeight)));
    open->enabled = selected && !selected->path.empty();
    open->box = Rect(Vec(20, h - 48), Vec(std::min(182.f, w - 240), 27));
    cancel->box = Rect(Vec(w - 212, h - 48), Vec(90, 27));
    loadButton->box = Rect(Vec(w - 116, h - 48), Vec(92, 27));
    loadButton->enabled = canLoad();
    widget::Widget::step();
  }
  void onButton(const ButtonEvent& e) override {
    widget::OpaqueWidget::onButton(e);
    if (!e.isConsumed()) e.consume(this);
  }
  template <class E>
  void handle(const E& e) {
    e.consume(this);
    if (e.action != GLFW_PRESS && e.action != GLFW_REPEAT) return;
    if (e.key == GLFW_KEY_ESCAPE) {
      dismiss();
      return;
    }
    if (refresh || query != search->text) rebuild();
    if (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER) {
      if (e.action == GLFW_PRESS) load();
      return;
    }
    if (matchesLetter(e, GLFW_KEY_F, RACK_MOD_CTRL)) {
      APP->event->setSelectedWidget(search);
      search->selectAll();
      return;
    }
    if (!selected) return;
    int i = int(std::find(rows.begin(), rows.end(), selected) - rows.begin());
    if (e.key == GLFW_KEY_UP || e.key == GLFW_KEY_DOWN)
      select(i + (e.key == GLFW_KEY_UP ? -1 : 1));
    if (!hierarchical()) return;
    if (e.key == GLFW_KEY_LEFT) {
      if (selected->expanded && !selected->children.empty()) {
        selected->expanded = false;
        refresh = true;
      } else if (selected->parent && !selected->parent->stem.empty())
        select(int(std::find(rows.begin(), rows.end(), selected->parent) -
                   rows.begin()));
    }
    if (e.key == GLFW_KEY_RIGHT && !selected->children.empty()) {
      if (selected->expanded)
        select(i + 1);
      else {
        selected->expanded = true;
        refresh = true;
      }
    }
  }
  void onHoverKey(const HoverKeyEvent& e) override { handle(e); }
  void onSelectKey(const SelectKeyEvent& e) override { handle(e); }
  void onSelectText(const SelectTextEvent& e) override { e.consume(this); }

  static std::string date(std::time_t time) {
    if (!time) return "—";
    auto* local = std::localtime(&time);
    char text[32];
    return local && std::strftime(text, sizeof(text), "%Y-%m-%d  %H:%M", local)
               ? text
               : "—";
  }
  static NVGcolor ink() { return nvgRGB(26, 45, 39); }
  static void label(NVGcontext* vg, float x, float y, float width,
                    const std::string& text, float size = 14,
                    bool display = false) {
    if (width <= 0) return;
    nvgSave(vg);
    nvgIntersectScissor(vg, x - 1, y - size, width + 1, 2 * size);
    nvgFontFaceId(vg, display ? computerscare::type::handle(
                                    computerscare::type::Face::Display)
                              : APP->window->uiFont->handle);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFontSize(vg, size);
    nvgFillColor(vg, ink());
    nvgText(vg, x, y, text.c_str(), nullptr);
    nvgRestore(vg);
  }
  static void rect(NVGcontext* vg, float x, float y, float w, float h,
                   NVGcolor color) {
    nvgBeginPath(vg);
    nvgRect(vg, x, y, w, h);
    nvgFillColor(vg, color);
    nvgFill(vg);
  }
  float dateWidth() const {
    return list->box.size.x >= 580 ? 151 : list->box.size.x >= 395 ? 103 : 0;
  }
  float indent(Version* v) const {
    return 7 + (hierarchical()
                    ? std::min(16.f * v->depth,
                               std::max(0.f, list->box.size.x -
                                                 2 * dateWidth() - 175))
                    : 0);
  }
  void drawPanel(NVGcontext* vg) {
    float w = panel->box.size.x, h = panel->box.size.y;
    label(vg, 21, 29, 206, "Patch versions", 25, true);
    label(vg, 231, 31, w - 259, "Current   " + current->stem + ".vcv", 15);
    auto tab = prefs.recent ? recentTab : treeTab;
    rect(vg, tab->box.pos.x, 84, tab->box.size.x, 3, nvgRGB(25, 89, 74));
    float d = dateWidth(), x = 20 + list->box.size.x - 2 * d;
    label(vg, 30, 105, x - 32, "Patch", 15, true);
    label(vg, x, 105, d, "Created", 15, true);
    label(vg, x + d, 105, d, "Modified", 15, true);
    if (!selected) return;
    std::string filename =
        selected->stem + (selected->path.empty() ? "  (group)" : ".vcv");
    std::string size = selected->path.empty()
                           ? ""
                           : string::f("%.1f KB", selected->bytes / 1024.);
    label(vg, 21, h - 69, w - 152, filename, 15);
    label(vg, w - 121, h - 69, 104, size, 13);
  }
  void drawRows(const DrawArgs& args, int hover) {
    auto* vg = args.vg;
    float w = list->box.size.x, d = dateWidth(), x = w - 2 * d;
    rect(vg, 0, 0, w, list->box.size.y, nvgRGB(213, 223, 216));
    if (rows.empty()) label(vg, 12, 22, w - 24, "No matching versions");
    int first = std::max(0, int(args.clipBox.pos.y / rowHeight));
    int end = std::min(int(rows.size()),
                       int(args.clipBox.getBottom() / rowHeight) + 1);
    for (int i = first; i < end; i++) {
      auto* v = rows[i];
      float top = i * rowHeight, y = top + rowHeight * .5f, left = indent(v);
      if (v == selected || hover == i || i % 2)
        rect(vg, 0, top, w, rowHeight,
             v == selected ? nvgRGB(148, 202, 182)
             : hover == i  ? nvgRGB(190, 215, 202)
                           : nvgRGB(207, 218, 211));
      if (hierarchical()) {
        for (auto* a = v->parent; a; a = a->parent)
          rect(vg, indent(a) + 6, top, 1, rowHeight, nvgRGB(151, 172, 160));
        if (!v->children.empty()) {
          nvgBeginPath(vg);
          nvgMoveTo(vg, left + 3, y - 4);
          if (v->expanded) {
            nvgLineTo(vg, left + 7, y + 3);
            nvgLineTo(vg, left + 11, y - 4);
          } else {
            nvgLineTo(vg, left + 10, y);
            nvgLineTo(vg, left + 3, y + 4);
          }
          nvgStrokeColor(vg, ink());
          nvgStrokeWidth(vg, 1.7f);
          nvgStroke(vg);
        } else
          rect(vg, left + 4, y - 1, 6, 1.5, nvgRGB(96, 124, 109));
        left += 19;
      }
      if (v == current) {
        rect(vg, 0, top, 4, rowHeight, nvgRGB(14, 103, 78));
        label(vg, x - 77, y, 74, "CURRENT", 12, true);
      }
      label(vg, left, y, x - left - (v == current ? 82 : 6),
            v->stem + (v->path.empty() ? "  (group)" : ""), 15);
      if (!v->path.empty() && d) {
        label(vg, x, y, d - 4, date(v->created).substr(0, d < 130 ? 10 : 17),
              13);
        label(vg, x + d, y, d - 4,
              date(v->modified).substr(0, d < 130 ? 10 : 17), 13);
      }
    }
  }
};
}  // namespace cssettings
