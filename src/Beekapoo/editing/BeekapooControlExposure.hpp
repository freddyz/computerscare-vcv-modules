#pragma once
// Resolve identities when the menu is used, rather than retaining a widget
// that can disappear during Undo, regeneration, or exposure changes.
bool Beekapoo::mappingExposed(LabelKey key) {
  if (key.kind == 0) {
    for (const auto& p : parameters)
      if (p.id == key.module && p.paramId == key.index) return true;
  } else {
    for (const auto& p : ports)
      if (p.input == (key.kind == 1) && p.targets(key.module, key.index))
        return true;
  }
  return false;
}
bool Beekapoo::canToggleMapping(LabelKey key) {
  auto* child = find(key.module);
  if (!child || !child->module || !contains(child->module)) return false;
  if (key.kind == 0) {
    if (mappingExposed(key)) return true;
    auto* param = child->getParam(key.index);
    auto* q = param ? param->getParamQuantity() : nullptr;
    return q && q->isBounded() && q->getRange() > 0;
  }
  auto* source =
      key.kind == 1 ? child->getInput(key.index) : child->getOutput(key.index);
  if (!source) return false;
  for (const auto& p : ports)
    if (p.input == (key.kind == 1) && p.targets(key.module, key.index) &&
        !canClearExposure(p))
      return false;
  return !boundaryPort(source);
}
void Beekapoo::toggleMapping(LabelKey key) {
  if (!canToggleMapping(key)) return;
  auto* child = find(key.module);
  if (key.kind == 0) {
    auto* source = child->getParam(key.index);
    if (!source)
      for (const auto& p : parameters)
        if (p.id == key.module && p.paramId == key.index) {
          source = p.knob;
          break;
        }
    toggleParameter(source);
  } else
    togglePort(key.kind == 1 ? child->getInput(key.index)
                             : child->getOutput(key.index));
}
void Beekapoo::appendExposureItem(ui::Menu* menu, LabelKey key) {
  if (key.kind < 0 || key.kind > 2) return;
  WeakPtr<Beekapoo> live = this;
  bool exposed = mappingExposed(key);
  menu->addChild(createMenuItem(
      exposed ? "Unexpose" : "Expose", "",
      [live, key, exposed] {
        if (live && live->mappingExposed(key) == exposed)
          live->toggleMapping(key);
      },
      !canToggleMapping(key)));
}
bool Beekapoo::mappingHovered(LabelKey key) {
  return mappingHovered(key, true) || mappingHovered(key, false);
}
bool Beekapoo::mappingHovered(LabelKey key, bool frontView) {
  if (!APP || !APP->event) return false;
  auto touches = [&](widget::Widget* target) {
    if (!target) return false;
    for (auto* hovered = APP->event->getHoveredWidget(); hovered;
         hovered = hovered->parent)
      if (hovered == target) return true;
    return false;
  };
  bool front = false;
  if (key.kind == 0) {
    for (const auto& p : parameters)
      if (p.id == key.module && p.paramId == key.index && touches(p.knob))
        front = true;
  } else
    for (const auto& p : ports)
      if (p.input == (key.kind == 1) && p.targets(key.module, key.index)) {
        front |= touches(p.face);
        // PortFace forwards native port identity for Rack's cable hover. Use
        // its screen bounds to distinguish that from hovering the inner port.
        if (touches(findPort(p))) {
          Rect screen(p.face->getAbsoluteOffset(Vec()),
                      p.face->box.size * APP->scene->rackScroll->getZoom());
          front |= screen.contains(APP->scene->getMousePos());
        }
      }
  if (frontView) return front;
  if (front) return false;
  if (auto* child = find(key.module)) {
    if (key.kind == 0) return touches(child->getParam(key.index));
    return touches(key.kind == 1 ? child->getInput(key.index)
                                 : child->getOutput(key.index));
  }
  return false;
}
void Beekapoo::paintMappingHighlights(const DrawArgs& args) {
  if (!mappingHoverEnabled(true)) return;
  auto paint = [&](widget::Widget* control, LabelKey key) {
    if (!control || !control->visible) return;
    Rect r(control->getRelativeOffset(Vec(), controls), control->box.size);
    unsigned seed = unsigned(key.module) ^
                    unsigned(key.index + 1 + key.kind * 1000) * 2654435761u;
    auto vary = [&] {
      seed ^= seed << 13;
      seed ^= seed >> 17;
      seed ^= seed << 5;
      return float(seed % 1024) / 1023.f * 2.8f - 1.4f;
    };
    Vec corners[] = {r.pos + Vec(-4 + vary(), -4 + vary()),
                     Vec(r.getRight() + 4 + vary(), r.pos.y - 4 + vary()),
                     Vec(r.getRight() + 4 + vary(), r.getBottom() + 4 + vary()),
                     Vec(r.pos.x - 4 + vary(), r.getBottom() + 4 + vary())};
    nvgBeginPath(args.vg);
    nvgMoveTo(args.vg, corners[0].x, corners[0].y);
    for (int i = 1; i < 4; ++i) nvgLineTo(args.vg, corners[i].x, corners[i].y);
    nvgClosePath(args.vg);
    nvgFillColor(args.vg, nvgRGBA(31, 204, 156, 60));
    nvgFill(args.vg);
    nvgStrokeColor(args.vg, nvgRGBA(31, 204, 156, 242));
    nvgStrokeWidth(args.vg, 1.6f);
    nvgStroke(args.vg);
  };
  for (const auto& p : parameters)
    if (mappingHovered({p.id, 0, p.paramId}, false))
      paint(p.knob, {p.id, 0, p.paramId});
  for (const auto& p : ports) {
    bool hovered = mappingHovered({p.id, p.input ? 1 : 2, p.portId}, false);
    for (const auto& target : p.shared.extra)
      hovered |= mappingHovered({target.id, 1, target.port}, false);
    if (hovered) paint(p.face, {p.id, p.input ? 1 : 2, p.portId});
  }
}
