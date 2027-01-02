#define modelComputerscareBeekapoo modelBeekapooPreview
#include "../../src/Beekapoo/ComputerscareBeekapoo.cpp"
#undef modelComputerscareBeekapoo
#define modelComputerscarePhlooper modelPhlooperPreview
#include "../../src/ComputerscarePhlooper.cpp"
#undef modelComputerscarePhlooper
#define modelComputerscareBlunch modelBlunchPreview
#include "../../src/Blunch/ComputerscareBlunch.cpp"
#undef modelComputerscareBlunch

// C++11 requires storage when unoptimized builds bind these by reference.
constexpr int beekapoo::Module::ACTION_CHANNEL_COUNT;
constexpr int ComputerscareBlunch::MAX_POLY_CHANNELS;
constexpr float ComputerscareBlunch::MIN_WIDTH;


#define modelComputerscareVolyPector modelVolyMultiPreview
#include "../../src/ComputerscareVolyPector.cpp"
#undef modelComputerscareVolyPector

#define modelComputerscareSlolyPit modelSlolyPreview
#include "../../src/ComputerscareSlolyPit.cpp"
#undef modelComputerscareSlolyPit

#define modelComputerscarePatchSequencer modelFatherSonPreview
#include "../../src/ComputerscarePatchSequencer.cpp"
#undef modelComputerscarePatchSequencer
#include "father-and-son-checks.hpp"

#define modelComputerscareOhPeas modelOhPeasPreview
#include "../../src/ComputerscareOhPeas.cpp"
#undef modelComputerscareOhPeas
#include "ohpeas-checks.hpp"
#define modelComputerscareLaundrySoup modelLaundryPreview
#include "../../src/ComputerscareLaundrySoup.cpp"
#undef modelComputerscareLaundrySoup
#include "laundry-soup-checks.hpp"
#define numFields cookieFieldCount
#define modelComputerscareILoveCookies modelCookiesPreview
#include "../../src/ComputerscareILoveCookies.cpp"
#undef modelComputerscareILoveCookies
#undef numFields
#include "formula-checks.hpp"

#include "../../src/DevWatcherToolbar.hpp"
#include "../../src/PatchSaveNaming.hpp"
#include "../../src/Settings/VersionBrowser.hpp"
#include "../../src/Settings/BranchEditor.hpp"
#include "../../scripts/rack/render.hpp"
#include "../../scripts/rack/playback.hpp"
#include "blunch/blunch-layers-checks.hpp"
#include "blunch/blunch-thread-checks.hpp"
#include "blunch/blunch-seed-checks.hpp"
#include "blunch/blunch-sync-checks.hpp"
#include "blunch/blunch-gate-checks.hpp"
#include "blunch/blunch-row-selection-checks.hpp"
#include "voly/voly-keyboard-checks.hpp"
#include "../../src/Portaloof/PortaloofModule.hpp"

namespace {
void previewPollEvents() { window::previewPollEvents(); }
#include "beekapoo/beekapoo.hpp"
#include "shortcut-overlays.hpp"

void checkMaxVisual(app::ModuleWidget* widget,bool& compact,const std::string& path,float scale) {
  float width=widget->box.size.x;
  auto ports=widget->getPorts();std::vector<widget::Widget*> parents;std::vector<Rect> boxes;
  for(auto* p:ports){parents.push_back(p->parent);boxes.push_back(p->box);}
  compact=true;widget->step();
  if(widget->getPorts().size()!=ports.size())throw std::runtime_error("Max visual must preserve every jack");
  auto* data=widget->module->dataToJson();bool saved=json_is_true(json_object_get(data,"compactUi"));json_decref(data);
  if(!saved)throw std::runtime_error("Max visual must save with patch");
  for(auto* p:ports){
    if(p->parent!=widget || p->box.pos.x<0 || p->box.pos.x+p->box.size.x>widget->box.size.x || p->box.pos.y<0 || p->box.pos.y+p->box.size.y>380)throw std::runtime_error("Max visual ports must fit side rail");
    if(p->box.size.x>15.f || p->box.size.y>15.f)throw std::runtime_error("Max visual must use tiny jacks");
    widget::EventContext hit;widget::Widget::ButtonEvent click;click.context=&hit;click.button=GLFW_MOUSE_BUTTON_LEFT;click.action=GLFW_PRESS;click.pos=p->box.getCenter();widget->onButton(click);
    if(!dynamic_cast<app::PortWidget*>(hit.target))throw std::runtime_error("Max visual ports must receive clicks");
  }
  capture(widget,path,scale);
  if (dynamic_cast<ComputerscarePhlooperWidget*>(widget)) {
    if (widget->box.size.x != width)
      throw std::runtime_error("Phlooper Big must preserve module width");
    for (auto* port : ports)
      if (port->box.getCenter().x < width - 20)
        throw std::runtime_error("Phlooper Big jacks must stay on the right");
    widget::EventContext keys;
    widget::Widget::HoverKeyEvent escape;
    escape.context = &keys;
    escape.key = GLFW_KEY_ESCAPE;
    escape.action = GLFW_PRESS;
    escape.mods = 0;
    widget->onHoverKey(escape);
    widget->step();
    if (compact || widget->box.size.x != width)
      throw std::runtime_error("Escape must restore Phlooper normal view");
    compact = true;
    widget->step();
  }
  computerscare::ReturnToNormalButton* normal=nullptr;
  for(auto* child:widget->children)if(auto* b=dynamic_cast<computerscare::ReturnToNormalButton*>(child))if(b->visible)normal=b;
  if(!normal || !normal->visible)throw std::runtime_error("Max visual must expose return button");
  widget::EventContext hit;widget::Widget::ButtonEvent click;click.context=&hit;click.button=GLFW_MOUSE_BUTTON_LEFT;click.action=GLFW_PRESS;click.pos=normal->box.getCenter();widget->onButton(click);widget->step();
  if(compact || widget->box.size.x!=width)throw std::runtime_error("Return button must restore normal width");
  for(size_t i=0;i<ports.size();++i)if(ports[i]->parent!=parents[i] || ports[i]->box.pos!=boxes[i].pos || ports[i]->box.size!=boxes[i].size)throw std::runtime_error("Return must restore normal jack placement");
  std::puts("Shared Max visual port hit-testing, persistence, return button and layout restoration checks passed");
}

#include "phlooper/phlooper-benchmark.hpp"
#include "phlooper/phlooper-storage-checks.hpp"
#include "phlooper/phlooper-thread-checks.hpp"
#include "patch-save-checks.hpp"
#include "blunch/blunch-line-menu-checks.hpp"
#include "blunch/blunch-settings-checks.hpp"
#include "blunch/blunch-scan-checks.hpp"
#include "blunch/blunch-bake-checks.hpp"
#include "blunch/blunch-repeat-sequence-checks.hpp"
#include "blunch/blunch-transport-save-checks.hpp"
#include "voly/voly-multi-checks.hpp"

#include "blunch/controls.hpp"
#include "phlooper/playback.hpp"
#include "watcher.hpp"
#include "vatch-persions-checks.hpp"
}

int main(int argc, char** argv) {
  if (argc != 7) return 2;
  const std::string suite = argv[6];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  try {
    float scale = std::stof(argv[4]);
    if (!std::isfinite(scale) || scale < .25f || scale > 8.f)
      throw std::runtime_error("Scale must be between 0.25 and 8");
    initializeRack(argv[2], argv[3]);
    if (suite == "watcher") {
      // Reproduce plugin init before Rack has any UI context or module panels.
      // Always isolate commands from the user's watcher, even if inherited.
      auto control = asset::user("isolated-watcher");
      setenv("VCVMON_CONTROL", control.c_str(), 1);
      setenv("VCVMON_BRANCH", "master", 1);
      setenv("VCVMON_WORKTREE", "main", 0);
      installDevWatcherToolbar();installDevWatcherToolbar();
      if (!window::previewHeadless()) glfwPollEvents();
    }
    Context context;
    openRackWindow(context);
    if (suite == "watcher") {
      checkWatcher(context, argv[3], scale);
      return 0;
    }
    plugin::Plugin plugin;
    plugin.path = argv[1];
    plugin.slug = "computerscare";
    pluginInstance = &plugin;
    if (suite == "formulas") {
      checkFormulas();
    } else if (suite == "father-and-son") {
      modelFatherSonPreview->plugin = &plugin;
      checkFatherAndSon();
    } else if (suite == "laundry-soup") {
      checkLaundrySoup();
    } else if (suite == "ohpeas") {
      checkOhPeas();
    } else if (suite == "vatch-persions") {
      modelComputerscareVatchPersions->plugin = &plugin;
      auto panel = std::unique_ptr<app::ModuleWidget>(modelComputerscareVatchPersions->createModuleWidget(nullptr));
      capture(panel.get(), std::string(argv[3]) + "/00-browser.png", scale);
      checkSettings(argv[3], scale);
    } else if (suite == "shortcuts") {
      renderShortcutOverlays(plugin, argv[3], scale);
    } else if (suite == "beekapoo") {
      renderBeekapooPreview(plugin, argv[3], scale);
    } else if (suite == "blunch") {
      renderBlunchControls(plugin, argv[3], scale);
    } else if (suite == "jacks") {
      std::unique_ptr<widget::Widget> jacks[] = {
          std::unique_ptr<widget::Widget>(new JackSmallPointingUp),
          std::unique_ptr<widget::Widget>(new JackSmallPointingDown),
          std::unique_ptr<widget::Widget>(new JackLargePointingUp),
          std::unique_ptr<widget::Widget>(new JackLargePointingDown),
          std::unique_ptr<widget::Widget>(new JackLargeOutlinePointingUp),
          std::unique_ptr<widget::Widget>(new JackLargeOutlinePointingDown)};
      const Vec sizes[] = {Vec(16, 16), Vec(16, 16), Vec(27, 29),
                           Vec(27, 29), Vec(32, 34), Vec(32, 34)};
      for (int i = 0; i < 6; ++i)
        if (std::fabs(jacks[i]->box.size.x - sizes[i].x) > .01f ||
            std::fabs(jacks[i]->box.size.y - sizes[i].y) > .01f)
          throw std::runtime_error(
              "Jack artwork did not load at its original size");
      std::puts("All six jack variants load at their expected sizes");
    } else if (suite == "voly-pector") {
      auto* browserModel = modelComputerscareVolyPector;
      browserModel->plugin = &plugin;
      checkVolyKeyboard(browserModel,[&](app::ModuleWidget* widget){
        auto* owner=static_cast<ComputerscareVolyPectorWidget*>(widget);
        captureShortcuts(owner,std::string(argv[3])+"/01-shortcuts.png",scale,[&](const widget::Widget::DrawArgs& args){owner->drawShortcuts(args,true);});
      });
      checkVolyMulti(browserModel,argv[3],scale);
    } else if (suite == "phlooper") {
      return testPhlooper(plugin, context, argv[3], scale);
    } else {
      throw std::runtime_error("Unknown suite: " + suite);
    }
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Integration test failed: %s\n", e.what());
    return 1;
  }
}
