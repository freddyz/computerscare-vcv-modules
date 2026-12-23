// Included inside Beekapoo. Only the title row is replaced.
enum class PanelMode { Normal, Arrange, Expose, FrontLock, SubpatchLock };
PanelMode panelMode() const;
void finishPanelMode();

bool modeHeaderAt(Vec pos) {
  return panelMode() != PanelMode::Normal && titleFrame->box.contains(pos) &&
         !getInput(Module::ACTIONS_INPUT)->box.contains(pos);
}

phlooper::WarpedBlock modePlate;
ActionButton modeDone, arrangeEdit;
Rect arrangeEditBox() {
  const float width = box.size.x;
  if (width < 75) return Rect(width - 20, 2, 16, 15);
  float size = width < 90 ? 16 : 20;
  float y = (29 + titleFrame->box.getBottom() - size) * .5f;
  return Rect(width - size - 4, y, size, size);
}
Rect modeDoneBox() {
  float w = box.size.x;
  if (w < 75) {
    auto jack = getInput(Module::ACTIONS_INPUT)->box;
    return Rect(
        Vec(jack.getRight() + 1, std::max(31.f, jack.getCenter().y - 10)),
        Vec(w - jack.getRight() - 3, 21));
  }
  float width = clamp(w * .39f, 31.f, 52.f);
  return Rect(Vec(w - width - 4, 4), Vec(width, 23));
}

void drawModeHeader(const DrawArgs& args, PanelMode mode) {
  auto* vg = args.vg;
  auto green = COLOR_COMPUTERSCARE_GREEN;
  auto ink = nvgRGB(16, 20, 18);
  const char *titleText, *first, *second, *shortHint, *fullHint;
  NVGcolor color;
  switch (mode) {
    case PanelMode::Arrange:
      titleText = "Arrange / Rename";
      first = "Drag to move";
      second = "Click label to rename";
      shortHint = "Drag / click";
      fullHint = "Drag to move or click a label to rename";
      color = nvgRGB(250, 213, 92);
      break;
    case PanelMode::Expose:
      titleText = "Expose";
      first = "Click a knob";
      second = "or jack";
      shortHint = "Knob / jack";
      fullHint = "Click a knob or jack";
      color = nvgRGB(115, 220, 181);
      break;
    case PanelMode::FrontLock:
      titleText = "Lock";
      first = "Click a control";
      second = "to toggle lock";
      shortHint = "Click control";
      fullHint = "Click a control to toggle lock";
      color = nvgRGB(250, 159, 116);
      break;
    case PanelMode::SubpatchLock:
      titleText = "Lock";
      first = "Click a knob";
      second = "or module";
      shortHint = "Knob / module";
      fullHint = "Click a knob or module";
      color = nvgRGB(250, 159, 116);
      break;
    default:
      return;
  }
  nvgSave(vg);
  // Keep the jack on its original panel and cover only the inactive controls.
  auto jack = getInput(Module::ACTIONS_INPUT)->box;
  float width = box.size.x;
  bool stacked = width < 210;
  bool tiny = width < 75;
  auto done = modeDoneBox();
  bool showEdit = mode == PanelMode::Arrange;
  Rect eye = arrangeEditBox();
  // Reuse the native warped faces so the jack sits on the same surface
  // as it does in play mode, without an extra rectangular backing.
  drawChild(titleFrame, args);
  drawChild(getInput(Module::ACTIONS_INPUT), args);
  auto plate = [&](Rect bounds, NVGcolor face, unsigned seed) {
    modePlate.configure(bounds, 3.2f, 2.6f, seed, face);
    nvgSave(vg);
    nvgTranslate(vg, bounds.pos.x, bounds.pos.y);
    modePlate.draw(args);
    nvgRestore(vg);
    return Rect(bounds.pos + Vec(3, 1), bounds.size - Vec(9, 4));
  };
  nvgFontFaceId(
      vg, computerscare::type::handle(computerscare::type::Face::Display));
  nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
  auto text = [&](const char* value, float left, float right, float y,
                  float size, NVGcolor color) {
    nvgFontSize(vg, size);
    float measured = nvgTextBounds(vg, 0, 0, value, nullptr, nullptr);
    if (measured > right - left - 2)
      nvgFontSize(vg, size * (right - left - 2) / measured);
    nvgFillColor(vg, color);
    nvgText(vg, (left + right) * .5f, y, value, nullptr);
  };
  float end = tiny ? width - 1 : stacked ? done.pos.x : jack.pos.x - 1;
  if (showEdit && tiny) end = eye.pos.x;
  Rect title = plate(Rect(1, 1, end - 1, tiny ? 17 : 28), ink, 431);
  if (mode == PanelMode::Arrange && title.size.x < 52 && !tiny) {
    text("Arrange /", title.pos.x, title.getRight(), title.getCenter().y - 5,
         10, green);
    text("Rename", title.pos.x, title.getRight(), title.getCenter().y + 5, 10,
         green);
  } else
    text(titleText, title.pos.x, title.getRight(), title.getCenter().y, 16,
         green);

  float left = stacked && !tiny ? jack.getRight() + 1 : 1;
  float top = tiny ? 18 : 29;
  float bottom = tiny ? 31 : titleFrame->box.getBottom();
  float right = showEdit && !tiny ? eye.pos.x : width - 2;
  Rect hint = plate(Rect(left, top, right - left, bottom - top), color, 374);
  float y = hint.getCenter().y;
  if (tiny || !stacked) {
    text(tiny ? shortHint : fullHint, hint.pos.x, hint.getRight(), y,
         tiny ? 8 : 13, ink);
  } else {
    float size = std::min(13.f, (hint.size.y - 2) * .5f);
    text(first, hint.pos.x, hint.getRight(), y - size * .5f, size, ink);
    text(
        mode == PanelMode::Arrange && hint.size.x < 65 ? "Click label" : second,
        hint.pos.x, hint.getRight(), y + size * .5f, size, ink);
  }
  if (showEdit) {
    arrangeEdit.box = eye;
    nvgSave(vg);
    nvgTranslate(vg, eye.pos.x, eye.pos.y);
    arrangeEdit.draw(args);
    nvgRestore(vg);
  }
  modeDone.box = done;
  nvgSave(vg);
  nvgTranslate(vg, done.pos.x, done.pos.y);
  modeDone.draw(args);
  nvgRestore(vg);
  nvgRestore(vg);
}
