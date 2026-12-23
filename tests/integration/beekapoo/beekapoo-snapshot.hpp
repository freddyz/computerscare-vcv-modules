#pragma once
// Standard captures use Rack's nested framebuffer path. Exercise the live
// window path inside the same test target to include cached NanoVG images.
inline void renderLiveBeek(widget::Widget* w, widget::FramebufferWidget* target,
                           float scale) {
  int width, height;
  auto* vg = APP->window->vg;
  nvgImageSize(vg, target->getImageHandle(), &width, &height);
  // Rack throttles dirty framebuffer updates when the frame budget runs out.
  // Warm up the same way as a visible panel, one frame at a time.
  for (int pass = 0; pass < 24; ++pass) {
    APP->window->fbCount() = 0;
    nvgBeginFrame(vg, width, height, 1);
    nvgScale(vg, scale, scale);
    widget::Widget::DrawArgs args;
    args.vg = vg;
    args.clipBox = w->box.zeroPos();
    w->draw(args);
    w->drawLayer(args, 1);
    nvgluBindFramebuffer(target->getFramebuffer());
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    nvgEndFrame(vg);
    nvgluBindFramebuffer(nullptr);
    if (APP->window->fbCount() <= 1) break;
  }
}

template <class Add, class Require>
void testBeekSnapshot(const std::string& output, float scale, Add add,
                      Require require) {
  using K = beekapoo::PanelKey;
  auto* rack = APP->scene->rack;
  rack->clear();
  APP->history->clear();
  auto* vco = add(plugin::getModel("Fundamental", "VCO"), Vec());
  auto* filter =
      add(plugin::getModel("Fundamental", "VCF"), Vec(vco->box.size.x, 0));
  auto* delay = add(plugin::getModel("Fundamental", "Delay"),
                    Vec(filter->box.getRight(), 0));
  auto* panel =
      static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(900, 0)));
  auto wire = [&](app::PortWidget* out, app::PortWidget* in, NVGcolor color) {
    auto* cable = new engine::Cable;
    cable->inputModule = in->module;
    cable->inputId = in->portId;
    cable->outputModule = out->module;
    cable->outputId = out->portId;
    APP->engine->addCable(cable);
    auto* w = new app::CableWidget;
    w->setCable(cable);
    w->color = color;
    rack->addCable(w);
  };
  wire(vco->getOutputs().front(), filter->getInputs().back(),
       nvgRGB(255, 80, 50));
  wire(filter->getOutputs().front(), delay->getInputs().back(),
       nvgRGB(20, 196, 224));
  rack->deselectAll();
  for (auto* w : {vco, filter, delay}) {
    w->step();
    rack->select(w, true);
  }
  panel->collapse();
  for (auto* w : {vco, filter, delay}) {
    int knobs = 0;
    for (auto* param : w->getParams())
      if (dynamic_cast<app::Knob*>(param)) {
        panel->exposeParameter(w->module->id, param->paramId);
        if (++knobs == 2) break;
      }
    panel->expose(w, w->getOutputs().back());
  }
  panel->getModule<beekapoo::Module>()->hideControls.store(true);
  panel->requestedWidth = 540;
  panel->arrangeByModule = panel->groupPortsByModule = true;
  panel->layoutControls();
  panel->step();
  panel->toggleArrange();
  struct Counter : widget::TransparentWidget {
    int count = 0;
    Vec sourceScale;
    void draw(const DrawArgs& args) override {
      ++count;
      float transform[6];
      nvgCurrentTransform(args.vg, transform);
      sourceScale = Vec(transform[0], transform[3]);
    }
  };
  auto* sourceDraws = new Counter;
  sourceDraws->box.size = filter->box.size;
  filter->addChild(sourceDraws);
  auto* draws = new Counter;
  draws->box.size = panel->box.size;
  panel->addChild(draws);
  auto get = [&](int64_t module, int kind) {
    for (auto& slot : panel->arrangeSlots)
      if (slot.key.module == module && slot.key.kind == kind) return slot.box;
    require(false, "Missing snapshot target");
    return Rect();
  };
  for (int kind : {int(K::Block), int(K::Param)}) {
    Rect from = get(filter->module->id, kind);
    auto dest = get(delay->module->id, K::Block);
    widget::EventContext ctx;
    widget::Widget::ButtonEvent e;
    e.context = &ctx;
    e.action = GLFW_PRESS;
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.mods = 0;
    e.pos = kind == K::Block ? from.pos + Vec(9, 8) : from.getCenter();
    panel->onButton(e);
    require(panel->arrangeFrom >= 0 &&
                panel->arrangeSlots[panel->arrangeFrom].key.kind == kind,
            "Lift the requested item");
    if (kind == K::Param) {
      for (auto& slot : panel->arrangeSlots)
        if (slot.key.kind == K::Param &&
            slot.key.module == filter->module->id && slot.box.pos != from.pos)
          dest = slot.box;
    }
    panel->aimArrangement(dest.getCenter());
    auto* parent = panel->parent;
    auto pos = panel->box.pos;
    parent->removeChild(panel);
    panel->box.pos = Vec();
    auto portPosition = filter->getOutputs().back()->box.pos;
    capture(panel,
            output + (kind == K::Block ? "/snapshot-block.png"
                                       : "/snapshot-knob.png"),
            scale, false, renderLiveBeek);
    require(panel->arrangeDrag->ready &&
                panel->arrangeDrag->getImageHandle() >= 0 &&
                sourceDraws->count > 0,
            "Source snapshot allocated");
    auto cacheSize = panel->arrangeDrag->getFramebufferSize();
    auto density = std::max(1.f, std::floor(APP->window->pixelRatio));
    auto expectedSize =
        sourceDraws->sourceScale.mult(panel->arrangeDrag->box.size) * density;
    require((cacheSize * .9f - expectedSize).norm() <= density * 1.5f,
            "Snapshot scale is 90% of live Rack for controls and blocks");
    require(filter->getOutputs().back()->box.pos == portPosition,
            "Capture restores mapped jack coordinates");
    auto* vg = APP->window->vg;
    auto render = [&](bool nested) {
      nvgBeginFrame(vg, 400, 380, 1);
      widget::Widget::DrawArgs a;
      a.vg = vg;
      a.clipBox = panel->box.zeroPos();
      if (nested) a.fb = panel->arrangeDrag->getFramebuffer();
      panel->draw(a);
      nvgCancelFrame(vg);
    };
    draws->count = 0;
    render(true);
    int uncached = draws->count;
    draws->count = 0;
    sourceDraws->count = 0;
    for (int i = 0; i < 12; i++) {
      panel->aimArrangement(dest.getCenter() + Vec(i, 0));
      render(false);
    }
    std::printf(
        "Snapshot %d: fallback %d panel draws, cached %d/12 frames, source "
        "%d/12 frames\n",
        kind, uncached, draws->count, sourceDraws->count);
    require(draws->count == 12 && sourceDraws->count == 0,
            "One panel pass per drag frame and no source redraws");
    widget::Widget::ContextDestroyEvent destroy;
    destroy.vg = vg;
    panel->arrangeDrag->onContextDestroy(destroy);
    require(panel->arrangeDrag->getImageHandle() < 0, "Destroy drops snapshot");
    widget::Widget::ContextCreateEvent create;
    create.vg = vg;
    panel->arrangeDrag->onContextCreate(create);
    render(false);
    require(panel->arrangeDrag->ready && sourceDraws->count == 1,
            "Snapshot restored after context replacement");
    panel->cancelPanelDrag();
    render(false);
    require(panel->arrangeDrag->getImageHandle() < 0, "Release drag memory");
    panel->box.pos = pos;
    parent->addChild(panel);
  }
  rack->clear();
  APP->history->clear();
}
