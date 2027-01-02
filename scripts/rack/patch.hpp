#pragma once
#include <rack.hpp>

// For the preview and integration runners after Rack's scene is initialized.
// The scene owns the widgets. Clear the patch before unloading fixture models.
namespace testpatch {
inline rack::app::ModuleWidget* add(rack::plugin::Model* model,
                                    rack::math::Vec position) {
  if (!model) throw rack::Exception("Missing fixture model");
  auto* module = model->createModule();
  APP->engine->addModule(module);
  auto* widget = model->createModuleWidget(module);
  widget->box.pos = position;
  APP->scene->rack->addModule(widget);
  return widget;
}

inline rack::app::CableWidget* connect(rack::app::PortWidget* out,
                                       rack::app::PortWidget* in) {
  if (!out || !in || out->type != rack::engine::Port::OUTPUT ||
      in->type != rack::engine::Port::INPUT || !out->module || !in->module)
    throw rack::Exception("Expected a live output and input");
  auto* cable = new rack::engine::Cable;
  cable->outputModule = out->module;
  cable->outputId = out->portId;
  cable->inputModule = in->module;
  cable->inputId = in->portId;
  APP->engine->addCable(cable);
  auto* widget = new rack::app::CableWidget;
  widget->setCable(cable);
  APP->scene->rack->addCable(widget);
  return widget;
}

inline void clear() {
  APP->scene->rack->clear();
  APP->history->clear();
}
}  // namespace testpatch
