#pragma once

// Browser renders use the plugin's real model list and skip all scenario DSP.
static void renderBrowserPreview(plugin::Plugin& plugin, std::string name,
                                 const std::string& output, float scale) {
  registerComputerscareModels(&plugin);
  if (name == "voly-pector") name = "volypector";  // Existing CLI alias.
  auto* model = plugin.getModel(plugin.slug + "-" + name);
  if (!model) throw std::runtime_error("Unknown module: " + name);

  if (model == modelComputerscareVolyPector &&
      std::getenv("VOLY_PREVIEW_CHECKS")) {
    checkVolyKeyboard(model, [&](app::ModuleWidget* widget) {
      auto* owner = static_cast<ComputerscareVolyPectorWidget*>(widget);
      captureShortcuts(owner, output + "/01-shortcuts.png", scale,
                       [&](const widget::Widget::DrawArgs& args) {
                         owner->drawShortcuts(args, true);
                       });
    });
    checkVolyMulti(model, output, scale);
  }
  auto widget =
      std::unique_ptr<app::ModuleWidget>(model->createModuleWidget(nullptr));
  capture(widget.get(), output + "/00-browser.png", scale);
}
