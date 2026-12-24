// Included inside Beekapoo. Geometry, transparent cutouts and drag feedback.
static unsigned openingSeed(const PanelKey& key) {
  unsigned hash =
      unsigned(key.module) * 2246822519u + unsigned(key.index) * 2654435761u;
  hash ^= hash >> 16;
  return hash;
}

// Grow sideways and upward into unused panel space, leaving the caption
// below the control intact. Compute once per lift so all passes agree.
Rect openingFor(const ArrangeSlot& slot) const {
  Rect r = slot.box;
  if (!slot.key.isParam()) return r;
  unsigned hash = openingSeed(slot.key);
  float amount = .44f + .32f * float(hash & 255u) / 255.f;
  auto fits = [&](Rect region) {
    for (const auto& other : arrangeSlots) {
      if (other.key.kind == PanelKey::Block) {
        if (other.box.contains(slot.box.getCenter()) &&
            !other.box.contains(region.grow(Vec(3, 3))))
          return false;
      } else if (!(other.key == slot.key) && other.box.intersects(region))
        return false;
    }
    for (const auto& label : controlLabels) {
      Rect caption = label.bounds();
      if (!caption.intersects(slot.box) && caption.intersects(region))
        return false;
    }
    return true;
  };
  for (int side : {-1, 1}) {
    for (float scale : {1.f, .75f, .5f, .25f}) {
      Vec extra(slot.box.size.x * amount * .5f * scale, 0);
      Rect wider(side < 0 ? r.pos - extra : r.pos, r.size + extra);
      if (fits(wider)) {
        r = wider;
        break;
      }
    }
  }
  for (float scale : {1.f, .5f, .25f}) {
    Vec extra(0, slot.box.size.y * amount * scale);
    Rect taller(r.pos - extra, r.size + extra);
    if (fits(taller)) {
      r = taller;
      break;
    }
  }
  return r;
}

bool hasArrangeSnapshot(const DrawArgs& args) const {
  return arrangeFrom >= 0 && !args.fb && arrangeDrag->ready &&
         arrangeDrag->getImageHandle() >= 0 && args.vg == APP->window->vg;
}
void prepareArrangeSnapshot(const DrawArgs& args) {
  if (!arrangeDrag || args.fb || args.vg != APP->window->vg) return;
  if (arrangeFrom < 0 || !pressedCaption.empty()) {
    if (arrangeDrag->getFramebuffer()) arrangeDrag->deleteFramebuffer();
    arrangeDrag->ready = false;
    return;
  }
  if (!arrangeDrag->dirty) return;
  auto size = arrangeOpening.size;
  if (arrangeSlots[arrangeFrom].key.kind == PanelKey::Block) size.x *= 2;
  if (!size.isFinite() || size.x <= 0 || size.y <= 0) return;
  arrangeDrag->surface->box.size = size;
  arrangeDrag->box.size = size;
  float ratio = std::max(1.f, APP->window->pixelRatio);
  float scale = std::min(1024.f / std::max(size.x, size.y),
                         clamp(getAbsoluteZoom() * ratio, 2.f, 4.f)) /
                ratio;
  arrangeDrag->render(Vec(scale, scale));
}
// Offscreen captures and failed allocations retain a transparent opening.
// NanoVG only supports rectangular clipping. Leave the source cell open
// through every layer, then fill just the panel lip and inside walls.
template <typename Paint>
void drawAroundOpening(const DrawArgs& args, Paint paint) {
  if (arrangeFrom < 0 || !pressedCaption.empty()) {
    paint(args);
    return;
  }
  auto& slot = arrangeSlots[arrangeFrom];
  auto* lifted = slot.face.get();
  bool visible = lifted && lifted->visible;
  if (visible) lifted->visible = false;
  DEFER({
    if (visible) lifted->visible = true;
  });
  if (hasArrangeSnapshot(args)) {
    paint(args);
    return;
  }
  auto r = arrangeOpening;
  auto strip = [&](float x, float y, float w, float h) {
    if (w <= 0 || h <= 0) return;
    auto part = args;
    part.clipBox = args.clipBox.intersect(Rect(Vec(x, y), Vec(w, h)));
    if (part.clipBox.size.x <= 0 || part.clipBox.size.y <= 0) return;
    nvgSave(args.vg);
    nvgIntersectScissor(args.vg, x, y, w, h);
    paint(part);
    nvgRestore(args.vg);
  };
  strip(0, 0, box.size.x, r.pos.y);
  strip(0, r.getBottom(), box.size.x, box.size.y - r.getBottom());
  strip(0, r.pos.y, r.pos.x, r.size.y);
  strip(r.getRight(), r.pos.y, box.size.x - r.getRight(), r.size.y);
}

void drawArrangementHole(const DrawArgs& args, const ArrangeSlot& slot) {
  auto* vg = args.vg;
  auto r = arrangeOpening;
  bool block = slot.key.kind == PanelKey::Block;
  bool round = dynamic_cast<ParametricKnob*>(slot.face.get());
  unsigned seed = unsigned(slot.key.module) ^
                  unsigned(slot.key.index) * 2654435761u ^
                  unsigned(slot.key.kind) * 7919u;
  auto sample = [&]() {
    seed = 1664525u * seed + 1013904223u;
    return float(seed >> 24) / 256.f;
  };
  const int count = block ? 56 : 4 * (4 + int(sample() * 4));
  std::array<Vec, 56> rim;
  float phase = round ? sample() : 0.f;
  float depth = block ? .055f : .095f + sample() * .088f;
  float roughness = block ? .04f : .07f + sample() * .11f;
  float skew = block ? .015f : (sample() - .5f) * .12f;
  for (int i = 0; i < count; i++) {
    float t = i * 4.f / count;
    float u = t - int(t);
    if (u > 0) u += (sample() - .5f) * 2.4f / count;
    float x, y;
    if (round) {
      float angle = (int(t) + u + phase) * M_PI * .5f;
      x = std::cos(angle);
      y = std::sin(angle);
    } else {
      switch (int(t)) {
        case 0:
          x = 2 * u - 1;
          y = -1;
          break;
        case 1:
          x = 1;
          y = 2 * u - 1;
          break;
        case 2:
          x = 1 - 2 * u;
          y = 1;
          break;
        default:
          x = -1;
          y = 1 - 2 * u;
      }
    }
    float radius = .97f - roughness * sample();
    if (sample() < .18f) radius -= roughness * (.65f + sample());
    rim[i] = Vec(x + y * skew, y) * radius;
  }
  nvgSave(vg);
  nvgTranslate(vg, r.getCenter().x, r.getCenter().y);
  Vec half = r.size * .5f;
  float d = std::min(half.x, half.y) * depth;
  Vec shift(d * .81f, d * .66f);
  std::array<Vec, 56> back;
  for (int i = 0; i < count; i++) {
    back[i] = rim[i].mult(half - Vec(d, d)) + shift;
    rim[i] = rim[i].mult(half);
  }
  auto path = [&](const std::array<Vec, 56>& points) {
    nvgMoveTo(vg, points[0].x, points[0].y);
    for (int i = 1; i < count; i++) nvgLineTo(vg, points[i].x, points[i].y);
    nvgClosePath(vg);
  };
  bool output = slot.key.kind == PanelKey::Output ||
                slot.key.kind == PanelKey::CommonOutput;
  nvgBeginPath(vg);
  nvgRect(vg, -half.x - .5f, -half.y - .5f, r.size.x + 1, r.size.y + 1);
  path(rim);
  nvgPathWinding(vg, NVG_HOLE);
  nvgFillColor(vg, output ? outputFrame->faceColor : frame->faceColor);
  nvgFill(vg);
  if (hasArrangeSnapshot(args)) {
    auto image = nvgImagePattern(vg, -half.x, -half.y, arrangeDrag->box.size.x,
                                 r.size.y, 0, arrangeDrag->getImageHandle(), 1);
    nvgBeginPath(vg);
    path(rim);
    nvgFillPaint(vg, image);
    nvgFill(vg);
    nvgFillColor(vg, nvgRGBA(0, 0, 0, 52));
    nvgFill(vg);
  }
  // Join corresponding corners of the front and receding silhouettes.
  nvgStrokeColor(vg, nvgRGB(10, 10, 10));
  for (int i = 0; i < count; i++) {
    int j = (i + 1) % count;
    Vec edge = rim[j] - rim[i];
    float light = (edge.x + edge.y) / std::max(.01f, edge.norm());
    int shade = clamp(int(68 + light * 34), 23, 116);
    nvgBeginPath(vg);
    nvgMoveTo(vg, rim[i].x, rim[i].y);
    for (auto v : {rim[j], back[j], back[i]}) nvgLineTo(vg, v.x, v.y);
    nvgClosePath(vg);
    nvgFillColor(vg, nvgRGB(shade, shade, shade));
    nvgFill(vg);
    nvgStrokeWidth(vg, .65f);
    nvgStroke(vg);
  }
  nvgBeginPath(vg);
  path(rim);
  path(back);
  nvgStrokeWidth(vg, block ? 1.8f : 1.1f);
  nvgStroke(vg);
  nvgRestore(vg);
}

void drawArrangement(const DrawArgs& args) {
  auto* vg = args.vg;
  nvgSave(vg);
  nvgIntersectScissor(vg, 0, 0, box.size.x, box.size.y);
  const bool light = !darkPanel();
  auto green = light ? nvgRGB(0, 96, 78) : COLOR_COMPUTERSCARE_GREEN;
  auto path = [&](int index, bool swap) {
    auto& slot = arrangeSlots[index];
    // Block slots precede the controls in memberFrames order.
    if (slot.key.kind == PanelKey::Block && index < int(memberFrames.size())) {
      memberFrames[index]->outlinePath(vg);
      return;
    }
    auto r = slot.box;
    nvgBeginPath(vg);
    if (swap)
      nvgRoundedRect(vg, r.pos.x + 1.5f, r.pos.y + 1.5f, r.size.x - 3,
                     r.size.y - 3, 2);
    else
      nvgRect(vg, r.pos.x + 1, r.pos.y + 1, r.size.x - 2, r.size.y - 2);
  };
  auto outline = [&](int index, bool selected) {
    path(index, false);
    if (selected) {
      nvgFillColor(
          vg, light ? nvgRGBA(0, 172, 130, 85) : nvgRGBA(25, 210, 164, 75));
      nvgFill(vg);
    }
    nvgStrokeColor(vg, green);
    nvgStrokeWidth(vg, selected ? 2.f : (light ? 1.4f : 1.f));
    nvgStroke(vg);
  };
  bool dragging = arrangeFrom >= 0 && pressedCaption.empty();
  int active = editingCaption();
  int highlighted = active >= 0 ? active : hoveredCaption;
  const auto* caption =
      !dragging && highlighted >= 0 && highlighted < int(controlLabels.size())
          ? &controlLabels[highlighted]
          : nullptr;
  bool target = dragging && arrangeOver >= 0 && arrangeOver != arrangeFrom;
  bool swapping = target && placement == Drop::Swap;
  auto ink = nvgRGB(16, 20, 18);
  for (int i = 0; i < int(arrangeSlots.size()); ++i) {
    auto& slot = arrangeSlots[i];
    if (!dragging) {
      if ((!caption && i == arrangeOver) || slot.key.kind == PanelKey::Block)
        outline(i, !caption && i == arrangeOver);
    } else if (i == arrangeFrom) {
      drawArrangementHole(args, slot);
    } else if (acceptsDrop(slot.key) &&
               (!customParamDrag() || slot.key.isParam())) {
      outline(i, true);
    }
  }
  if (dragging) {
    const auto& source = arrangeSlots[arrangeFrom];
    if (auto* face = source.face.get()) {
      nvgSave(vg);
      auto delta = arrangePointer - source.box.getCenter();
      nvgTranslate(vg, delta.x, delta.y);
      nvgGlobalAlpha(vg, .78f);
      auto preview = args;
      preview.clipBox = source.box;
      drawChild(face, preview);
      nvgRestore(vg);
    } else if (source.key.kind == PanelKey::Block) {
      // A small clipped copy leaves the destination visible during a move.
      auto r = source.box;
      auto center = r.getCenter();
      float scale = std::min(.65f, 95.f / std::max(r.size.x, r.size.y));
      nvgSave(vg);
      nvgTranslate(vg, arrangePointer.x, arrangePointer.y);
      nvgScale(vg, scale, scale);
      nvgTranslate(vg, -center.x, -center.y);
      nvgIntersectScissor(vg, r.pos.x, r.pos.y, r.size.x, r.size.y);
      if (hasArrangeSnapshot(args)) {
        nvgBeginPath(vg);
        nvgRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y);
        nvgFillPaint(
            vg, nvgImagePattern(vg, r.pos.x - r.size.x, r.pos.y, 2 * r.size.x,
                                r.size.y, 0, arrangeDrag->getImageHandle(), 1));
        nvgFill(vg);
      } else {
        auto preview = args;
        preview.clipBox = r;
        ModuleWidget::draw(preview);
      }
      nvgRestore(vg);
    }
  }
  float pulse = target ? std::sin(system::getTime() * 4.5) : 0.f;
  auto yellow = nvgRGB(255, 218 + 12 * pulse, 36);
  if (swapping || (target && customParamDrag() &&
                   arrangeSlots[arrangeOver].key.kind == PanelKey::Block)) {
    path(arrangeOver, true);
    nvgStrokeColor(vg, ink);
    nvgStrokeWidth(vg, 4.6f + .6f * pulse);
    nvgStroke(vg);
    nvgStrokeColor(vg, yellow);
    nvgStrokeWidth(vg, 3.f + .6f * pulse);
    nvgStroke(vg);
  } else if (target) {
    auto r = arrangeSlots[arrangeOver].box;
    float x = clamp(placement == Drop::After ? r.getRight() : r.pos.x, 3.5f,
                    box.size.x - 3.5f);
    float width = 5.f + .65f * pulse;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x - width * .5f, r.pos.y - 2, width, r.size.y + 4, 2);
    nvgFillColor(vg, yellow);
    nvgFill(vg);
    nvgStrokeWidth(vg, 1.2f);
    nvgStrokeColor(vg, nvgRGB(16, 20, 18));
    nvgStroke(vg);
  }
  if (caption) {
    auto b = caption->renameBounds();
    nvgBeginPath(vg);
    nvgRoundedRect(vg, b.pos.x + 1, b.pos.y, b.size.x - 2, b.size.y, 2);
    nvgFillColor(vg,
                 nvgRGBA(255, 218, 36, light && !caption->output ? 152 : 58));
    nvgFill(vg);
    if (light) {
      nvgStrokeColor(vg, ink);
      nvgStrokeWidth(vg, 3.5f);
      nvgStroke(vg);
    }
    nvgStrokeColor(vg, yellow);
    nvgStrokeWidth(vg, 2);
    nvgStroke(vg);
  }
  nvgRestore(vg);
}
