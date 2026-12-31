#include "Beekapoo/panel/BeekapooPreferences.hpp"
#include "DevWatcherToolbar.hpp"
#include "Phlooper/Block.hpp"
#include "Phlooper/Dropdown.hpp"
#include "Settings/BranchEditor.hpp"
#include "Settings/PatchSaves.hpp"
#include "Settings/Settings.hpp"
#include "Settings/ToolbarIcon.hpp"
#include "Settings/VersionBrowser.hpp"

namespace cssettings {
Preferences prefs;
void showBranchEditor(bool vocabulary) {
  if (!vocabulary && APP->patch->path.empty()) {
    APP->patch->saveDialog();
    if (APP->patch->path.empty()) return;
  }
  APP->scene->addChild(new BranchEditor(vocabulary));
}
void appendVersionPreferences(ui::Menu* menu) {
  const std::vector<std::string> locations = {"Project folder", "Same folder",
                                              "Versions subfolder"};
  menu->addChild(createSubmenuItem(
      "Save location", locations.at(prefs.naming.location),
      [locations](ui::Menu* sub) {
        for (int i = 0; i < 3; i++)
          sub->addChild(createCheckMenuItem(
              locations[i], "", [i] { return prefs.naming.location == i; },
              [i] { prefs.naming.location = i; }));
      }));
  auto first = std::string(prefs.naming.digits - 1, '0') + "1";
  menu->addChild(createSubmenuItem(
      "Version separator", "take" + prefs.naming.separator + first,
      [first](ui::Menu* sub) {
        for (auto sep : separators())
          sub->addChild(createCheckMenuItem(
              sep.empty()  ? "None"
              : sep == " " ? "Space"
                           : sep,
              "take" + sep + first,
              [sep] { return prefs.naming.separator == sep; },
              [sep] { prefs.naming.separator = sep; }));
      }));
  menu->addChild(createSubmenuItem("Minimum digits", first, [](ui::Menu* sub) {
    for (int i = 1; i <= 4; i++)
      sub->addChild(createCheckMenuItem(
          std::string(i - 1, '0') + "1", "",
          [i] { return prefs.naming.digits == i; },
          [i] { prefs.naming.digits = i; }));
  }));
  menu->addChild(createSubmenuItem(
      "Branch names",
      prefs.naming.prompt      ? "Always ask"
      : prefs.naming.useCustom ? "Custom"
                               : "Built-in",
      [](ui::Menu* sub) {
        sub->addChild(createCheckMenuItem(
            "Built-in words", "", [] { return !prefs.naming.useCustom; },
            [] { prefs.naming.useCustom = false; }));
        sub->addChild(createCheckMenuItem(
            "Custom words", "", [] { return prefs.naming.useCustom; },
            [] {
              if (prefs.naming.custom.empty())
                showBranchEditor(true);
              else
                prefs.naming.useCustom = true;
            }));
        sub->addChild(createMenuItem("Edit custom words…", "",
                                     [] { showBranchEditor(true); }));
        addToggle(sub, "Always ask", prefs.naming.prompt);
      }));
  menu->addChild(new ui::MenuSeparator);
  if (!APP->patch->path.empty()) try {
      auto targets = saves().saveTargets(APP->patch->path);
      auto dir = system::getDirectory(targets.version);
      menu->addChild(createMenuLabel("Next version: " +
                                     system::getFilename(targets.version)));
      menu->addChild(createMenuLabel(
          "Next branch: " + (prefs.naming.prompt
                                 ? std::string("Choose name…")
                                 : system::getFilename(targets.branch))));
      menu->addChild(createMenuLabel(std::string(system::isDirectory(dir)
                                                     ? "Folder: "
                                                     : "Create folder: ") +
                                     dir));
    } catch (const std::exception& e) {
      menu->addChild(createMenuLabel(e.what()));
    }
  menu->addChild(createMenuItem("Restore defaults", "", [] {
    auto words = prefs.naming.custom;
    prefs.naming = computerscare::patch_saves::Options{};
    prefs.naming.custom = std::move(words);
  }));
}

void showVersions() {
  if (APP->patch->path.empty()) {
    osdialog_message(OSDIALOG_INFO, OSDIALOG_OK,
                     "Save your patch before browsing versions.");
    return;
  }
  try {
    APP->scene->addChild(new VersionBrowser(APP->patch->path));
  } catch (const std::exception& e) {
    saves().showError(e.what());
  }
}
void loadLegacyPreferences() {
  static bool loaded = false;
  if (loaded) return;
  loaded = true;
  json_error_t error;
  auto* root = json_load_file(
      asset::user("computerscare-patch-saves.json").c_str(), 0, &error);
  if (!root) return;
  if (json_is_boolean(json_object_get(root, "folderMode")))
    prefs.naming.location = json_is_false(json_object_get(root, "folderMode"))
                                ? Alongside
                                : Project;
  prefs.minimal = json_is_true(json_object_get(root, "minimalToolbar"));
  json_decref(root);
}
void addToggle(ui::Menu* menu, const std::string& name, bool& option) {
  menu->addChild(createCheckMenuItem(
      name, "", [&option] { return option; },
      [&option] {
        option = !option;
        installDevWatcherToolbar();
      }));
}
constexpr const char* keyFields[ShortcutCount] = {
    "versionKey", "branchKey", "namedBranchKey", "snapshotKey", "browseKey"};
void appendShortcuts(ui::Menu* menu) {
  addToggle(menu, "Enable shortcuts", prefs.shortcuts);
  menu->addChild(createSubmenuItem(
      "Modifier keys", prefs.modifiers.label, [](ui::Menu* sub) {
        for (auto choice : modifierChoices) {
          auto conflict = prefs.conflict(choice);
          sub->addChild(createCheckMenuItem(
              choice.label, conflict,
              [choice] { return prefs.modifiers.mask == choice.mask; },
              [choice] { prefs.modifiers = choice; }, !conflict.empty()));
        }
      }));
  menu->addChild(new MenuSeparator);
  const char* names[ShortcutCount] = {"Save version", "Save branch",
                                      "Save named branch", "Save Copy",
                                      "Browse versions"};
  for (int i = 0; i < ShortcutCount; i++) {
    menu->addChild(
        createSubmenuItem(names[i], prefs.binding(i), [i](ui::Menu* sub) {
          for (int k = GLFW_KEY_A; k <= GLFW_KEY_Z; k++) {
            bool taken = prefs.keys[i] != k &&
                         std::find(prefs.keys.begin(), prefs.keys.end(), k) !=
                             prefs.keys.end();
            auto* conflict = rackConflict(prefs.modifiers.mask, k);
            sub->addChild(createCheckMenuItem(
                shortcutName(prefs.modifiers, k),
                conflict ? std::string("Rack: ") + conflict
                : taken  ? "In use"
                         : "",
                [i, k] { return prefs.keys[i] == k; },
                [i, k] { prefs.keys[i] = k; }, taken || conflict));
          }
        }));
  }
  menu->addChild(new MenuSeparator);
  menu->addChild(createMenuItem("Restore defaults", "", [] {
    prefs.keys = defaultKeys;
    prefs.modifiers = modifierChoices[0];
  }));
}
void appendPreferences(ui::Menu* menu) {
  menu->addChild(new MenuSeparator);
  menu->addChild(createSubmenuItem("Versioning", "", appendVersionPreferences));
  menu->addChild(createSubmenuItem("Keyboard shortcuts", "", appendShortcuts));
  menu->addChild(createSubmenuItem("Interface", "", [](ui::Menu* sub) {
    addToggle(sub, "Show save confirmations", prefs.confirmations);
    addToggle(sub, "Show version toolbar", prefs.toolbar);
    addToggle(sub, "Compact toolbar", prefs.minimal);
    addToggle(sub, "Show logo in menu bar", prefs.logo);
  }));
  menu->addChild(new MenuSeparator);
  menu->addChild(createSubmenuItem("Beekapoo", "", [](ui::Menu* sub) {
    sub->addChild(createCheckMenuItem(
        "Create Beekapoo in Rack menus", "",
        [] { return beekapoo::preferences().showCreateBeekapoo; },
        [] {
          auto& p = beekapoo::preferences();
          p.showCreateBeekapoo = !p.showCreateBeekapoo;
          p.save();
        }));
  }));
}

struct LogoButton : ui::Button {
  std::shared_ptr<window::Svg> mark;
  LogoButton() {
    box.size = Vec(28, 20);
    mark = APP->window->loadSvg(
        asset::plugin(pluginInstance, "res/panels/SettingsLogo.svg"));
  }
  void onAction(const ActionEvent&) override {
    auto* menu = createMenu();
    menu->box.pos = getAbsoluteOffset(Vec(0, box.size.y));
    saves().appendMenu(menu);
  }
  void draw(const DrawArgs& args) override {
    auto* vg = args.vg;
    if (mark) {
      nvgSave(vg);
      nvgTranslate(vg, 4, -.5f);
      nvgScale(vg, 20 / mark->getSize().x, 23 / mark->getSize().y);
      mark->draw(vg);
      nvgRestore(vg);
    }
  }
};

struct Tools : widget::Widget {
  WeakPtr<LogoButton> logo;
  void sync() {
    box.size = APP->scene->box.size;
    if (logo) {
      logo->setVisible(prefs.logo);
      return;
    }
    auto* bar = APP->scene->menuBar;
    if (!prefs.logo || !bar) return;
    // Rack 2 uses a horizontal layout ending in a flexible status label.
    // Leave the bar untouched if this layout changes.
    for (auto* child : bar->children) {
      auto* layout = dynamic_cast<ui::SequentialLayout*>(child);
      if (!layout) continue;
      for (auto* entry : layout->children) {
        if (!dynamic_cast<ui::Label*>(entry)) continue;
        auto* button = new LogoButton;
        layout->addChildBelow(button, entry);
        logo = button;
        return;
      }
    }
  }
  void step() override { box.size = APP->scene->box.size; }
  void onHoverKey(const HoverKeyEvent& e) override {
    if (!prefs.shortcuts || e.action != GLFW_PRESS ||
        APP->scene->browser->isVisible())
      return;
    auto key = std::find_if(prefs.keys.begin(), prefs.keys.end(), [&](int k) {
      return matchesLetter(e, k, prefs.modifiers.mask);
    });
    if (key == prefs.keys.end()) return;
    auto command = static_cast<Shortcut>(key - prefs.keys.begin());
    if ((command == SaveCopy || command == Browse) && APP->patch->path.empty())
      return;
    if (auto* selected = APP->event->getSelectedWidget()) {
      if (dynamic_cast<ui::TextField*>(selected) ||
          selected->getAncestorOfType<ui::TextField>())
        return;
    }
    for (auto* w : APP->scene->children)
      if (w->isVisible() && dynamic_cast<ui::MenuOverlay*>(w)) return;
    e.consume(this);
    switch (command) {
      case SaveVersion:
        saves().savePatch(false);
        break;
      case SaveBranch:
        saves().savePatch(true);
        break;
      case NamedBranch:
        showBranchEditor(false);
        break;
      case SaveCopy:
        saves().savePatch(false, true);
        break;
      case Browse:
        showVersions();
        break;
      default:
        break;
    }
  }
};
static WeakPtr<Tools> tools;
bool installed() { return tools.get() != nullptr; }
void installTools() {
  if (!tools || tools->parent != APP->scene) {
    if (!prefs.enabled()) return;
    auto* t = new Tools;
    APP->scene->addChild(t);
    tools = t;
  }
  tools->sync();
}
struct VatchPersionsModule : engine::Module {
  VatchPersionsModule() { config(0, 0, 0, 0); }
};
struct PanelButton : phlooper::WarpedDropdown {
  enum Action {
    VERSION,
    BRANCH,
    SAVE_COPY,
    BROWSE,
    TOOLBAR,
    MENU,
    OPTIONS,
    COUNT
  };
  Action action;
  std::shared_ptr<window::Svg> mark;
  PanelButton(Action a) : action(a) {
    if (a == MENU)
      mark = APP->window->loadSvg(
          asset::plugin(pluginInstance, "res/panels/SettingsLogo.svg"));
    configure(43, a < TOOLBAR ? 39 : 23, 3, 2, 1.5f, 311 + a * 31);
    textSize = 13;
    showLabel = false;
    faceColor = a < BROWSE ? nvgRGB(78, 78, 78) : nvgRGB(58, 58, 58);
    textColor = nvgRGB(245, 245, 245);
  }
  std::shared_ptr<window::Font> labelFont() override {
    return APP->window->loadFont(asset::plugin(
        pluginInstance, "res/fonts/computerscare/ComputerscareDisplay.ttf"));
  }
  bool fitLabel() const override { return true; }
  std::string label() override {
    static const char* labels[] = {"Version", "Branch", "Copy",   "Browse",
                                   "Toolbar", "Menu",   "Options"};
    return labels[action];
  }
  WeakPtr<ui::Tooltip> tip;
  ~PanelButton() override { clearTip(); }
  void clearTip() {
    if (tip) tip->requestDelete();
    tip = nullptr;
  }
  void onEnter(const EnterEvent& e) override {
    WarpedDropdown::onEnter(e);
    if (!settings::tooltips || tip) return;
    static const char* descriptions[] = {
        "Save and switch to the next version",
        "Save a new branch. Shift-click to name it",
        "Save a copy and keep this patch open",
        "Browse saved versions",
        "Show or hide the version toolbar",
        "Show or hide the computerscare menu",
        "Versioning, shortcuts and other settings"};
    auto* t = new ui::Tooltip;
    t->text = descriptions[action];
    tip = t;
    APP->scene->addChild(t);
  }
  void onLeave(const LeaveEvent& e) override {
    clearTip();
    WarpedDropdown::onLeave(e);
  }
  bool isPressed() override {
    if (action == MENU) return prefs.logo;
    return action == TOOLBAR ? prefs.toolbar
                             : APP->event->getDraggedWidget() == this;
  }
  void draw(const DrawArgs& args) override {
    WarpedDropdown::draw(args);
    auto area = labelArea(geometry(isPressed()));
    auto* vg = args.vg;
    auto center = area.getCenter();
    nvgFillColor(vg, foregroundColor());
    if (action < TOOLBAR) {
      static const ToolbarIcon icons[] = {
          ToolbarIcon::Version, ToolbarIcon::Branch, ToolbarIcon::SaveCopy,
          ToolbarIcon::Browse};
      float iconHeight = area.size.y * .60f;
      nvgSave(vg);
      nvgStrokeColor(vg, foregroundColor());
      nvgTranslate(vg, center.x, area.pos.y + iconHeight * .52f);
      nvgScale(vg, 1.32f, 1.32f);
      drawToolbarIcon(vg, icons[action]);
      nvgRestore(vg);
      area.pos.y += iconHeight;
      area.size.y -= iconHeight;
    }
    auto font = labelFont();
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    if (mark) {
      nvgSave(vg);
      nvgTranslate(vg, area.pos.x, center.y - 5.5f);
      nvgScale(vg, 10 / mark->getSize().x, 11 / mark->getSize().y);
      mark->draw(vg);
      nvgRestore(vg);
      area.pos.x += 12;
      area.size.x -= 12;
    }
    auto text = label();
    auto fitted = fitText(vg, text, area);
    float bounds[4];
    nvgFontSize(vg, fitted.size);
    nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds);
    nvgText(vg, area.getCenter().x - (bounds[0] + bounds[2]) * .5f,
            fitted.origin.y, text.c_str(), nullptr);
  }
  void onDragDrop(const DragDropEvent& e) override {
    if (e.origin != this || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
    clearTip();
    if (action == TOOLBAR || action == MENU) {
      bool& active = action == TOOLBAR ? prefs.toolbar : prefs.logo;
      active = !active;
      installDevWatcherToolbar();
    } else if (action == OPTIONS)
      saves().appendMenu(createMenu());
    else if (action == SAVE_COPY) {
      if (APP->patch->path.empty())
        osdialog_message(OSDIALOG_INFO, OSDIALOG_OK,
                         "Save your patch before saving a copy.");
      else
        saves().savePatch(false, true);
    } else if (action == BROWSE)
      showVersions();
    else if (action == BRANCH)
      saves().clickBranch();
    else
      saves().savePatch(false);
  }
};
struct VatchPersionsWidget : app::ModuleWidget {
  VatchPersionsWidget(VatchPersionsModule* m) {
    setModule(m);
    box.size = Vec(60, 380);
    auto* background = new phlooper::WarpedBlock;
    background->configure(Rect(Vec(), box.size), 4, 3, 413, nvgRGB(36, 36, 36));
    addChild(background);
    auto* art = new ComputerscareSVGPanel;
    art->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareVatchPersionsPanel.svg")));
    addChild(art);
    const float y[PanelButton::COUNT] = {46, 92, 138, 205, 250, 277, 307};
    for (int i = 0; i < PanelButton::COUNT; ++i) {
      auto* b = new PanelButton(PanelButton::Action(i));
      float x = (box.size.x - b->box.size.x) / 2 - 1;
      b->box.pos = Vec(x, y[i]);
      addChild(b);
    }
  }
  void appendContextMenu(ui::Menu* menu) override {
    menu->addChild(new ui::MenuSeparator);
    saves().appendMenu(menu);
  }
};
}  // namespace cssettings
Model* modelComputerscareVatchPersions =
    createModel<cssettings::VatchPersionsModule,
                cssettings::VatchPersionsWidget>(
        "computerscare-vatch-persions");

json_t* settingsToJson() {
  using namespace cssettings;
#ifndef ARCH_MAC
  // Standalone Rack's Scene saves settings on the UI thread during autosave.
  // This also covers empty patches on platforms without the Cocoa startup hook.
  if (prefs.enabled() && !installed() && APP && APP->scene && APP->window &&
      APP->event)
    installDevWatcherToolbar();
#endif
  auto* root = json_pack("{s:b,s:b,s:b,s:b,s:b,s:b}", "versionToolbar",
                         prefs.toolbar, "menuLogo", prefs.logo, "saveShortcuts",
                         prefs.shortcuts, "minimalToolbar", prefs.minimal,
                         "folderMode", prefs.naming.location != Alongside,
                         "recentVersions", prefs.recent);
  json_object_set_new(root, "saveConfirmations",
                      json_boolean(prefs.confirmations));
  json_object_set_new(root, "shortcutModifiers",
                      json_string(prefs.modifiers.id));
  for (int i = 0; i < ShortcutCount; i++)
    json_object_set_new(root, keyFields[i], json_integer(prefs.keys[i]));
  auto& n = prefs.naming;
  std::string words;
  for (auto& w : n.custom) words += w + "\n";
  json_object_set_new(
      root, "versioning",
      json_pack("{s:i,s:s,s:i,s:b,s:b,s:s}", "location", n.location,
                "separator", n.separator.c_str(), "digits", n.digits, "prompt",
                n.prompt, "useCustom", n.useCustom, "words", words.c_str()));
  return root;
}
void settingsFromJson(json_t* root) {
  using namespace cssettings;
  loadLegacyPreferences();
  auto flag = [root](const char* name, bool& target) {
    auto* v = json_object_get(root, name);
    if (json_is_boolean(v)) target = json_is_true(v);
  };
  flag("recentVersions", prefs.recent);
  flag("versionToolbar", prefs.toolbar);
  flag("menuLogo", prefs.logo);
  flag("saveShortcuts", prefs.shortcuts);
  flag("saveConfirmations", prefs.confirmations);
  flag("minimalToolbar", prefs.minimal);
  auto& n = prefs.naming;
  if (json_is_boolean(json_object_get(root, "folderMode")))
    n.location = json_is_false(json_object_get(root, "folderMode")) ? Alongside
                                                                    : Project;
  auto* data = json_object_get(root, "versioning");
  if (json_is_object(data)) {
    auto loc = json_integer_value(json_object_get(data, "location"));
    if (json_is_integer(json_object_get(data, "location")) && loc >= Project &&
        loc <= Versions)
      n.location = int(loc);
    auto digits = json_integer_value(json_object_get(data, "digits"));
    n.digits = digits >= 1 && digits <= 4 ? int(digits) : 1;
    auto* sep = json_string_value(json_object_get(data, "separator"));
    n.separator = sep && std::find(separators().begin(), separators().end(),
                                   sep) != separators().end()
                      ? sep
                      : "";
    n.prompt = json_is_true(json_object_get(data, "prompt"));
    auto* text = json_string_value(json_object_get(data, "words"));
    n.custom.clear();
    if (text && *text) try {
        n.custom = parseWords(text);
      } catch (const std::invalid_argument&) {
      }
    n.useCustom =
        !n.custom.empty() && json_is_true(json_object_get(data, "useCustom"));
  }
  // Keep existing assignments even when they use a new action's default.
  prefs.keys.fill(0);
  for (int i = 0; i < ShortcutCount; i++) {
    auto k = json_integer_value(json_object_get(root, keyFields[i]));
    if (k >= GLFW_KEY_A && k <= GLFW_KEY_Z &&
        std::find(prefs.keys.begin(), prefs.keys.end(), k) == prefs.keys.end())
      prefs.keys[i] = int(k);
  }
  for (auto& k : prefs.keys)
    if (!k)
      for (int candidate : defaultKeys)
        if (std::find(prefs.keys.begin(), prefs.keys.end(), candidate) ==
            prefs.keys.end()) {
          k = candidate;
          break;
        }
  prefs.modifiers = modifierChoices[0];
  if (auto* id = json_string_value(json_object_get(root, "shortcutModifiers")))
    for (auto choice : modifierChoices)
      if (std::string(id) == choice.id && prefs.conflict(choice).empty())
        prefs.modifiers = choice;
  installDevWatcherToolbar();
}
