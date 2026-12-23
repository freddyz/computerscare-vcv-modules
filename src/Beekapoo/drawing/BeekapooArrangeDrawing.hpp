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
  if (slot.key.kind != PanelKey::Param) return r;
  unsigned hash = openingSeed(slot.key);
  float amount = .44f + .32f * float(hash & 255u) / 255.f;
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
  bool dragging = arrangeFrom >= 0 && pressedCaption.empty();
  int active = editingCaption();
  int highlighted = active >= 0 ? active : hoveredCaption;
  const auto* caption =
      !dragging && highlighted >= 0 && highlighted < int(controlLabels.size())
          ? &controlLabels[highlighted]
          : nullptr;
  std::string rename;
  if (caption)
    rename = "Rename  " + renameSource(caption->targets.front().module);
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
    if (caption) hint = active >= 0 ? "Tab / Shift+Tab" : "Click to rename";
    nvgText(vg, strip.getCenter().x, strip.getCenter().y, hint, nullptr);
  }
  for (int i = 0; i < int(arrangeSlots.size()); ++i) {
    auto& slot = arrangeSlots[i];
    if (!dragging) {
      if (i == arrangeOver || slot.key.kind == PanelKey::Block)
        outline(slot.box, !caption && i == arrangeOver);
    } else if (i == arrangeFrom) {
      drawArrangementHole(args, slot);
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
  if (caption) {
    auto b = caption->bounds();
    nvgBeginPath(vg);
    nvgRoundedRect(vg, b.pos.x + 1, b.pos.y, b.size.x - 2, b.size.y, 2);
    nvgFillColor(vg, nvgRGBA(255, 218, 36, 58));
    nvgFill(vg);
    nvgStrokeColor(vg, yellow);
    nvgStrokeWidth(vg, 2);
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
    auto polygon = [&](NVGcolor color, std::initializer_list<Vec> points) {
      nvgBeginPath(vg);
      nvgMoveTo(vg, points.begin()->x, points.begin()->y);
      for (auto it = points.begin() + 1; it != points.end(); ++it)
        nvgLineTo(vg, it->x, it->y);
      nvgClosePath(vg);
      nvgFillColor(vg, color);
      nvgFill(vg);
    };
    polygon(ink,
            {{-14, -9}, {10, -11}, {14, -8}, {15, 10}, {-10, 11}, {-14, 8}});
    polygon(nvgRGB(84, 91, 86), {{11, -9}, {13, -7}, {14, 9}, {11, 7}});
    polygon(nvgRGB(55, 62, 58), {{-12, 8}, {10, 7}, {13, 9}, {-10, 10}});
    polygon(green,
            {{-11, -6}, {2, -6}, {1, -9}, {9, -5}, {2, 0}, {2, -3}, {-10, -2}});
    polygon(green,
            {{-12, 3}, {-5, -2}, {-5, 1}, {8, 0}, {9, 4}, {-4, 4}, {-4, 7}});
    nvgRestore(vg);
  }
  if (r.size.x >= 150 || (caption && r.size.x >= 100)) {
    const char* help = r.size.x >= 300
                           ? "Drag to arrange, click labels to rename"
                           : "Arrange/Rename";
    if (target)
      help = swapping                   ? "Swap"
             : placement == Drop::After ? "Insert after"
                                        : "Insert before";
    if (caption) {
      help = rename.c_str();
      float width = nvgTextBounds(vg, 0, 0, help, nullptr, nullptr);
      float fit = 13.f * (r.size.x - 66) / std::max(width, 1.f);
      if (fit < 9.f)
        help = "Rename";
      else
        nvgFontSize(vg, std::min(13.f, fit));
    }
    nvgText(vg, actionX + (swapping ? 16 : 0), cy, help, nullptr);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, r.getRight() - 54, cy - 11, 47, 22, 3);
    nvgFill(vg);
    nvgFillColor(vg, green);
    nvgFontSize(vg, 13);
    nvgText(vg, r.getRight() - 30, cy, "Done", nullptr);
  } else if (!swapping || r.size.x >= 72)
    nvgText(vg, r.getCenter().x + (swapping ? 16 : 0), cy,
            caption ? "Rename" : "Done", nullptr);
  nvgRestore(vg);
}
