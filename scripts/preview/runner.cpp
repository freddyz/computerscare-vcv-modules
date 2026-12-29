// Offline screenshots of real widgets. No integration suites or plugin fixtures.
#include "Computerscare.hpp"
#define modelComputerscarePhlooper modelPhlooperPreview
#include "../../src/ComputerscarePhlooper.cpp"
#undef modelComputerscarePhlooper
#include "../../src/Portaloof/PortaloofModule.hpp"
#include "../rack/render.hpp"
#include "../rack/playback.hpp"
#include "groups.hpp"
#include "context-menus.hpp"

int main(int argc, char** argv) {
  if (argc != 7) return 2;
  try {
    float scale = std::stof(argv[4]);
    if (!std::isfinite(scale) || scale < .25f || scale > 8.f)
      throw std::runtime_error("Scale must be between 0.25 and 8");
    initializeRack(argv[2], argv[3]);
    Context context;
    openRackWindow(context);
    plugin::Plugin plugin;
    plugin.path = argv[1];
    plugin.slug = "computerscare";
    pluginInstance = &plugin;
    if(std::getenv("CONTEXT_MENU_PRINT")) {
      renderContextMenus(plugin,argv[3],scale);
      return 0;
    }
    const std::string name = argv[6];
    if (name == "groups") {
      renderModuleGroups(plugin, argv[3], scale);
      return 0;
    }
    const std::map<std::string, plugin::Model*> models = {
      {"phlooper", modelPhlooperPreview}, {"blunch", modelComputerscareBlunch},
      {"settings", modelComputerscareSettings},
      {"mely-porge", modelComputerscareMelyPorge}, {"beekapoo", modelComputerscareBeekapoo},
      {"voly-pector", modelComputerscareVolyPector}, {"laundry-soup", modelComputerscareLaundrySoup}
    };
    auto* model = models.at(name);
    model->plugin = &plugin;
    if (name != "phlooper" || std::string(argv[5]) == "browser") {
      std::unique_ptr<app::ModuleWidget> panel(model->createModuleWidget(nullptr));
      capture(panel.get(), std::string(argv[3]) + "/00-browser.png", scale);
      return 0;
    }
    // Keep the module alive until its widget and cached graphics are destroyed.
    auto* module = static_cast<ComputerscarePhlooper*>(
        modelPhlooperPreview->createModule());
    context.engine->addModule(module);
    auto widget = std::unique_ptr<ComputerscarePhlooperWidget>(
        new ComputerscarePhlooperWidget(module));
    PhlooperPlayback playback(widget.get(), argv[3], scale);
    playback.record();
    playback.sixteenLoops();
    playback.zoomAndOverdub();
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Preview failed: %s\n", e.what());
    return 1;
  }
}
