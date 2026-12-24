// Render a bounded view of the existing subpatch, once per lift. Never
// reparent, step, or change visibility of another plugin's widgets.
void Beekapoo::paintArrangeSnapshot(const DrawArgs& args) {
  if (arrangeFrom < 0) return;
  auto& slot = arrangeSlots[arrangeFrom];
  auto key = slot.key;
  if (customization.custom.active && key.kind == PanelKey::Block) {
    for (auto& item : arrangeSlots)
      if (item.key.isParam() && slot.box.contains(item.box.getCenter())) {
        key.module = item.key.module;
        break;
      }
  }
  auto* source = find(key.module);
  if (!source || !source->module || source == this) return;
  auto* vg = args.vg;
  auto size = arrangeOpening.size;
  bool block = key.kind == PanelKey::Block;
  std::map<int64_t, Vec> positions;
  for (auto& m : members) {
    auto it = subpatchPositions.find(m.id);
    positions[m.id] = it == subpatchPositions.end() ? m.position : it->second;
  }
  if (!positions.count(key.module)) return;
  auto center = source->box.size * .5f;
  if (!block) {
    SourcePortLayout layout(this, key.module);
    widget::Widget* control = nullptr;
    if (key.isParam())
      control = source->getParam(key.index);
    else if (key.kind == PanelKey::Input || key.kind == PanelKey::CommonInput)
      control = source->getInput(key.index);
    else
      control = source->getOutput(key.index);
    if (control)
      center = control->getRelativeOffset(control->box.size * .5f, source);
  }
  // Leave a little distance behind the panel. Frame each parameter
  // off-center so the opening catches nearby markings as well.
  constexpr float zoom = .9f;
  Vec extent = size / zoom;
  if (key.isParam()) {
    unsigned seed = openingSeed(key);
    float dx = extent.x * (.22f + .12f * float((seed >> 8) & 255u) / 255.f);
    float dy = extent.y * (.28f + .1f * float(seed & 255u) / 255.f);
    center.x += center.x < source->box.size.x * .5f ? dx : -dx;
    center.y += center.y < dy + 5.f ? dy : -dy;
  }
  Vec focus = positions.at(key.module) + center;
  Rect view(focus - extent * .5f, extent);
  nvgSave(vg);
  nvgIntersectScissor(vg, 0, 0, size.x, size.y);
  nvgBeginPath(vg);
  nvgRect(vg, 0, 0, size.x, size.y);
  nvgFillColor(vg, nvgRGB(42, 42, 42));
  nvgFill(vg);
  nvgScale(vg, zoom, zoom);
  nvgTranslate(vg, -view.pos.x, -view.pos.y);
  std::map<app::PortWidget*, Vec> endpoints;
  for (auto& m : members) {
    auto* w = m.widget.get();
    if (!w || !w->module || w == this) continue;
    auto pos = positions.at(m.id);
    SourcePortLayout layout(this, m.id);
    for (auto* port : w->getPorts())
      endpoints[port] = pos + port->getRelativeOffset(port->box.size * .5f, w);
    auto bounds = Rect(pos, w->box.size);
    if (!bounds.intersects(view)) continue;
    auto local = args;
    local.clipBox = view.intersect(bounds);
    local.clipBox.pos -= pos;
    nvgSave(vg);
    nvgTranslate(vg, pos.x, pos.y);
    nvgIntersectScissor(vg, 0, 0, w->box.size.x, w->box.size.y);
    try {
      w->draw(local);
      w->drawLayer(local, 1);
    } catch (const std::exception&) {
      // Keep the ordinary transparent opening if a source rejects rendering.
      nvgRestore(vg);
      nvgRestore(vg);
      return;
    }
    nvgRestore(vg);
  }
  // Reconstruct only internal cables from their original local endpoints.
  // No live Rack plugs or cable objects are moved.
  for (auto* cable : homeRack->getCompleteCables()) {
    auto in = endpoints.find(cable->inputPort),
         out = endpoints.find(cable->outputPort);
    if (in == endpoints.end() || out == endpoints.end()) continue;
    auto a = in->second, b = out->second;
    Vec bend = (a + b) * .5f +
               Vec(0, (1 - settings::cableTension) * (150 + (a - b).norm()));
    nvgBeginPath(vg);
    nvgMoveTo(vg, a.x, a.y);
    nvgQuadTo(vg, bend.x, bend.y, b.x, b.y);
    nvgStrokeColor(vg, nvgRGBA(0, 0, 0, 150));
    nvgStrokeWidth(vg, 6);
    nvgStroke(vg);
    nvgStrokeColor(vg, cable->color);
    nvgStrokeWidth(vg, 4);
    nvgStroke(vg);
    for (auto p : {a, b}) {
      nvgBeginPath(vg);
      nvgCircle(vg, p.x, p.y, 8);
      nvgFillColor(vg, cable->color);
      nvgFill(vg);
      nvgBeginPath(vg);
      nvgCircle(vg, p.x, p.y, 4);
      nvgFillColor(vg, nvgRGB(20, 20, 20));
      nvgFill(vg);
    }
  }
  nvgRestore(vg);
  // Store the floating block in the second half of the same texture.
  if (block) {
    nvgSave(vg);
    nvgIntersectScissor(vg, size.x, 0, size.x, size.y);
    nvgTranslate(vg, size.x - slot.box.pos.x, -slot.box.pos.y);
    auto part = args;
    part.clipBox = slot.box;
    ModuleWidget::draw(part);
    nvgRestore(vg);
  }
  arrangeDrag->ready = true;
}
