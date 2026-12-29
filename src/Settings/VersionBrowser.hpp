#pragma once
#include "../ComputerscareTypeface.hpp"
#include "../Phlooper/Block.hpp"
#include "../Phlooper/Dropdown.hpp"
#include "VersionFiles.hpp"

namespace cssettings {
struct VersionBrowser : ui::MenuOverlay {
  static constexpr int rowHeight = 30;
  VersionTree tree;
  const std::string currentPath;
  DateOrder order;
  DateColumn activeColumn() const {
    return !hierarchical() && order.column == DateColumn::Default
               ? DateColumn::Modified
               : order.column;
  }
  struct Heading : widget::OpaqueWidget {
    VersionBrowser* owner;
    DateColumn column;
    const char* text;
    Heading(VersionBrowser* owner, DateColumn column, const char* text)
        : owner(owner), column(column), text(text) {}
    void onButton(const ButtonEvent& e) override {
      e.consume(this);
      if (e.action != GLFW_PRESS || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
      auto& order = owner->order;
      order = DateOrder(column, column != DateColumn::Default &&
                                    owner->activeColumn() == column &&
                                    !order.oldest);
      owner->refresh = true;
    }
    void draw(const DrawArgs& args) override {
      bool active =
          owner->activeColumn() == column && column != DateColumn::Default;
      bool hover = APP->event->getHoveredWidget() == this;
      auto color = (active || hover) ? nvgRGB(42, 229, 194) : ink();
      label(args.vg, 0, 17, box.size.x, text, 15, true, color);
      if (!active && !hover) return;
      if (column == DateColumn::Default) return;
      float x = column == DateColumn::Created ? 66 : 76;
      auto* vg = args.vg;
      nvgBeginPath(vg);
      float dir = active && owner->order.oldest ? -1.f : 1.f;
      nvgMoveTo(vg, x - 5, 17 - 3 * dir);
      nvgLineTo(vg, x + 5, 17 - 3 * dir);
      nvgLineTo(vg, x, 17 + 4 * dir);
      nvgClosePath(vg);
      nvgFillColor(vg, color);
      nvgFill(vg);
    }
  };
  Heading *patchHeading = new Heading(this, DateColumn::Default, "Patch"),
          *createdHeading = new Heading(this, DateColumn::Created, "Created"),
          *modifiedHeading =
              new Heading(this, DateColumn::Modified, "Modified");
  Version *current = nullptr, *selected = nullptr;
  std::vector<Version*> rows;
  std::string query;
  bool refresh = true, focus = true;
  WeakPtr<widget::Widget> previous;
  struct Button : phlooper::WarpedDropdown {
    std::string text;
    std::function<void()> action;
    bool enabled = true, active = false;
    std::string label() override { return text; }
    bool fitLabel() const override { return true; }
    bool isPressed() override {
      return active || (enabled && APP->event->getDraggedWidget() == this);
    }
    std::shared_ptr<window::Font> labelFont() override {
      return computerscare::type::font();
    }
    void onDragDrop(const DragDropEvent& e) override {
      if (enabled && e.origin == this && e.button == GLFW_MOUSE_BUTTON_LEFT)
        action();
    }
    void draw(const DrawArgs& args) override {
      bool hover = enabled && APP->event->getHoveredWidget() == this;
      faceColor = active  ? nvgRGB(0, 207, 174)
                  : hover ? nvgRGB(105, 105, 105)
                          : nvgRGB(83, 83, 83);
      textColor = active ? nvgRGB(10, 29, 26) : ink();
      nvgSave(args.vg);
      if (!enabled) nvgGlobalAlpha(args.vg, .42f);
      WarpedDropdown::draw(args);
      nvgRestore(args.vg);
    }
  };
  struct Search : computerscare::type::Field {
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
                    e.pos.x >= owner->indent(row) - 3 &&
                    e.pos.x < owner->indent(row) + 21;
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
  widget::ZoomWidget* searchZoom = new widget::ZoomWidget;
  Search* search = new Search;
  Button *treeTab, *recentTab, *open, *cancel, *loadButton;
  bool hierarchical() const { return !prefs.recent && query.empty(); }
  bool canLoad() const {
    return selected && selected != current && !selected->path.empty();
  }
  Button* button(const char* name, std::function<void()> action) {
    auto* b = new Button;
    b->configure(96, 32, 2.f, 1.f, 1.2f, 1081 + panel->children.size());
    b->textSize = 15;
    b->textInset = 10;
    b->action = action;
    b->text = name;
    panel->addChild(b);
    return b;
  }
  explicit VersionBrowser(const std::string& path) : currentPath(path) {
    bgColor = nvgRGBA(0, 0, 0, 150);
    panel->owner = this;
    addChild(panel);
    frame->configure(Rect(), 5, 1.4f, 1053, nvgRGB(48, 48, 48));
    panel->addChild(frame);
    panel->addChild(patchHeading);
    panel->addChild(createdHeading);
    panel->addChild(modifiedHeading);
    treeTab = button("Tree", [this] { switchView(false); });
    recentTab = button("Recent", [this] { switchView(true); });
    search->owner = this;
    search->placeholder = "Search versions";
    searchZoom->setZoom(1.18f);
    panel->addChild(searchZoom);
    searchZoom->addChild(search);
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
    rows = tree.list(prefs.recent, query, order);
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
    float w = std::min(1440.f, box.size.x - 20),
          h = std::min(980.f, box.size.y - 20);
    panel->box = Rect((box.size - Vec(w, h)) * .5f, Vec(w, h));
    frame->box = panel->box.zeroPos();
    treeTab->active = !prefs.recent;
    recentTab->active = prefs.recent;
    float tabsY = w < 700 ? 102 : 86;
    float tabWidth = std::min(98.f, w * .2f);
    treeTab->box = Rect(Vec(22, tabsY), Vec(tabWidth, 34));
    recentTab->box = Rect(Vec(28 + tabWidth, tabsY), Vec(tabWidth, 34));
    float searchWidth = clamp(w - 2 * tabWidth - 70, 0.f, 360.f);
    searchZoom->box =
        Rect(Vec(w - 26 - searchWidth, tabsY), Vec(searchWidth, 34));
    search->box.size = searchZoom->box.size.div(searchZoom->getZoom());
    float previousHeight = scroll->box.size.y;
    scroll->box =
        Rect(Vec(22, tabsY + 72), Vec(w - 48, std::max(1.f, h - tabsY - 172)));
    if (refresh || query != search->text)
      rebuild();
    else if (selected && previousHeight != scroll->box.size.y)
      select(int(std::find(rows.begin(), rows.end(), selected) - rows.begin()));
    list->box.size = Vec(
        w - 62, std::max(scroll->box.size.y, float(rows.size() * rowHeight)));
    float d = dateWidth(), x = 22 + list->box.size.x - 2 * d;
    patchHeading->box = Rect(Vec(34, tabsY + 38), Vec(64, 34));
    createdHeading->box = Rect(Vec(x, tabsY + 38), Vec(d, 34));
    modifiedHeading->box = Rect(Vec(x + d, tabsY + 38), Vec(d, 34));
    createdHeading->visible = modifiedHeading->visible = d > 0;
    open->enabled = selected && !selected->path.empty();
    float actionWidth = std::min(110.f, w * .22f);
    open->box = Rect(Vec(22, h - 56),
                     Vec(clamp(w - 2 * actionWidth - 70, 1.f, 210.f), 34));
    cancel->box =
        Rect(Vec(w - 34 - 2 * actionWidth, h - 56), Vec(actionWidth, 34));
    loadButton->box =
        Rect(Vec(w - 26 - actionWidth, h - 56), Vec(actionWidth, 34));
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
  static NVGcolor ink() { return nvgRGB(239, 239, 239); }
  static void label(NVGcontext* vg, float x, float y, float width,
                    const std::string& text, float size = 14,
                    bool display = false, NVGcolor color = ink()) {
    if (width <= 0) return;
    nvgSave(vg);
    nvgIntersectScissor(vg, x - 1, y - size, width + 1, 2 * size);
    nvgFontFaceId(vg, display ? computerscare::type::handle(
                                    computerscare::type::Face::Display)
                              : APP->window->uiFont->handle);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFontSize(vg, size);
    nvgFillColor(vg, color);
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
    return list->box.size.x >= 650 ? 187 : list->box.size.x >= 425 ? 112 : 0;
  }
  float indent(Version* v) const {
    return 12 + (hierarchical()
                     ? std::min(26.f * v->depth,
                                std::max(0.f, list->box.size.x -
                                                  2 * dateWidth() - 175))
                     : 0);
  }
  void drawPanel(NVGcontext* vg) {
    float w = panel->box.size.x, h = panel->box.size.y;
    label(vg, 22, 26, w - 48, "Patch versions", 26, true);
    nvgSave(vg);
    float width = std::max(1.f, w - 48), height = treeTab->box.pos.y - 46;
    nvgIntersectScissor(vg, 22, 42, width, height);
    nvgFontFaceId(vg, APP->window->uiFont->handle);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(210, 214, 215));
    for (int size = 15; size >= 11; --size) {
      nvgFontSize(vg, size);
      float bounds[4];
      nvgTextBoxBounds(vg, 0, 0, width, currentPath.c_str(), nullptr, bounds);
      if (bounds[3] <= height || size == 11) break;
    }
    nvgTextBox(vg, 22, 42, width, currentPath.c_str(), nullptr);
    nvgRestore(vg);
    if (!selected) return;
    std::string filename =
        selected->stem + (selected->path.empty() ? "  (group)" : ".vcv");
    std::string size = selected->path.empty()
                           ? ""
                           : string::f("%.1f KB", selected->bytes / 1024.);
    label(vg, 22, h - 78, w - 152, filename, 15);
    label(vg, w - 121, h - 78, 104, size, 14);
  }
  void drawRows(const DrawArgs& args, int hover) {
    auto* vg = args.vg;
    float w = list->box.size.x, d = dateWidth(), x = w - 2 * d;
    rect(vg, 0, 0, w, list->box.size.y, nvgRGB(28, 28, 28));
    if (rows.empty()) label(vg, 12, 22, w - 24, "No matching versions");
    int first = std::max(0, int(args.clipBox.pos.y / rowHeight));
    int end = std::min(int(rows.size()),
                       int(args.clipBox.getBottom() / rowHeight) + 1);
    for (int i = first; i < end; i++) {
      auto* v = rows[i];
      float top = i * rowHeight, y = top + rowHeight * .5f, left = indent(v);
      if (v == selected || hover == i || i % 2)
        rect(vg, 0, top, w, rowHeight,
             v == selected ? nvgRGB(18, 91, 79)
             : hover == i  ? nvgRGB(63, 63, 63)
                           : nvgRGB(34, 34, 34));
      if (hierarchical()) {
        for (auto* a = v->parent; a; a = a->parent)
          rect(vg, indent(a) + 8, top, 1, rowHeight, nvgRGB(80, 80, 80));
        if (!v->children.empty()) {
          nvgBeginPath(vg);
          nvgMoveTo(vg, left, y - 7);
          nvgLineTo(vg, left + 16, y - 8);
          nvgLineTo(vg, left + 17, y + 8);
          nvgLineTo(vg, left + 1, y + 7);
          nvgClosePath(vg);
          nvgFillColor(vg, nvgRGB(31, 222, 187));
          nvgFill(vg);
          auto dark = nvgRGB(15, 38, 34);
          rect(vg, left + 3.5f, y - 1, 10, 2, dark);
          if (!v->expanded) rect(vg, left + 7.5f, y - 5, 2, 10, dark);
        } else {
          rect(vg, left + 6, y - 2, 4, 4, nvgRGB(148, 148, 148));
        }
        left += 26;
      }
      if (v == current) {
        rect(vg, 0, top, 4, rowHeight, nvgRGB(31, 222, 187));
        label(vg, x - 85, y, 82, "CURRENT", 13, true, nvgRGB(60, 240, 205));
      }
      label(vg, left, y, x - left - (v == current ? 92 : 6),
            v->stem + (v->path.empty() ? "  (group)" : ""), 15);
      if (!v->path.empty() && d) {
        label(vg, x, y, d - 4, date(v->created).substr(0, d < 130 ? 10 : 17),
              14, false, nvgRGB(206, 209, 210));
        label(vg, x + d, y, d - 4,
              date(v->modified).substr(0, d < 130 ? 10 : 17), 14, false,
              nvgRGB(206, 209, 210));
      }
    }
  }
};
}  // namespace cssettings
