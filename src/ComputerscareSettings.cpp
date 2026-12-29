#include "Beekapoo/panel/BeekapooPreferences.hpp"
#include "DevWatcherToolbar.hpp"
#include "Phlooper/Block.hpp"
#include "Phlooper/Dropdown.hpp"
#include "Settings/BranchEditor.hpp"
#include "Settings/PatchSaves.hpp"
#include "Settings/Settings.hpp"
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
  const std::vector<std::string> locations = {
      "Patch folder", "Alongside current patch", "Versions subfolder"};
  menu->addChild(createSubmenuItem(
      "Save location", locations.at(prefs.naming.location),
      [locations](ui::Menu* sub) {
        for (int i = 0; i < 3; i++)
          sub->addChild(createCheckMenuItem(
              locations[i], "", [i] { return prefs.naming.location == i; },
              [i] { prefs.naming.location = i; }));
      }));
  menu->addChild(createSubmenuItem(
      "Version separator", "take" + prefs.naming.separator + "1",
      [](ui::Menu* sub) {
        for (auto sep : separators())
          sub->addChild(createCheckMenuItem(
              sep.empty()  ? "None"
              : sep == " " ? "Space"
                           : sep,
              "take" + sep + "1",
              [sep] { return prefs.naming.separator == sep; },
              [sep] { prefs.naming.separator = sep; }));
      }));
  menu->addChild(createSubmenuItem(
      "Minimum digits", std::to_string(prefs.naming.digits), [](ui::Menu* sub) {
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
  prefs.naming.location =
      json_is_false(json_object_get(root, "folderMode")) ? Alongside : Project;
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
constexpr int mods = RACK_MOD_CTRL | GLFW_MOD_ALT;
void appendPreferences(ui::Menu* menu) {
  addToggle(menu, "Show version toolbar", prefs.toolbar);
  addToggle(menu, "Compact toolbar", prefs.minimal);
  addToggle(menu, "Show computerscare logo in menu bar", prefs.logo);
  addToggle(menu, "Enable save shortcuts", prefs.shortcuts);
  for (bool branch : {false, true}) {
    int& key = branch ? prefs.branchKey : prefs.versionKey;
    menu->addChild(createSubmenuItem(
        branch ? "Branch shortcut" : "Version shortcut", shortcutName(key),
        [branch, &key](ui::Menu* sub) {
          for (int k = GLFW_KEY_A; k <= GLFW_KEY_Z; k++) {
            sub->addChild(createCheckMenuItem(
                shortcutName(k), "", [&key, k] { return key == k; },
                [&key, k] { key = k; },
                k == GLFW_KEY_V ||
                    k == (branch ? prefs.versionKey : prefs.branchKey)));
          }
        }));
  }
  menu->addChild(createCheckMenuItem(
      "Create Beekapoo in Rack menus", "",
      [] { return beekapoo::preferences().showCreateBeekapoo; },
      [] {
        auto& p = beekapoo::preferences();
        p.showCreateBeekapoo = !p.showCreateBeekapoo;
        p.save();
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
    bool branch = matchesLetter(e, prefs.branchKey, mods);
    bool browse = matchesLetter(e, GLFW_KEY_V, mods);
    if (!browse && !branch && !matchesLetter(e, prefs.versionKey, mods)) return;
    if (auto* selected = APP->event->getSelectedWidget()) {
      if (dynamic_cast<ui::TextField*>(selected) ||
          selected->getAncestorOfType<ui::TextField>())
        return;
    }
    for (auto* w : APP->scene->children)
      if (w->isVisible() && dynamic_cast<ui::MenuOverlay*>(w)) return;
    e.consume(this);
    if (browse)
      showVersions();
    else
      saves().savePatch(branch);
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
struct SettingsModule : engine::Module {
  SettingsModule() { config(0, 0, 0, 0); }
};
struct PanelButton : phlooper::WarpedDropdown {
  enum Action { VERSION, BRANCH, TOOLBAR, OPTIONS };
  Action action;
  PanelButton(Action a) : action(a) {
    configure(68, 48, 4, 3, 2.5f, 311 + a * 31);
    textSize = 17;
    showLabel = false;
    if (a == TOOLBAR || a == OPTIONS) {
      faceColor = nvgRGB(62, 62, 62);
      textColor = nvgRGB(245, 245, 245);
    }
  }
  std::shared_ptr<window::Font> labelFont() override {
    return APP->window->loadFont(asset::plugin(
        pluginInstance, "res/fonts/computerscare/ComputerscareDisplay.ttf"));
  }
  bool fitLabel() const override { return true; }
  std::string label() override {
    switch (action) {
      case VERSION:
        return "Version";
      case BRANCH:
        return "Branch";
      case TOOLBAR:
        return "Toolbar";
      default:
        return "...";
    }
  }
  bool isPressed() override {
    return action == TOOLBAR ? prefs.toolbar
                             : APP->event->getDraggedWidget() == this;
  }
  void draw(const DrawArgs& args) override {
    WarpedDropdown::draw(args);
    auto area = labelArea(geometry(isPressed()));
    auto* vg = args.vg;
    auto center = area.getCenter();
    nvgFillColor(vg, foregroundColor());
    if (action == OPTIONS) {
      nvgBeginPath(vg);
      for (int i = -1; i <= 1; i++)
        nvgCircle(vg, center.x + i * 10, center.y, 2.6f);
      nvgFill(vg);
      return;
    }
    auto font = labelFont();
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    auto text = label();
    auto fitted = fitText(vg, text, area);
    float bounds[4];
    nvgFontSize(vg, fitted.size);
    nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds);
    nvgText(vg, center.x - (bounds[0] + bounds[2]) * .5f, fitted.origin.y,
            text.c_str(), nullptr);
  }
  void onDragDrop(const DragDropEvent& e) override {
    if (e.origin != this || e.button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (action == TOOLBAR) {
      prefs.toolbar = !prefs.toolbar;
      installDevWatcherToolbar();
    } else if (action == OPTIONS)
      saves().appendMenu(createMenu());
    else
      saves().savePatch(action == BRANCH);
  }
};
struct SettingsWidget : app::ModuleWidget {
  SettingsWidget(SettingsModule* m) {
    setModule(m);
    box.size = Vec(90, 380);
    for (int i = 0; i < 4; i++) {
      auto* b = new phlooper::WarpedBlock;
      const float edges[] = {0, 54, 194, 335, 380};
      b->configure(Rect(Vec(0, edges[i]),
                        Vec(90, edges[i + 1] - edges[i] + (i == 3 ? 0 : 1))),
                   4, 3, 413 + 47 * i,
                   i == 2 ? nvgRGB(176, 176, 176) : nvgRGB(205, 205, 205));
      addChild(b);
    }
    auto* art = new ComputerscareSVGPanel;
    art->setBackground(APP->window->loadSvg(asset::plugin(
        pluginInstance, "res/panels/ComputerscareSettingsPanel.svg")));
    addChild(art);
    for (int i = 0; i < 4; i++) {
      auto* b = new PanelButton(PanelButton::Action(i));
      b->box.pos = Vec(9, 81 + 56 * i + (i >= 2 ? 28 : 0));
      addChild(b);
    }
  }
  void appendContextMenu(ui::Menu* menu) override {
    menu->addChild(new ui::MenuSeparator);
    saves().appendMenu(menu);
  }
};
}  // namespace cssettings
Model* modelComputerscareSettings =
    createModel<cssettings::SettingsModule, cssettings::SettingsWidget>(
        "computerscare-settings");

json_t* settingsToJson() {
  using namespace cssettings;
#ifndef ARCH_MAC
  // Standalone Rack's Scene saves settings on the UI thread during autosave.
  // This also covers empty patches on platforms without the Cocoa startup hook.
  if (prefs.enabled() && !installed() && APP && APP->scene && APP->window &&
      APP->event)
    installDevWatcherToolbar();
#endif
  auto* root = json_pack("{s:b,s:b,s:b,s:b,s:b,s:i,s:i,s:b}", "versionToolbar",
                         prefs.toolbar, "menuLogo", prefs.logo, "saveShortcuts",
                         prefs.shortcuts, "minimalToolbar", prefs.minimal,
                         "folderMode", prefs.naming.location != Alongside,
                         "versionKey", prefs.versionKey, "branchKey",
                         prefs.branchKey, "recentVersions", prefs.recent);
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
  flag("minimalToolbar", prefs.minimal);
  auto& n = prefs.naming;
  if (json_is_boolean(json_object_get(root, "folderMode")))
    n.location = json_is_false(json_object_get(root, "folderMode")) ? Alongside
                                                                    : Project;
  auto* data = json_object_get(root, "versioning");
  if (json_is_object(data)) {
    auto loc = json_integer_value(json_object_get(data, "location"));
    if (loc >= Project && loc <= Versions) n.location = int(loc);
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
  auto key = [root](const char* name, int fallback) {
    auto v = json_integer_value(json_object_get(root, name));
    return v != GLFW_KEY_V && v >= GLFW_KEY_A && v <= GLFW_KEY_Z ? int(v)
                                                                 : fallback;
  };
  prefs.versionKey = key("versionKey", GLFW_KEY_S);
  prefs.branchKey = key("branchKey", GLFW_KEY_B);
  if (prefs.versionKey == prefs.branchKey) {
    prefs.versionKey = GLFW_KEY_S;
    prefs.branchKey = GLFW_KEY_B;
  }
  installDevWatcherToolbar();
}
