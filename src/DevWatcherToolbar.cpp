#include "DevWatcherToolbar.hpp"

#include <osdialog.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <functional>
#include <history.hpp>
#include <map>
#include <patch.hpp>
#include <stdexcept>

#ifdef ARCH_MAC
#include <dispatch/dispatch.h>
#endif

#include "Computerscare.hpp"
#include "PatchSaveNaming.hpp"

namespace {
struct WatcherButton : ui::Button {
  std::function<void()> action;
  std::function<std::string()> tooltip;
  bool enabled = true;
  int icon = 0;
  WeakPtr<ui::Tooltip> tip;
  ~WatcherButton() override { clearTip(); }
  void clearTip() {
    if (tip) tip->requestDelete();
    tip = nullptr;
  }
  void onEnter(const EnterEvent& e) override {
    ui::Button::onEnter(e);
    if (!icon && !tooltip) return;
    clearTip();
    auto* t = new ui::Tooltip;
    t->text = tooltip ? tooltip() : text;
    tip = t;
    APP->scene->addChild(t);
  }
  void onLeave(const LeaveEvent& e) override {
    clearTip();
    ui::Button::onLeave(e);
  }
  void onAction(const ActionEvent&) override {
    if (enabled) action();
  }
  void draw(const DrawArgs& args) override {
    nvgSave(args.vg);
    if (!enabled) nvgGlobalAlpha(args.vg, .4f);
    std::string label = text;
    if (icon) text.clear();
    ui::Button::draw(args);
    text = label;
    if (icon) {
      auto* vg = args.vg;
      nvgTranslate(vg, box.size.x * .5f, box.size.y * .5f);
      nvgStrokeColor(vg, nvgRGB(222, 227, 225));
      nvgFillColor(vg, nvgRGB(222, 227, 225));
      nvgStrokeWidth(vg, 1.3f);
      nvgBeginPath(vg);
      if (icon == 1) {
        nvgRect(vg, -4, -5, 2.5f, 10);
        nvgRect(vg, 1.5f, -5, 2.5f, 10);
        nvgFill(vg);
      } else if (icon == 2) {
        nvgMoveTo(vg, -3, -5);
        nvgLineTo(vg, 5, 0);
        nvgLineTo(vg, -3, 5);
        nvgClosePath(vg);
        nvgFill(vg);
      } else if (icon == 3) {
        nvgMoveTo(vg, -5, -5);
        nvgLineTo(vg, 3, -5);
        nvgLineTo(vg, 5, -3);
        nvgLineTo(vg, 5, 5);
        nvgLineTo(vg, -5, 5);
        nvgClosePath(vg);
        nvgRect(vg, -2, -5, 4, 4);
        nvgRect(vg, -3, 1, 6, 4);
        nvgStroke(vg);
      } else if (icon == 4 || icon == 5) {
        // The toolbar is anchored on the right, so it expands left.
        const float direction = icon == 5 ? -1.f : 1.f;
        for (float x : {-2.5f, 2.5f}) {
          nvgMoveTo(vg, x - direction * 2.f, -4.5f);
          nvgLineTo(vg, x + direction * 2.f, 0);
          nvgLineTo(vg, x - direction * 2.f, 4.5f);
        }
        nvgStroke(vg);
      } else if (icon == 6) {
        // Clockwise rebuild arrow.
        nvgArc(vg, 0, 0, 5, 0, 5.65f, NVG_CW);
        nvgStroke(vg);
        nvgBeginPath(vg);
        nvgMoveTo(vg, 5, -6);
        nvgLineTo(vg, 5, -1);
        nvgLineTo(vg, 0, -2);
        nvgClosePath(vg);
        nvgFill(vg);
      }
    }
    nvgRestore(args.vg);
  }
};
// Match the web app's assets/app-icons/icon-config.json.
NVGcolor worktreeColor(const std::string& slot) {
  if (slot == "alpha") return nvgRGB(240, 210, 130);
  if (slot == "bravo") return nvgRGB(230, 140, 140);
  if (slot == "charlie") return nvgRGB(140, 200, 140);
  if (slot == "delta") return nvgRGB(180, 150, 210);
  return nvgRGB(130, 170, 230);
}

// The web favicon's face in its original SVG coordinates. Draw it directly
// so small toolbar icons stay sharp across zoom and window changes.
void drawWorktreeLogo(NVGcontext* vg, NVGcolor color, float size) {
  nvgSave(vg);
  nvgTranslate(vg, 3, (28 - size) / 2);
  nvgBeginPath(vg);
  nvgRoundedRect(vg, 0, 0, size, size, size / 8);
  nvgFillColor(vg, color);
  nvgFill(vg);
  float scale = size * .8f / 32.765f;
  nvgTranslate(vg, (size - 27.678f * scale) / 2, size * .1f);
  nvgScale(vg, scale, scale);
  nvgTransform(vg, 1.47915f, -.4683f, 0, 1.84479f, -17.683f, -3.468f);
  nvgBeginPath(vg);
  auto polygon = [&](std::initializer_list<Vec> points) {
    bool first = true;
    for (Vec pt : points) {
      if (first)
        nvgMoveTo(vg, pt.x, pt.y);
      else
        nvgLineTo(vg, pt.x, pt.y);
      first = false;
    }
    nvgClosePath(vg);
  };
  polygon({{19.35, 9.2}, {11.99, 9.32}, {11.99, 13.32}, {19.98, 13.32}});
  polygon({{18.66, 10.66}, {18.66, 11.99}, {14.67, 11.99}, {14.67, 10.66}});
  nvgPathWinding(vg, NVG_HOLE);
  polygon({{29.32, 9.32}, {21.33, 9.32}, {21.33, 13.32}, {29.32, 13.32}});
  polygon({{26.64, 10.66}, {27.23, 12.11}, {23.47, 12.2}, {23.47, 10.87}});
  nvgPathWinding(vg, NVG_HOLE);
  polygon({{21.33, 14.67},
           {20, 14.67},
           {20, 18.66},
           {23.47, 18.7},
           {23.47, 16.68},
           {21.33, 16.56}});
  polygon({{30.22, 19.9},
           {11.95, 20.01},
           {11.95, 22.68},
           {14.65, 22.68},
           {14.65, 21.34},
           {27.97, 21.34},
           {27.97, 22.68},
           {30.67, 22.68}});
  nvgFillColor(vg, nvgRGB(14, 14, 5));
  nvgFill(vg);
  nvgRestore(vg);
}

struct WatcherToolbar : widget::OpaqueWidget {
  std::string control, state = "offline";
  // Identify the loaded build even while a different checkout is compiling.
  static std::string environment(const char* key) {
    const char* value = std::getenv(key);
    return value ? value : "";
  }
  const std::string branch = environment("VCVMON_BRANCH");
  const std::string worktree = environment("VCVMON_WORKTREE");
  const NVGcolor accent = worktreeColor(worktree);
  WeakPtr<ui::Tooltip> identityTip;
  bool hasIdentity() const {
    return !control.empty() && !branch.empty() && !worktree.empty();
  }
  void clearIdentityTip() {
    if (identityTip) identityTip->requestDelete();
    identityTip = nullptr;
  }
  ~WatcherToolbar() override { clearIdentityTip(); }
  void onEnter(const EnterEvent& e) override {
    widget::OpaqueWidget::onEnter(e);
    if (!hasIdentity() || identityTip) return;
    auto* tip = new ui::Tooltip;
    tip->text = "Worktree: " + worktree + "\nBranch: " + branch;
    identityTip = tip;
    APP->scene->addChild(tip);
  }
  void onLeave(const LeaveEvent& e) override {
    clearIdentityTip();
    widget::OpaqueWidget::onLeave(e);
  }
  double nextPoll = 0.;
  WatcherButton* pause = nullptr;
  WatcherButton* rebuild = nullptr;
  WatcherButton* saveNext = nullptr;
  WatcherButton* saveBranch = nullptr;
  WatcherButton *options = nullptr, *sizeToggle = nullptr;
  bool folderMode = true, minimal = false;
  std::string plannedSource, plannedDirectory;
  unsigned branchStart = 0;
  struct SaveTargets {
    std::string version, branch;
  };
  static const char* folderMarker() {
    return ".computerscare-patch-folder.json";
  }
  std::string settingsPath() {
    return asset::user("computerscare-patch-saves.json");
  }
  void writeJson(const std::string& path, json_t* value) {
    std::string temporary = path + ".tmp";
    int result = json_dump_file(value, temporary.c_str(), JSON_INDENT(2));
    json_decref(value);
    if (result != 0 || !system::rename(temporary, path)) {
      system::remove(temporary);
      throw std::runtime_error("Could not write " + path);
    }
  }
  bool managedFolder(const std::string& directory) {
    std::string path = system::join(directory, folderMarker());
    if (!system::exists(path)) return false;
    json_error_t error;
    json_t* root = json_load_file(path.c_str(), 0, &error);
    bool valid = root && json_integer_value(json_object_get(
                             root, "computerscarePatchFolder")) == 1;
    if (root) json_decref(root);
    if (!valid)
      throw std::runtime_error("Unrecognized patch-folder marker: " + path);
    return true;
  }
  std::string saveDirectory(const std::string& source, bool create) {
    std::string directory = system::getDirectory(source);
    if (!folderMode) return directory;
    if (managedFolder(directory)) return directory;
    std::string stem = system::getStem(source);
    // Also reuse a manually created patchxyz/patchxyz.vcv folder.
    if (system::getFilename(directory) != stem)
      directory = system::join(directory, stem);
    if (create) {
      if (!system::isDirectory(directory) &&
          !system::createDirectories(directory))
        throw std::runtime_error("Could not create patch folder: " + directory);
      if (!managedFolder(directory)) {
        json_t* marker = json_object();
        json_object_set_new(marker, "computerscarePatchFolder",
                            json_integer(1));
        json_object_set_new(marker, "initialFile",
                            json_string(system::getFilename(source).c_str()));
        writeJson(system::join(directory, folderMarker()), marker);
      }
    }
    return directory;
  }
  SaveTargets saveTargets(const std::string& source) {
    const std::string directory = saveDirectory(source, false);
    // Keep the random branch choice stable across menus, tooltips and saving.
    if (source != plannedSource || directory != plannedDirectory) {
      plannedSource = source;
      plannedDirectory = directory;
      branchStart =
          random::u32() % unsigned(computerscare::patch_saves::words().size());
    }
    std::vector<std::string> existing;
    if (system::isDirectory(directory))
      for (const auto& path : system::getEntries(directory))
        existing.push_back(system::getFilename(path));
    const auto stem = system::getStem(source);
    SaveTargets targets;
    targets.version = system::join(
        directory, computerscare::patch_saves::nextFilename(stem, existing));
    while (system::exists(targets.version))
      targets.version = system::join(
          directory, computerscare::patch_saves::nextFilename(
                         system::getStem(targets.version), existing));
    computerscare::patch_saves::BranchCandidates candidates(stem, existing,
                                                            branchStart);
    do {
      targets.branch = system::join(directory, candidates.next());
    } while (system::exists(targets.branch));
    return targets;
  }
  std::string saveTooltip(bool branch) {
    const auto& source = APP->patch->path;
    if (source.empty())
      return "Current patch: Unsaved\nChoose a filename first";
    try {
      auto targets = saveTargets(source);
      return "Current patch: " + system::getFilename(source) + "\n" +
             (branch ? "Save branch: " : "Save version: ") +
             system::getFilename(branch ? targets.branch : targets.version);
    } catch (const std::exception& error) {
      return error.what();
    }
  }
  void showError(const std::string& message) {
    WARN("Patch save: %s", message.c_str());
    osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, message.c_str());
  }
  void openOptions() {
    auto* menu = createMenu();
    menu->addChild(createMenuLabel("Patch saves"));
    const auto source = APP->patch->path;
    menu->addChild(createMenuLabel(
        "Current patch: " + (source.empty() ? std::string("Unsaved")
                                            : system::getFilename(source))));
    try {
      auto targets = source.empty() ? SaveTargets{} : saveTargets(source);
      menu->addChild(createMenuItem("Save version",
                                    source.empty()
                                        ? "Choose filename…"
                                        : system::getFilename(targets.version),
                                    [this] { savePatch(false); }));
      menu->addChild(createMenuItem("Save branch",
                                    source.empty()
                                        ? "Choose filename…"
                                        : system::getFilename(targets.branch),
                                    [this] { savePatch(true); }));
    } catch (const std::exception& error) {
      menu->addChild(createMenuLabel(error.what()));
    }
    menu->addChild(new MenuSeparator);
    menu->addChild(createCheckMenuItem(
        "Save in patch folder", "", [this]() { return folderMode; },
        [this]() {
          try {
            json_t* settings = json_object();
            json_object_set_new(settings, "folderMode",
                                json_boolean(!folderMode));
            json_object_set_new(settings, "minimalToolbar",
                                json_boolean(minimal));
            writeJson(settingsPath(), settings);
            folderMode = !folderMode;
          } catch (const std::exception& error) {
            showError(error.what());
          }
        }));
    if (!APP->patch->path.empty()) {
      try {
        std::string directory = saveDirectory(APP->patch->path, false);
        menu->addChild(
            createMenuLabel("Folder: " + system::getFilename(directory)));
        menu->addChild(createMenuItem("Copy folder path", "", [directory]() {
          glfwSetClipboardString(APP->window->win, directory.c_str());
        }));
      } catch (const std::exception& error) {
        menu->addChild(createMenuLabel(error.what()));
      }
    }
  }
  void savePatch(bool branch) {
    if (APP->patch->path.empty()) APP->patch->saveDialog();
    const std::string source = APP->patch->path;
    if (source.empty()) return;
    auto* button = branch ? saveBranch : saveNext;
    int previousSavedIndex = APP->history->savedIndex;
    try {
      saveDirectory(source, true);
      const auto targets = saveTargets(source);
      const auto& target = branch ? targets.branch : targets.version;
      // Match Rack Save As: serialize a clean history state; restore on
      // failure.
      APP->history->setSaved();
      APP->patch->save(target);
      APP->patch->path = target;
      APP->patch->pushRecentPath(target);
      saveNext->clearTip();
      saveBranch->clearTip();
      button->text = branch ? "Save branch" : "Save version";
    } catch (const std::exception& error) {
      APP->history->savedIndex = previousSavedIndex;
      button->text = "Save failed";
      showError(error.what());
    }
  }
  WatcherToolbar(const std::string& path) : control(path) {
    json_error_t error;
    json_t* settings = json_load_file(settingsPath().c_str(), 0, &error);
    json_t* mode = settings ? json_object_get(settings, "folderMode") : nullptr;
    if (json_is_boolean(mode)) folderMode = json_boolean_value(mode);
    minimal = json_is_true(json_object_get(settings, "minimalToolbar"));
    if (settings) json_decref(settings);
    box.size = Vec(635, 28);
    pause = new WatcherButton;
    pause->box = Rect(Vec(205, 4), Vec(75, 20));
    pause->action = [this]() {
      command(state == "paused" || state == "queued" ? "resume" : "pause");
    };
    addChild(pause);
    rebuild = new WatcherButton;
    rebuild->text = "Rebuild";
    rebuild->action = [this]() { command("rebuild"); };
    addChild(rebuild);
    saveNext = new WatcherButton;
    saveNext->text = "Save version";
    saveNext->box = Rect(Vec(368, 4), Vec(95, 20));
    saveNext->action = [this]() { savePatch(false); };
    saveNext->tooltip = [this]() { return saveTooltip(false); };
    addChild(saveNext);
    saveBranch = new WatcherButton;
    saveBranch->text = "Save branch";
    saveBranch->box = Rect(Vec(468, 4), Vec(92, 20));
    saveBranch->action = [this]() { savePatch(true); };
    saveBranch->tooltip = [this]() { return saveTooltip(true); };
    addChild(saveBranch);
    options = new WatcherButton;
    options->text = "Options";
    options->box = Rect(Vec(565, 4), Vec(62, 20));
    options->action = [this]() { openOptions(); };
    addChild(options);
    sizeToggle = new WatcherButton;
    sizeToggle->action = [this] {
      minimal = !minimal;
      layout();
      try {
        auto* settings = json_object();
        json_object_set_new(settings, "folderMode", json_boolean(folderMode));
        json_object_set_new(settings, "minimalToolbar", json_boolean(minimal));
        writeJson(settingsPath(), settings);
      } catch (const std::exception& error) {
        showError(error.what());
      }
    };
    addChild(sizeToggle);
    layout();
  }
  void layout() {
    box.size = Vec(minimal ? 118 : 663, 28);
    pause->box = Rect(Vec(minimal ? 25 : 205, 4), Vec(minimal ? 20 : 75, 20));
    rebuild->box = Rect(Vec(minimal ? 48 : 285, 4), Vec(minimal ? 20 : 78, 20));
    rebuild->icon = minimal ? 6 : 0;
    rebuild->clearTip();
    saveNext->box =
        Rect(Vec(minimal ? 71 : 368, 4), Vec(minimal ? 20 : 95, 20));
    sizeToggle->box = Rect(Vec(minimal ? 94 : 635, 4), Vec(20, 20));
    sizeToggle->icon = minimal ? 5 : 4;
    sizeToggle->text = minimal ? "Expand toolbar" : "Minimize toolbar";
    sizeToggle->clearTip();
    for (auto* b : {saveBranch, options}) {
      b->visible = !minimal;
      b->clearTip();
    }
    pause->icon =
        minimal ? (state == "paused" || state == "queued" ? 2 : 1) : 0;
    saveNext->icon = minimal ? 3 : 0;
    if (hasIdentity() && !minimal) {
      box.size.y += 18.f;
    }
    if (parent)
      box.pos.x = std::max(4.f, parent->box.size.x - box.size.x - 10.f);
  }
  void onButton(const ButtonEvent& e) override {
    if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
      openOptions();
      e.consume(this);
      return;
    }
    widget::OpaqueWidget::onButton(e);
  }
  void command(const std::string& value) {
    if (state == "offline" || state == "stopped" || state == "building") return;
    std::string temporary = control + ".command.tmp";
    {
      std::ofstream file(temporary);
      file << value << '\n';
      if (!file) return;
    }
    std::rename(temporary.c_str(), (control + ".command").c_str());
  }
  void step() override {
    if (parent)
      box.pos =
          Vec(std::max(4.f, parent->box.size.x - box.size.x - 10.f), 34.f);
    double now = system::getTime();
    if (now >= nextPoll) {
      nextPoll = now + .25;
      std::ifstream file(control + ".status");
      long long heartbeat = 0;
      std::string current;
      file >> current >> heartbeat;
      auto age = std::time(nullptr) - heartbeat;
      state = file && age >= 0 && age < (current == "building" ? 600 : 5)
                  ? current
                  : "offline";
      pause->text = state == "paused" || state == "queued" ? "Resume" : "Pause";
      pause->icon =
          minimal ? (state == "paused" || state == "queued" ? 2 : 1) : 0;
      pause->enabled = rebuild->enabled =
          state != "offline" && state != "stopped" && state != "building";
    }
    widget::OpaqueWidget::step();
  }
  void draw(const DrawArgs& args) override {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 3);
    nvgFillColor(args.vg, nvgRGBA(25, 29, 31, 245));
    nvgFill(args.vg);
    const char* label = state == "watching"   ? "Watching"
                        : state == "paused"   ? "Paused"
                        : state == "queued"   ? "Changes queued"
                        : state == "building" ? "Building"
                        : state == "failed"   ? "Build failed"
                        : state == "stopped"  ? "Stopped"
                                              : "Offline";
    if (hasIdentity()) drawWorktreeLogo(args.vg, accent, minimal ? 19 : 22);
    nvgBeginPath(args.vg);
    nvgCircle(args.vg, hasIdentity() ? (minimal ? 20 : 34) : 12,
              hasIdentity() && minimal ? 23 : 14, 3);
    if (minimal && hasIdentity()) {
      nvgStrokeWidth(args.vg, 2);
      nvgStrokeColor(args.vg, nvgRGB(25, 29, 31));
      nvgStroke(args.vg);
    }
    nvgFillColor(args.vg, state == "watching" ? nvgRGB(36, 201, 166)
                          : state == "failed" ? nvgRGB(245, 93, 86)
                                              : nvgRGB(238, 202, 105));
    nvgFill(args.vg);
    auto font = APP->window->uiFont;
    nvgFontFaceId(args.vg, font->handle);
    nvgFontSize(args.vg, 12);
    nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgFillColor(args.vg, nvgRGB(230, 233, 232));
    std::string caption = std::string("vcvmon  ") + label;
    if (!minimal)
      nvgText(args.vg, hasIdentity() ? 43 : 22, 14, caption.c_str(), nullptr);
    if (hasIdentity() && !minimal) {
      nvgSave(args.vg);
      nvgIntersectScissor(args.vg, 6, 27, box.size.x - 12, 18);
      nvgFontSize(args.vg, 11);
      float x = 8;
      auto field = [&](const char* name, const char* value) {
        nvgFillColor(args.vg, nvgRGB(160, 177, 181));
        x = nvgText(args.vg, x, 35, name, nullptr);
        nvgFillColor(args.vg, accent);
        x = nvgText(args.vg, x, 35, value, nullptr) + 14;
      };
      field("Worktree  ", worktree.c_str());
      field("Branch  ", branch.c_str());
      nvgRestore(args.vg);
    }
    widget::OpaqueWidget::draw(args);
  }
};
std::map<app::Scene*, WeakPtr<WatcherToolbar>> toolbars;
#ifdef ARCH_MAC
bool startupRetryQueued = false;
void retryAfterUiStartup() {
  if (startupRetryQueued) return;
  startupRetryQueued = true;
  // GLFW services the main queue while polling Cocoa events. This runs on
  // Rack's UI thread, after plugin init, even with no computerscare widgets.
  dispatch_after_f(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_MSEC),
                   dispatch_get_main_queue(), nullptr, [](void*) {
                     startupRetryQueued = false;
                     installDevWatcherToolbar();
                   });
}
#endif
}  // namespace
void installDevWatcherToolbar() {
  // Plugin init runs before Rack creates its UI. Never cache an initially
  // absent environment or a detached widget forever.
  const char* value = std::getenv("VCVMON_CONTROL");
  static bool loggedMissing = false, loggedDeferred = false;
  if (!value || !*value) {
    if (settings::devMode && !loggedMissing) {
      INFO("vcvmon toolbar inactive: VCVMON_CONTROL is not set");
      loggedMissing = true;
    }
    return;
  }
  loggedMissing = false;
  if (settings::headless) return;
  if (!APP || !APP->scene || !APP->window || !APP->event) {
#ifdef ARCH_MAC
    retryAfterUiStartup();
#endif
    if (!loggedDeferred) {
      INFO("vcvmon toolbar waiting for Rack UI (control: %s)", value);
      loggedDeferred = true;
    }
    return;
  }
  auto* scene = APP->scene;
  auto* existing = toolbars[scene].get();
  if (existing && !existing->requestedDelete &&
      (!existing->parent || existing->parent == scene)) {
    if (!existing->parent) {
      scene->addChild(existing);
      INFO("vcvmon toolbar reattached to Rack UI");
    }
    existing->show();
    if (existing->control != value) {
      existing->control = value;
      existing->nextPoll = 0;
      INFO("vcvmon toolbar control updated: %s", value);
    }
    return;
  }
  for (auto it = toolbars.begin(); it != toolbars.end();)
    if (!it->second)
      it = toolbars.erase(it);
    else
      ++it;
  std::string control(value);
  auto* widget = new WatcherToolbar(control);
  toolbars[scene] = widget;
  scene->addChild(widget);
  INFO("vcvmon toolbar attached to Rack UI (control: %s)", value);
}
