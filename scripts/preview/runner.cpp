// Offline screenshots of real widgets. No integration suites or plugin fixtures.
#include "Computerscare.hpp"
#define modelComputerscarePhlooper modelPhlooperPreview
#include "../../src/ComputerscarePhlooper.cpp"
#undef modelComputerscarePhlooper
#define modelComputerscareDebug modelDebugPreview
#include "../../src/ComputerscareDebug.cpp"
#undef modelComputerscareDebug
#include "../../src/Portaloof/PortaloofModule.hpp"
#include "../rack/render.hpp"
#include "../rack/playback.hpp"
#include "groups.hpp"
#include "models.hpp"
#include "context-menus.hpp"

static void captureRack(widget::Widget* content, const std::string& output, float scale) {
  widget::Widget frame;
  const Vec padding(4.f * RACK_GRID_WIDTH, 14.f);
  frame.box.size = content->box.size.plus(padding.mult(2.f));
  auto* rails = new app::RailWidget;
  rails->box.pos = Vec(0.f, padding.y - RACK_GRID_HEIGHT);
  rails->box.size = Vec(frame.box.size.x, 3.f * RACK_GRID_HEIGHT);
  frame.addChild(rails);
  content->box.pos = padding;
  frame.addChild(content);
  capture(&frame, output + "/00-rack.png", scale);
}

static void renderDebugModes(plugin::Plugin& plugin, const std::string& output, float scale, bool voltsOnly) {
  using Debug = ComputerscareDebug;
  modelDebugPreview->plugin = &plugin;
  auto row = std::unique_ptr<widget::Widget>(new widget::Widget);
  const int themes[] = {1, 0, 2}; // Poloneck, Boldy, Hut
  // Keep the manual example stable across theme changes.
  const float volts[] = {-2.984462f, -3.256660f, -7.295053f, .007192f,
                         -3.839333f, 8.945876f, 6.222408f, 5.608919f,
                         -4.515202f, 7.295808f, 5.413574f, -9.413062f,
                         -6.008009f, -9.779711f, -5.607602f, -3.678624f};
  const float bars[] = {6.f, 8.6f, 5.f, 1.7f, 2.1f, 9.8f, 5.4f, 3.9f,
                        6.9f, 7.1f, 8.4f, 4.5f, 8.6f, 9.9f, 6.1f, 4.1f};
  const int semitones[] = {19, 18, 11, 6, 24, 5, 5, -23, 3, -13, -9, 5, 3, 2, 17, 11};
  for (int i = 0; i < (voltsOnly ? 1 : 3); ++i) {
    auto* panel = static_cast<ComputerscareDebugWidget*>(modelDebugPreview->createModuleWidget(nullptr));
    row->addChild(panel);
    auto& state = panel->previewState;
    state.themeIndex = themes[i];
    state.visualMode = i == 1 ? Debug::VISUAL_BARS : Debug::VISUAL_TEXT;
    state.barMode = Debug::BAR_UNIPOLAR;
    state.textMode = i == 2 ? Debug::TEXT_NOTES_SHARPS : Debug::TEXT_VOLTAGE;
    state.activeChannels = NUM_LINES;
    state.text.clear();
    for (int j = 0; j < NUM_LINES; ++j) {
      if (j) state.text += "\n";
      state.values[j] = i == 0 ? volts[j] : i == 1 ? bars[j] : semitones[j] / 12.f;
      state.text += i == 2 ? formatDebugNote(state.values[j], false)
                           : formatDebugVoltage(state.values[j]);
    }
    panel->box.pos.x = i * (panel->box.size.x + RACK_GRID_WIDTH);
    row->box.size = panel->box.getBottomRight();
  }
  captureRack(row.release(), output, scale);
}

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
    if (name == "debug-modes" || name == "debug-volts") {
      renderDebugModes(plugin, argv[3], scale, name == "debug-volts");
      return 0;
    }
    if (name == "ohpeas-mix") {
      auto* model = modelComputerscareOhPeas;
      model->plugin = &plugin;
      auto* row = new widget::Widget;
      for (int i = 0; i < 3; ++i) {
        auto* m = model->createModule();
        context.engine->addModule(m);
        auto* data = json_pack("{s:b}", "mixMode", 1);
        m->dataFromJson(data);
        json_decref(data);
        // Third raw jack, two quantized pairs, then no destination.
        if (i == 0) m->outputs[2].channels = 1;
        if (i == 1) m->outputs[5].channels = m->outputs[7].channels = 1;
        auto* panel = model->createModuleWidget(m);
        panel->step();
        panel->box.pos.x = i * panel->box.size.x;
        row->addChild(panel);
        row->box.size = panel->box.getBottomRight();
      }
      captureRack(row, argv[3], scale);
      return 0;
    }
    if (name == "goly-sigmoid") {
      auto* model = modelComputerscareGolyPenerator;
      model->plugin = &plugin;
      auto* module = model->createModule();
      context.engine->addModule(module);
      for (auto* param : module->paramQuantities) {
        if (param->name == "Algorithm") param->setValue(1.f);
        if (param->name == "Channel Center") param->setValue(-1.f / 32.f);
        if (param->name == "Channel Spread") param->setValue(.9f);
        if (param->name == "Output Scale") param->setValue(20.f);
        if (param->name == "Display Color") param->setValue(5.15f);
      }
      auto* panel = model->createModuleWidget(module);
      for (int i = 0; i < 128; ++i) module->process({44100.f, 1.f / 44100.f, i});
      panel->step();
      captureRack(panel, argv[3], scale);
      return 0;
    }
    if (name == "groups") {
      renderModuleGroups(plugin, argv[3], scale);
      return 0;
    }
    const std::string slug = name == "voly-pector" ? "computerscare-volypector"
                             : name.find("computerscare-") == 0 ? name
                             : "computerscare-" + name;
    plugin::Model* model = nullptr;
    for (auto* candidate : previewModels()) {
      if (candidate->slug == slug) model = candidate;
    }
    if (!model) throw std::runtime_error("Unknown module: " + name);
    if (model == modelComputerscarePhlooper) model = modelPhlooperPreview;
    model->plugin = &plugin;
    if (name != "phlooper" || std::string(argv[5]) == "browser") {
      std::unique_ptr<app::ModuleWidget> panel(model->createModuleWidget(nullptr));
      if (std::getenv("PREVIEW_RACK_BACKGROUND")) {
        panel->step();
        captureRack(panel.release(), argv[3], scale);
      } else {
        capture(panel.get(), std::string(argv[3]) + "/00-browser.png", scale);
      }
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
