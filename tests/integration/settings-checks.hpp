#pragma once
// Isolated scene with no Settings module present, as after removing the panel.
void checkSettings(const std::string& output, float scale) {
  using namespace rack;
  auto require = [](bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
  };
  unsetenv("VCVMON_CONTROL");
  auto* scene = APP->scene;
  scene->box.size = Vec(1000, 700);
  auto findToolbar = [&]() -> widget::Widget* {
    for (auto* child : scene->children)
      if (child->visible)
        for (auto* w : child->children)
          if (auto* b = dynamic_cast<ui::Button*>(w))
            if (b->text == "Save version") return child;
    return nullptr;
  };
  require(!findToolbar(), "Default is opt-in");
  // Exercise the real controls before removing the module.
  {
    auto* module = modelComputerscareSettings->createModule();
    APP->engine->addModule(module);
    std::unique_ptr<app::ModuleWidget> panel(
        modelComputerscareSettings->createModuleWidget(module));
    auto press = [&](float y) {
      widget::EventContext hit;
      event::Button e;
      e.context = &hit;
      e.pos = Vec(40, y);
      e.button = GLFW_MOUSE_BUTTON_LEFT;
      e.action = GLFW_PRESS;
      e.mods = 0;
      panel->onButton(e);
      require(hit.target && hit.target != panel.get(),
              "Settings panel control missing");
      event::DragDrop drop;
      drop.button = e.button;
      drop.origin = hit.target;
      hit.target->onDragDrop(drop);
    };
    APP->patch->path =
        asset::user("control" + std::to_string(random::u32()) + "a.vcv");
    press(100);
    require(system::exists(APP->patch->path), "Version button did not save");
    auto version = APP->patch->path;
    press(155);
    require(APP->patch->path != version && system::exists(APP->patch->path),
            "Branch button did not save");
    press(245);
    require(findToolbar(), "Toolbar button did not enable toolbar");
    press(300);
    auto* options = dynamic_cast<ui::MenuOverlay*>(scene->children.back());
    require(options, "Options button did not open a menu");
    scene->removeChild(options);
    delete options;
    APP->patch->path.clear();
  }
  require(findToolbar(), "Toolbar lost when module removed");
  auto* root = ::settingsToJson();
  require(json_is_true(json_object_get(root, "versionToolbar")),
          "Toolbar preference not serialized");
  for (auto key : {"menuLogo", "versionToolbar", "saveShortcuts"}) {
    if (std::string(key) != "versionToolbar")
      require(json_is_false(json_object_get(root, key)),
              "Default extension disabled");
    json_object_set_new(root, key, json_true());
  }
  json_object_set_new(root, "minimalToolbar", json_false());
  json_object_set_new(root, "folderMode", json_true());
  json_object_set_new(root, "branchKey", json_integer(GLFW_KEY_J));
  ::settingsFromJson(root);
  ::installDevWatcherToolbar();
  auto* bar = scene->menuBar;
  bar->box.size.x = 950;
  bar->step();
  bar->step();
  ui::Button* logo = nullptr;
  for (auto* layout : bar->children)
    for (auto* w : layout->children)
      if (auto* b = dynamic_cast<ui::Button*>(w))
        if (b->visible && b->text.empty()) {
          require(!logo, "Logo duplicated");
          logo = b;
        }
  require(logo, "Logo missing");
  auto render = [&](widget::Widget* w, const std::string& file) {
    auto* parent = w->parent;
    auto pos = w->box.pos;
    if (parent) parent->removeChild(w);
    w->box.pos = Vec();
    capture(w, output + "/" + file, scale, false);
    w->box.pos = pos;
    if (parent) parent->addChild(w);
  };
  render(bar, "01-menu-bar.png");
  auto* toolbar = findToolbar();
  require(toolbar, "Missing public toolbar");
  toolbar->step();
  for (auto* w : toolbar->children)
    if (auto* b = dynamic_cast<ui::Button*>(w))
      if (b->visible)
        require(b->text != "Rebuild" && b->text != "Pause" && !b->text.empty(),
                "Public toolbar exposes dev controls");
  render(toolbar, "02-toolbar.png");
  checkPatchSaves(toolbar, render);
  json_object_set_new(root, "minimalToolbar", json_true());
  ::settingsFromJson(root);
  toolbar->step();
  require(toolbar->box.size.x == 124, "Compact public toolbar");
  render(toolbar, "03-compact.png");
  std::string base = asset::user("test" + std::to_string(random::u32()) + "a");
  APP->patch->path = base + ".vcv";
  auto key = [&](int k, int action = GLFW_PRESS) {
    widget::EventContext context;
    event::HoverKey e;
    e.context = &context;
    e.pos = Vec(20, 150);
    e.key = k;
    e.action = action;
    e.mods = RACK_MOD_CTRL | GLFW_MOD_ALT;
    scene->onHoverKey(e);
  };
  event::Action click;
  logo->onAction(click);
  auto* overlay = dynamic_cast<ui::MenuOverlay*>(scene->children.back());
  require(overlay, "Logo opens a menu");
  overlay->step();
  key(GLFW_KEY_S);
  require(APP->patch->path == base + ".vcv", "Shortcut fired under menu");
  auto* menu = dynamic_cast<ui::Menu*>(overlay->children.front());
  require(menu, "Missing menu");
  ui::MenuItem* save = nullptr;
  for (auto* child : menu->children)
    if (auto* item = dynamic_cast<ui::MenuItem*>(child))
      if (item->text == "Save version") save = item;
  require(save, "Logo menu missing save");
  save->onAction(click);
  scene->removeChild(overlay);
  delete overlay;
  std::string first = APP->patch->path;
  require(system::exists(first), "Logo menu save failed");
  key(GLFW_KEY_S, GLFW_REPEAT);
  key(GLFW_KEY_B);
  ui::TextField field;
  APP->event->setSelectedWidget(&field);
  key(GLFW_KEY_S);
  APP->event->setSelectedWidget(nullptr);
  require(APP->patch->path == first,
          "Shortcut fired on repeat, remapped key or while typing");
  key(GLFW_KEY_S);
  require(APP->patch->path != first && system::exists(APP->patch->path),
          "Version shortcut failed");
  auto second = APP->patch->path;
  key(GLFW_KEY_J);
  require(APP->patch->path != second && system::exists(APP->patch->path),
          "Branch shortcut failed");
  // Actual Rack archives in an isolated family. Dates below are example data
  // only for the screenshots. Verify the on-disk timestamps first.
  auto sample = asset::user("version-demo-" + std::to_string(random::u32()));
  system::createDirectories(sample);
  std::vector<std::string> names = {
      "patchx",       "patchx1",      "patchx2",      "patchx3",
      "patchx3-dog",  "patchx3-dog1", "patchx3-dog2", "patchx3-dog3",
      "patchx3-dog4", "patchx3-dog5", "patchx3-fox",  "patchx3-fox1",
      "patchx3-pig",  "patchx3-pig1", "patchx4",      "other"};
  for (auto& name : names) {
    auto path = system::join(sample, name + ".vcv");
    std::ifstream input(first, std::ios::binary);
    std::ofstream output(path, std::ios::binary);
    output << input.rdbuf();
  }
  APP->patch->path = system::join(sample, "patchx3-dog5.vcv");
  key(GLFW_KEY_V);
  auto* browser =
      dynamic_cast<cssettings::VersionBrowser*>(scene->children.back());
  require(browser, "Version shortcut");
  browser->step();
  require(browser->rows.size() == 13 && browser->selected == browser->current,
          "Family tree and expansion");
  require(browser->selected->modified && browser->selected->created &&
              browser->selected->bytes,
          "macOS timestamps");
  int index = 0;
  for (auto& name : names) {
    if (name == "other") break;
    auto& v = browser->tree.entries.at(name);
    std::tm demo{};
    demo.tm_year = 126;
    demo.tm_mon = 11;
    demo.tm_mday = 14 + index / 4;
    demo.tm_hour = 12 + index % 4;
    demo.tm_min = (index * 17) % 60;
    demo.tm_isdst = -1;
    v.created = std::mktime(&demo);
    v.modified = v.created + (index * 413) % 1600;
    ++index;
  }
  auto navigate = [&](int k) {
    widget::EventContext ctx;
    event::SelectKey e;
    e.context = &ctx;
    e.key = k;
    e.action = GLFW_PRESS;
    e.mods = 0;
    browser->onSelectKey(e);
    browser->step();
  };
  navigate(GLFW_KEY_UP);
  require(browser->selected->stem == "patchx3-dog4", "Keyboard navigation");
  render(browser->panel, "06-versions.png");
  navigate(GLFW_KEY_LEFT);
  navigate(GLFW_KEY_LEFT);
  require(browser->rows.size() == 8, "Collapse");
  navigate(GLFW_KEY_RIGHT);
  browser->switchView(true);
  browser->step();
  require(
      browser->rows.size() == 15 && browser->rows.front()->stem == "patchx4",
      "Recent order");
  render(browser->panel, "07-recent.png");
  browser->search->setText("DOG3");
  browser->step();
  require(
      browser->rows.size() == 1 && browser->selected->stem == "patchx3-dog3",
      "Search");
  navigate(GLFW_KEY_ENTER);
  require(APP->patch->path == system::join(sample, "patchx3-dog3.vcv"),
          "Load selected version");
  scene->removeChild(browser);
  delete browser;
  std::puts(
      "Version tree, metadata, collapse, recent, search and Rack load passed");
  require(system::getEntries(sample).size() == names.size(),
          "Browsing wrote extra files");
  {
    auto custom = system::join(sample, "jam-evening.vcv");
    auto parent = system::join(sample, "jam.vcv");
    auto numbered = system::join(sample, "jam-evening7-sunset3.vcv");
    for (auto file : {custom, numbered}) std::ofstream(file) << "{}";
    cssettings::VersionTree standalone;
    cssettings::scanVersions(standalone, numbered);
    require(standalone.root->path == custom, "No inferred parent for standalone hyphenated names");
    std::ofstream(parent) << "{}";
    cssettings::VersionTree related;
    cssettings::scanVersions(related, custom);
    require(related.root->path == parent && related.list(true, "").size()==3,
            "Custom branches resolve with an unnumbered parent or missing numbered parent");
  }
  // The original is outside the managed directory. Discover it in both
  // directions, then load it through the popup by double-clicking a row.
  auto original = base + ".vcv";
  {
    std::ifstream input(first, std::ios::binary);
    std::ofstream output(original, std::ios::binary);
    output << input.rdbuf();
  }
  cssettings::VersionTree fromOriginal;
  cssettings::scanVersions(fromOriginal, original);
  require(fromOriginal.list(true, "").size() == 4,
          "Original discovers managed directory");
  APP->patch->path = second;
  key(GLFW_KEY_V);
  browser = dynamic_cast<cssettings::VersionBrowser*>(scene->children.back());
  require(browser, "Reopen browser");
  browser->step();
  require(cssettings::prefs.recent, "Remember recent view");
  browser->switchView(false);
  browser->step();
  require(browser->rows.front()->path == original,
          "Versions discover original");
  widget::EventContext clicks;
  event::Button press;
  press.context = &clicks;
  press.action = GLFW_PRESS;
  press.button = GLFW_MOUSE_BUTTON_LEFT;
  press.mods = 0;
  press.pos = Vec(90, 12);
  browser->list->onButton(press);
  require(browser->selected->path == original && APP->patch->path == second,
          "Single click just selects");
  browser->list->onButton(press);
  event::DoubleClick twice;
  twice.context = &clicks;
  browser->list->onDoubleClick(twice);
  require(APP->patch->path == original, "Double click loads original");
  scene->removeChild(browser);
  delete browser;
  for (auto key : {"menuLogo", "versionToolbar", "saveShortcuts"})
    json_object_set_new(root, key, json_false());
  ::settingsFromJson(root);
  json_decref(root);
  require(!findToolbar() && !logo->visible, "Extension did not turn off");
  auto path = APP->patch->path;
  key(GLFW_KEY_S);
  require(APP->patch->path == path, "Shortcut still active");
  std::puts(
      "Settings opt-in, logo menu, toolbar, version saves and shortcut checks "
      "passed");
}
