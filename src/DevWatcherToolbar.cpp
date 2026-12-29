#include "DevWatcherToolbar.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <functional>
#include <map>

#include "Computerscare.hpp"

#ifdef ARCH_MAC
#include <dispatch/dispatch.h>
#endif

#include "Settings/PatchSaves.hpp"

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
    clearTip();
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
      } else if (icon == 9) {
        nvgRoundedRect(vg, -7, -4, 14, 9, 1.5f);
        nvgCircle(vg, 0, .5f, 2.75f);
        nvgStroke(vg);
        nvgBeginPath(vg);
        nvgRect(vg, -3, -6, 6, 2);
        nvgFill(vg);
      } else if (icon == 8) {
        nvgMoveTo(vg, -4, -5);
        nvgLineTo(vg, -4, 5);
        nvgLineTo(vg, 4, 5);
        nvgMoveTo(vg, -4, 0);
        nvgLineTo(vg, 4, 0);
        nvgMoveTo(vg, -4, -5);
        nvgLineTo(vg, 4, -5);
        nvgStroke(vg);
      } else if (icon == 7) {
        nvgMoveTo(vg, -3, 5);
        nvgLineTo(vg, -3, -5);
        nvgMoveTo(vg, -3, 2);
        nvgBezierTo(vg, -3, -1, 3, 1, 3, -4);
        nvgStroke(vg);
        nvgBeginPath(vg);
        nvgCircle(vg, -3, -4, 1.6f);
        nvgCircle(vg, 3, -4, 1.6f);
        nvgFill(vg);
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
struct WatcherToolbar : widget::OpaqueWidget {
  std::string control, state = "offline";
  double nextPoll = 0.;
  WatcherButton* pause = nullptr;
  WatcherButton* rebuild = nullptr;
  WatcherButton* saveNext = nullptr;
  WatcherButton* saveBranch = nullptr;
  WatcherButton* snapshot = nullptr;
  WatcherButton* versions = nullptr;
  WatcherButton *options = nullptr, *sizeToggle = nullptr;
  bool minimal = false;
  void openOptions() { cssettings::saves().appendMenu(createMenu()); }
  WatcherToolbar(const std::string& path) : control(path) {
    minimal = cssettings::prefs.minimal;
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
    saveNext->action = []() { cssettings::saves().savePatch(false); };
    saveNext->tooltip = []() { return cssettings::saves().saveTooltip(false); };
    addChild(saveNext);
    saveBranch = new WatcherButton;
    saveBranch->text = "Save branch";
    saveBranch->box = Rect(Vec(468, 4), Vec(92, 20));
    saveBranch->action = []() { cssettings::saves().clickBranch(); };
    saveBranch->tooltip = []() {
      return cssettings::saves().saveTooltip(true);
    };
    addChild(saveBranch);
    snapshot = new WatcherButton;
    snapshot->text = "Save snapshot";
    snapshot->icon = 9;
    snapshot->action = [] { cssettings::saves().savePatch(false, true); };
    snapshot->tooltip = [] {
      return "Save snapshot (keep current patch)\n" +
             cssettings::saves().saveTooltip(false);
    };
    addChild(snapshot);
    versions = new WatcherButton;
    versions->text = "Versions";
    versions->action = cssettings::showVersions;
    addChild(versions);
    options = new WatcherButton;
    options->text = "Options";

    options->action = [this]() { openOptions(); };
    addChild(options);
    sizeToggle = new WatcherButton;
    sizeToggle->action = [this] {
      cssettings::prefs.minimal = minimal = !minimal;
      layout();
    };
    addChild(sizeToggle);
    layout();
  }
  void layout() {
    bool dev = !control.empty();
    snapshot->visible = !minimal;
    snapshot->box = Rect(Vec(dev ? 565 : 201, 4), Vec(24, 20));
    snapshot->clearTip();
    versions->visible = !dev || !minimal;
    versions->box = Rect(Vec(dev ? 594 : (minimal ? 52 : 230), 4),
                         Vec(minimal ? 20 : 78, 20));
    versions->icon = minimal ? 8 : 0;
    versions->clearTip();
    options->box = Rect(Vec(677, 4), Vec(62, 20));
    pause->visible = rebuild->visible = dev;
    box.size = Vec(dev ? (minimal ? 118 : 775) : (minimal ? 124 : 411), 28);
    pause->box = Rect(Vec(minimal ? 22 : 205, 4), Vec(minimal ? 20 : 75, 20));
    rebuild->box = Rect(Vec(minimal ? 46 : 285, 4), Vec(minimal ? 20 : 78, 20));
    rebuild->icon = minimal ? 6 : 0;
    rebuild->clearTip();
    saveNext->box =
        Rect(Vec(minimal ? 70 : 368, 4), Vec(minimal ? 20 : 95, 20));
    sizeToggle->box = Rect(Vec(minimal ? 94 : 747, 4), Vec(20, 20));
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
    if (!dev) {
      saveBranch->visible = options->visible = true;
      saveNext->box.pos.x = 4;
      saveBranch->box =
          Rect(Vec(minimal ? 28 : 104, 4), Vec(minimal ? 20 : 92, 20));
      options->box =
          Rect(Vec(minimal ? 76 : 313, 4), Vec(minimal ? 20 : 62, 20));
      options->text = minimal ? "…" : "Options";
      sizeToggle->box.pos.x = minimal ? 100 : 383;
      saveBranch->icon = minimal ? 7 : 0;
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
    snapshot->enabled = !APP->patch->path.empty();
    double now = system::getTime();
    if (minimal != cssettings::prefs.minimal) {
      minimal = cssettings::prefs.minimal;
      layout();
    }
    if (control.empty()) setVisible(cssettings::prefs.toolbar);
    if (!control.empty() && now >= nextPoll) {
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
    if (control.empty()) {
      widget::OpaqueWidget::draw(args);
      return;
    }
    const char* label = state == "watching"   ? "Watching"
                        : state == "paused"   ? "Paused"
                        : state == "queued"   ? "Changes queued"
                        : state == "building" ? "Building"
                        : state == "failed"   ? "Build failed"
                        : state == "stopped"  ? "Stopped"
                                              : "Offline";
    nvgBeginPath(args.vg);
    nvgCircle(args.vg, 12, 14, 3);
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
    if (!minimal) nvgText(args.vg, 22, 14, caption.c_str(), nullptr);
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
float cssettings::belowVersionToolbar(float rightEdge) {
  auto it = toolbars.find(APP->scene);
  if (it == toolbars.end()) return 0;
  auto* bar = it->second.get();
  if (!bar || !bar->visible || !bar->parent || rightEdge < bar->box.pos.x)
    return 0;
  return bar->box.getBottom() + 6;
}
void installDevWatcherToolbar() {
  // Plugin init runs before Rack creates its UI. Never cache an initially
  // absent environment or a detached widget forever.
  const char* value = std::getenv("VCVMON_CONTROL");
  static bool loggedMissing = false, loggedDeferred = false;
  cssettings::loadLegacyPreferences();
  if (!value) value = "";
  if (!*value && !cssettings::prefs.enabled() && !cssettings::installed()) {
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
  cssettings::installTools();
  auto* scene = APP->scene;
  if (!*value && !cssettings::prefs.toolbar) {
    auto it = toolbars.find(scene);
    if (it != toolbars.end() && it->second) it->second->hide();
    return;
  }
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
      existing->layout();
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
  if (*value) INFO("vcvmon toolbar attached to Rack UI (control: %s)", value);
}
