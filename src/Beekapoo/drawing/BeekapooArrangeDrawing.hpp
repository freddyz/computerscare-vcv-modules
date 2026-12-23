// Included inside Beekapoo. Geometry, transparent cutouts and drag feedback.
// Grow sideways and upward into unused panel space, leaving the caption
// below the control intact. Compute once per lift so all passes agree.
Rect openingFor(const ArrangeSlot& slot) const {
  Rect r = slot.box;
  if (slot.key.kind != PanelKey::Param) return r;
  unsigned hash = unsigned(slot.key.module) * 2246822519u +
                  unsigned(slot.key.index) * 2654435761u;
  hash ^= hash >> 16;
  float amount = .25f * float(hash & 255u) / 255.f;
  auto fits = [&](Rect region) {
    for (const auto& other : arrangeSlots) {
      if (other.key.kind == PanelKey::Block) {
        if (other.key.module == slot.key.module &&
            !other.box.contains(region.grow(Vec(3, 3))))
          return false;
      } else if (!(other.key == slot.key) && other.box.intersects(region))
        return false;
    }
    for (const auto& label : controlLabels) {
      float height = label.maxHeight > 0 ? label.maxHeight : 26.f;
      float x = label.pos.x -
                (label.align == NVG_ALIGN_CENTER ? label.width * .5f : 0);
      float y = label.pos.y - (label.maxHeight > 0 ? 0 : height * .5f);
      Rect caption(Vec(x, y), Vec(label.width, height));
      if (!caption.intersects(slot.box) && caption.intersects(region))
        return false;
    }
    return true;
  };
  for (float scale : {1.f, .5f, .25f}) {
    Rect wider = r.grow(Vec(slot.box.size.x * amount * .5f * scale, 0));
    if (fits(wider)) {
      r = wider;
      break;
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

// NanoVG only supports rectangular clipping. Leave the source cell open
// through every layer, then fill just the panel lip and inside walls.
template <typename Paint>
void drawAroundOpening(const DrawArgs& args, Paint paint) {
  if (arrangeFrom < 0) {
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

void drawArrangementHole(NVGcontext* vg, const ArrangeSlot& slot) {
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
  auto green = COLOR_COMPUTERSCARE_GREEN;
  auto outline = [&](Rect r, bool selected) {
    nvgBeginPath(vg);
    nvgRect(vg, r.pos.x + 1, r.pos.y + 1, r.size.x - 2, r.size.y - 2);
    if (selected) {
      nvgFillColor(vg, nvgRGBA(25, 210, 164, 75));
      nvgFill(vg);
    }
    nvgStrokeColor(vg, green);
    nvgStrokeWidth(vg, selected ? 2.f : 1.f);
    nvgStroke(vg);
  };
  bool dragging = arrangeFrom >= 0;
  bool target = dragging && arrangeOver >= 0 && arrangeOver != arrangeFrom;
  bool swapping = target && placement == Drop::Swap;
  auto ink = nvgRGB(16, 20, 18);
  // Keep the same panel geometry as in play mode.
  nvgFontFaceId(
      vg, computerscare::type::handle(computerscare::type::Face::Display));
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  if (ownFrame->visible) {
    auto strip = ownFrame->box;
    nvgBeginPath(vg);
    nvgRect(vg, 0, strip.pos.y, strip.size.x, strip.size.y);
    nvgFillColor(vg, ink);
    nvgFill(vg);
    nvgFillColor(vg, green);
    nvgFontSize(vg, clamp(strip.size.x / 14.f, 8.f, 14.f));
    const char* hint = swapping   ? "Release to swap"
                       : target   ? "Release to drop"
                       : dragging ? "Move to a green target"
                                  : "Drag a heading or control";
    if (strip.size.x < 130)
      hint = target     ? "Release"
             : dragging ? "Aim for green"
                        : "Drag to reorder";
    nvgText(vg, strip.getCenter().x, strip.getCenter().y, hint, nullptr);
  }
  for (int i = 0; i < int(arrangeSlots.size()); ++i) {
    auto& slot = arrangeSlots[i];
    if (!dragging) {
      if (i == arrangeOver || slot.key.kind == PanelKey::Block)
        outline(slot.box, i == arrangeOver);
    } else if (i == arrangeFrom) {
      drawArrangementHole(vg, slot);
    } else if (slot.key.sameList(arrangeSlots[arrangeFrom].key)) {
      outline(slot.box, true);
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
      auto preview = args;
      preview.clipBox = r;
      ModuleWidget::draw(preview);
      nvgRestore(vg);
    }
  }
  float pulse = target ? std::sin(system::getTime() * 4.5) : 0.f;
  auto yellow = nvgRGB(255, 218 + 12 * pulse, 36);
  if (swapping) {
    auto dest = arrangeSlots[arrangeOver].box;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, dest.pos.x + 1.5f, dest.pos.y + 1.5f, dest.size.x - 3,
                   dest.size.y - 3, 2);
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
  auto r = titleFrame->box;
  nvgBeginPath(vg);
  nvgRect(vg, r.pos.x + 1, r.pos.y + 1, r.size.x - 2, r.size.y - 2);
  nvgFillColor(vg, green);
  nvgFill(vg);
  nvgFontFaceId(
      vg, computerscare::type::handle(computerscare::type::Face::Display));
  nvgFontSize(vg, 13);
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  nvgFillColor(vg, nvgRGB(16, 20, 18));
  float cy = r.getCenter().y;
  float actionX = (r.size.x - 55) * .5f;
  if (swapping) {
    float iconX = r.size.x >= 150 ? actionX - 18 : r.size.x * .5f - 18;
    if (r.size.x < 72) iconX = r.size.x * .5f;
    nvgSave(vg);
    nvgTranslate(vg, iconX, cy);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, -13, -10, 26, 20, 4);
    nvgFillColor(vg, ink);
    nvgFill(vg);
    nvgStrokeColor(vg, green);
    nvgStrokeWidth(vg, 1.8f);
    for (int direction : {-1, 1}) {
      nvgBeginPath(vg);
      nvgMoveTo(vg, -8 * direction, -3 * direction);
      nvgLineTo(vg, 8 * direction, -3 * direction);
      nvgLineTo(vg, 4 * direction, -7 * direction);
      nvgStroke(vg);
    }
    nvgRestore(vg);
  }
  if (r.size.x >= 150) {
    const char* help = ownFrame->visible ? "Arrange" : "Drag to reorder";
    if (target)
      help = swapping                   ? "Swap"
             : placement == Drop::After ? "Insert after"
                                        : "Insert before";
    nvgText(vg, actionX + (swapping ? 16 : 0), cy, help, nullptr);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, r.getRight() - 54, cy - 11, 47, 22, 3);
    nvgFill(vg);
    nvgFillColor(vg, green);
    nvgText(vg, r.getRight() - 30, cy, "Done", nullptr);
  } else if (!swapping || r.size.x >= 72)
    nvgText(vg, r.getCenter().x + (swapping ? 16 : 0), cy, "Done", nullptr);
  nvgRestore(vg);
}
