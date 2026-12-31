#pragma once
// Isolated scene with no Vatch Persions module present, as after removing the panel.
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
  auto badge = [&]() -> cssettings::SaveBadge* {
    cssettings::SaveBadge* found = nullptr;
    for (auto* child : scene->children)
      if (auto* b = dynamic_cast<cssettings::SaveBadge*>(child)) {
        require(!found, "Save confirmations must never stack");
        found = b;
      }
    return found;
  };
  require(!findToolbar(), "Default is opt-in");
  require(cssettings::prefs.naming.location == cssettings::Versions, "Fresh installs save in Versions");
  // Exercise the real controls before removing the module.
  {
    auto* module = modelComputerscareVatchPersions->createModule();
    APP->engine->addModule(module);
    std::unique_ptr<app::ModuleWidget> panel(
        modelComputerscareVatchPersions->createModuleWidget(module));
    require(panel->box.size.x == 4 * RACK_GRID_WIDTH, "Vatch Persions is 4 HP");
    auto press = [&](float y) {
      widget::EventContext hit;
      event::Button e;
      e.context = &hit;
      e.pos = Vec(panel->box.size.x / 2, y);
      e.button = GLFW_MOUSE_BUTTON_LEFT;
      e.action = GLFW_PRESS;
      e.mods = 0;
      panel->onButton(e);
      require(hit.target && hit.target != panel.get(),
              "Vatch Persions panel control missing");
      event::DragDrop drop;
      drop.button = e.button;
      drop.origin = hit.target;
      hit.target->onDragDrop(drop);
    };
    APP->patch->path =
        asset::user("control" + std::to_string(random::u32()) + "a.vcv");
    press(65);
    require(system::exists(APP->patch->path), "Version button did not save");
    auto* initialBadge = badge();
    require(initialBadge && initialBadge->title == "Version saved",
            "Panel confirms version even with toolbar and logo off");
    auto version = APP->patch->path;
    press(111);
    require(APP->patch->path != version && system::exists(APP->patch->path),
            "Branch button did not save");
    require(badge() == initialBadge && badge()->title == "Branch saved",
            "Rapid saves replace the badge");
    const auto branch = APP->patch->path;
    press(157);
    require(APP->patch->path == branch && badge() &&
                badge()->title == "Copy saved",
            "Save Copy button saves a copy without switching patches");
    press(224);
    auto* versions =
        dynamic_cast<cssettings::VersionBrowser*>(scene->children.back());
    require(versions, "Browse button opens version history");
    scene->removeChild(versions);
    delete versions;
    press(288);
    require(cssettings::prefs.logo && !findToolbar(), "Menu toggle is independent");
    press(288);
    require(!cssettings::prefs.logo, "Menu toggle did not turn off");
    press(261);
    require(findToolbar(), "Toolbar button did not enable toolbar");
    press(317);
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
  require(badge() && badge()->title == "Version saved",
          "Toolbar uses the shared confirmation");
  {
    using namespace cssettings;
    auto previous = APP->patch->path;
    auto& n = prefs.naming;
    auto backup = n;
    DEFER({
      n = backup;
      APP->patch->path = previous;
    });
    auto dir = asset::user("versions-" + std::to_string(random::u32()));
    system::createDirectories(dir);
    auto path = [&](std::string name) { return system::join(dir, name); };
    auto source = path("drone.vcv");
    std::ofstream(source) << "original";
    APP->patch->path = source;
    n.location = Versions;
    n.separator = "-v";
    n.digits = 3;
    require(saves().saveTargets(source).version ==
                    path("Versions/drone-v001.vcv") &&
                !system::exists(path("Versions")),
            "Preview must leave shared folder absent");
    auto* edit = new history::Action;
    APP->history->push(edit);
    int saved = APP->history->savedIndex;
    saves().writePatch(false, true);
    auto copyPath = path("Versions/drone-v001.vcv");
    require(system::exists(copyPath) && APP->patch->path == source &&
                saved == APP->history->savedIndex && !APP->history->isSaved(),
            "Save Copy must preserve the open path and unsaved changes");
    require(badge()->title == "Copy saved",
            "Save Copy badge identifies the action");
    badge()->step();
    require(badge()->box.getRight() < toolbar->box.pos.x ||
                badge()->box.pos.y > toolbar->box.getBottom(),
            "Badge clears the expanded toolbar");
    render(badge(), "10-save-copy.png");
    auto unpack = path("inspect");
    system::createDirectories(unpack);
    system::unarchiveToDirectory(copyPath, unpack);
    auto* archive =
        json_load_file(path("inspect/patch.json").c_str(), 0, nullptr);
    require(archive && !json_is_true(json_object_get(archive, "unsaved")),
            "Dirty copy must open clean");
    json_decref(archive);
    n.location = Project;
    require(
        saves().saveTargets(copyPath).version == path("drone/drone-v002.vcv"),
        "Switch from shared to project uses original name before any project "
        "folder exists");
    saves().writePatch(false, false);
    require(APP->patch->path == path("drone/drone-v002.vcv"),
            "Count copies after switching to project folder");
    n.location = Versions;
    saves().writePatch(false, true);
    require(system::exists(path("drone/Versions/drone-v003.vcv")) &&
                APP->history->isSaved(),
            "Clean copy stays clean and uses adjacent Versions");
    VersionTree tree;
    scanVersions(tree, copyPath);
    require(tree.entries.at("drone-v002").path == APP->patch->path &&
                tree.entries.at("drone").path == source,
            "Browser finds project and original from Versions");
    n.location = Project;
    require(saves().saveTargets(path("drone7.vcv")).version ==
                path("drone/drone7-v001.vcv"),
            "Loose numbered file finds existing project");
    require(saves().saveTargets(path("drone/bass.vcv")).version ==
                path("drone/bass/bass-v001.vcv"),
            "Unrelated patch starts its own project");
    auto nested = path("drone/Versions/drone-v003.vcv");
    require(!system::exists(path("Versions/drone-v003.vcv")),
            "Project-local Versions must stay inside the project");
    for (auto& start : {source, copyPath, APP->patch->path, nested}) {
      VersionTree history;
      scanVersions(history, start);
      require(history.entries.at("drone").path == source &&
                  history.entries.at("drone-v001").path == copyPath &&
                  history.entries.at("drone-v002").path == APP->patch->path &&
                  history.entries.at("drone-v003").path == nested,
              ("Missing previous saves when browsing " + start).c_str());
    }
    // Exercise every source and destination with the highest number in a
    // different directory. Planning must never touch a file.
    std::ofstream(path("drone-v009.vcv")) << "loose";
    for (auto from :
         {"drone.vcv", "drone/drone-v002.vcv", "Versions/drone-v001.vcv",
          "drone/Versions/drone-v003.vcv"}) {
      for (int location : {Project, Versions, Alongside}) {
        n.location = location;
        auto dest =
            location == Project ? path("drone")
            : location == Versions
                ? path(std::string(from).find("drone/") == 0 ? "drone/Versions"
                                                             : "Versions")
                : system::getDirectory(path(from));
        auto planned = saves().saveTargets(path(from));
        auto expected = system::join(dest, "drone-v010.vcv");
        require(planned.version == expected && !system::exists(expected),
                ("Planning from " + path(from) + " expected " + expected +
                 ", got " + planned.version)
                    .c_str());
      }
    }
    n.location = Project;
    {
      auto before = APP->patch->path;
      DEFER({
        APP->patch->path = before;
        n.location = Project;
      });
      auto contents = [](const std::string& file) {
        std::ifstream input(file);
        std::string text;
        input >> text;
        return text;
      };
      auto fails = [&](std::function<void()> action, const char* reason) {
        bool failed = false;
        try {
          action();
        } catch (const std::exception&) {
          failed = true;
        }
        require(failed, reason);
      };
      auto home = path("tune");
      system::createDirectory(home);
      auto original = path("tune/tune.vcv");
      std::ofstream(original) << "original";
      APP->patch->path = original;
      n.location = Alongside;
      saves().writePatch(false, false);
      require(APP->patch->path == path("tune/tune-v001.vcv") &&
                  system::getEntries(home).size() == 2,
              "Same folder creates no directory");
      n.location = Versions;
      saves().writePatch(false, false);
      saves().writePatch(false, false);
      require(APP->patch->path == path("tune/Versions/tune-v003.vcv") &&
                  !system::exists(path("tune/Versions/Versions")) &&
                  !system::exists(path("Versions/tune-v002.vcv")),
              "Versions stays local and flat");
      n.location = Project;
      saves().writePatch(false, false);
      require(APP->patch->path == path("tune/tune-v004.vcv") &&
                  !system::exists(path("tune/tune")) &&
                  contents(original) == "original",
              "Returning to Project preserves the original and uses the "
              "existing folder");
      APP->patch->path = original;
      auto occupied = path("tune/Versions/tune-fox.vcv");
      std::ofstream(occupied) << "taken";
      fails([&] { saves().writePatch(true, false, "Fox"); },
            "Duplicate named branch across locations");
      require(contents(occupied) == "taken" && APP->patch->path == original,
              "Branch collision preserved file and active patch");
      auto blocked = path("blocked");
      system::createDirectory(blocked);
      APP->patch->path = path("blocked/main.vcv");
      std::ofstream(APP->patch->path) << "main";
      std::ofstream(path("blocked/Versions")) << "keep";
      n.location = Versions;
      fails([&] { saves().writePatch(false, false); },
            "File blocking Versions should stop save");
      require(contents(path("blocked/Versions")) == "keep" &&
                  system::getEntries(blocked).size() == 2,
              "No fallback writes when Versions is blocked");
      auto late = path("blocked/late.vcv");
      fails(
          [&] {
            saveNewFile(late, [&](const std::string& temp) {
              std::ofstream(temp) << "mine";
              std::ofstream(late) << "theirs";
            });
          },
          "Late collision must fail");
      require(
          contents(late) == "theirs" && system::getEntries(blocked).size() == 3,
          "Late collision preserved bytes and cleaned temporary archive");
      auto failed = path("blocked/failed.vcv");
      fails(
          [&] {
            saveNewFile(failed, [](const std::string& temp) {
              std::ofstream(temp) << "partial";
              throw std::runtime_error("simulated archive failure");
            });
          },
          "Archive error must propagate");
      require(
          !system::exists(failed) && system::getEntries(blocked).size() == 3,
          "Failed save leaves no partial archive");
    }
    auto checkFolder = [&](const char* sourceName, const char* expected) {
      auto result = VersionFolders(path(sourceName), Project).destination;
      require(result == path(expected),
              ("From " + std::string(sourceName) + " expected " +
               path(expected) + ", got " + result)
                  .c_str());
    };
    system::createDirectories(path("renamed"));
    std::ofstream(path("renamed/take1.vcv")) << "one";
    std::ofstream(path("renamed/take2.wav")) << "sample";
    checkFolder("renamed/take1.vcv", "renamed/take1");
    std::ofstream(path("renamed/take2-blue.vcv")) << "two";
    checkFolder("renamed/take1.vcv", "renamed");
    checkFolder("renamed/take2-blue.vcv", "renamed");
    system::createDirectory(path("renamed/Versions"));
    std::ofstream(path("renamed/Versions/take3.vcv")) << "three";
    checkFolder("renamed/Versions/take3.vcv", "renamed");
    require(!system::exists(path("renamed/take3")), "No nested project after a rename");
    checkFolder("renamed/taken.vcv", "renamed/taken");
    checkFolder("take1/take2.vcv", "take1");
    checkFolder("take/take-blue.vcv", "take");
    require(saves().saveTargets(path("take/take-blue.vcv"), "red").branch ==
                path("take/take-red.vcv"),
            "Folder name alone establishes an unnumbered branch parent");
    checkFolder("Versions/drone-v003.vcv", "drone");
    auto legacy = path("renamed/.computerscare-patch-folder.json");
    std::ofstream(legacy)
        << R"({"computerscarePatchFolder":1,"initialFile":"bass.vcv"})";
    checkFolder("renamed/bass.vcv", "renamed/bass");
    require(system::exists(legacy), "Old metadata is left untouched");
    for (int width = 1; width <= 4; ++width) {
      n.digits = width;
      ui::Menu menu;
      appendVersionPreferences(&menu);
      for (auto* row : menu.children) row->step();
      auto suffix = std::string(width - 1, '0') + "1";
      bool found = false;
      for (auto* child : menu.children) {
        auto* item = dynamic_cast<ui::MenuItem*>(child);
        if (!item || item->text != "Version separator") continue;
        found = true;
        require(item->rightText.find("take-v" + suffix) != std::string::npos,
                "Parent menu reflects current number format");
        std::unique_ptr<ui::Menu> choices(item->createChildMenu());
        for (auto* row : choices->children) row->step();
        size_t i = 0;
        for (auto* row : choices->children)
          if (auto* choice = dynamic_cast<ui::MenuItem*>(row)) {
            auto example = "take" + separators().at(i++) + suffix;
            require(choice->rightText.find(example) != std::string::npos,
                    ("Missing separator preview " + example).c_str());
          }
        require(i == separators().size(), "Every separator has a preview");
      }
      require(found, "Missing version separator menu");
    }
    n.digits = 3;
    auto editor = [&]() {
      auto* e = dynamic_cast<BranchEditor*>(scene->children.back());
      require(e, "Expected branch editor overlay");
      return e;
    };
    auto closeEditor = [&](BranchEditor* e) {
      scene->removeChild(e);
      delete e;
    };
    showBranchEditor(true);
    auto* words = editor();
    words->field->setText("bad/name");
    words->submit();
    require(!words->requestedDelete && !n.useCustom,
            "Invalid words leave settings untouched");
    words->field->setText("birch\ncedar\nmaple\nBirch");
    words->step();
    render(words->panel, "09-words.png");
    words->submit();
    require(n.useCustom && n.custom.size() == 3,
            "Vocabulary editor deduplicates words");
    closeEditor(words);
    n.prompt = true;
    auto* config = ::settingsToJson();
    n = Options{};
    ::settingsFromJson(config);
    json_decref(config);
    require(n.prompt && n.useCustom && n.custom.size() == 3 && n.digits == 3 &&
                n.separator == "-v",
            "Version preferences survive reload");
    saves().savePatch(true);
    auto* named = editor();
    named->field->setText("dub");
    named->step();
    render(named->panel, "08-named.png");
    named->submit();
    require(APP->patch->path == path("drone/drone-v002-dub.vcv"),
            "Named save opens previewed branch");
    require(badge()->title == "Branch saved", "Confirm named save");
    render(badge(), "11-branch.png");
    double expires = badge()->expires;
    closeEditor(named);
    showBranchEditor(false);
    auto* collision = editor();
    collision->field->setText("Dub");
    collision->submit();
    require(!collision->requestedDelete &&
                collision->message->text.find("exists") != std::string::npos,
            "Reject occupied name ignoring case");
    require(badge()->expires == expires,
            "Rejected name must not post a success");
    closeEditor(collision);
    std::puts(
        "Copies, folder switching, browser discovery, custom words and "
        "named branch dialogs passed");
  }
  json_object_set_new(root, "minimalToolbar", json_true());
  ::settingsFromJson(root);
  toolbar->step();
  require(toolbar->box.size.x == 124, "Compact public toolbar");
  render(toolbar, "03-compact.png");
  std::string base = asset::user("test" + std::to_string(random::u32()) + "a");
  APP->patch->path = base + ".vcv";
  event::HoverKey mapped;
  mapped.key = GLFW_KEY_Q;
  mapped.keyName = "a";
  mapped.mods = RACK_MOD_CTRL;
  require(cssettings::matchesLetter(mapped, GLFW_KEY_A, RACK_MOD_CTRL) &&
              !cssettings::matchesLetter(mapped, GLFW_KEY_Q, RACK_MOD_CTRL),
          "Shortcut follows the printed letter on AZERTY");
  mapped.keyName = "й";
  require(cssettings::matchesLetter(mapped, GLFW_KEY_Q, RACK_MOD_CTRL),
          "Non-Latin shortcut falls back to the physical key");
  mapped.mods |= GLFW_MOD_SHIFT;
  require(!cssettings::matchesLetter(mapped, GLFW_KEY_Q, RACK_MOD_CTRL),
          "Extra modifiers must not trigger a shortcut");
  auto key = [&](int k, int action = GLFW_PRESS,
                 int mods = RACK_MOD_CTRL | GLFW_MOD_ALT) {
    widget::EventContext context;
    event::HoverKey e;
    e.context = &context;
    e.pos = Vec(20, 150);
    e.key = k;
    e.action = action;
    e.mods = mods;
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
  {
    using namespace cssettings;
    auto previous = APP->patch->path;
    DEFER({ APP->patch->path = previous; });
    auto current = base + "copy.vcv";
    APP->patch->path = current;
    auto next = [&] { return saves().saveTargets(current).version; };
    auto target = next();
    key(GLFW_KEY_N);
    auto* dialog = dynamic_cast<BranchEditor*>(scene->children.back());
    require(dialog && !dialog->vocabulary,
            "Named shortcut opens branch editor");
    key(GLFW_KEY_P);
    require(!system::exists(target), "Save Copy blocked under branch editor");
    scene->removeChild(dialog);
    delete dialog;
    key(GLFW_KEY_P);
    require(system::exists(target) && APP->patch->path == current,
            "Save Copy shortcut writes a copy without changing active file");
    toolbar->step();
    bool foundCopyButton = false;
    for (auto* w : toolbar->children)
      if (auto* b = dynamic_cast<ui::Button*>(w))
        if (b->text == "Save Copy") {
          require(!b->visible, "Compact toolbar hides Save Copy");
          foundCopyButton = true;
          prefs.minimal = false;
          toolbar->step();
          require(b->visible, "Expanded toolbar shows Save Copy");
          target = next();
          b->onAction(click);
          require(system::exists(target) && APP->patch->path == current,
                  "Toolbar button saves a copy");
        }
    require(foundCopyButton, "Missing Save Copy button");
    auto* remap = ::settingsToJson();
    json_object_set_new(remap, "snapshotKey", json_integer(GLFW_KEY_K));
    json_object_set_new(remap, "browseKey", json_integer(GLFW_KEY_K));
    ::settingsFromJson(remap);
    json_decref(remap);
    require(
        prefs.keys[SaveCopy] == GLFW_KEY_K && prefs.keys[Browse] != GLFW_KEY_K,
        "Duplicate binding repaired on load");
    target = next();
    key(GLFW_KEY_P);
    require(!system::exists(target), "Previous shortcut no longer active");
    key(GLFW_KEY_K);
    require(system::exists(target), "Remapped Save Copy works");
    require(badge()->title == "Copy saved",
            "Remapped shortcut confirms Save Copy");
    auto* savedKeys = ::settingsToJson();
    require(json_integer_value(json_object_get(savedKeys, "snapshotKey")) ==
                GLFW_KEY_K,
            "Save Copy binding serialized");
    json_decref(savedKeys);
    ::settingsFromJson(root);
    auto item = [](ui::Menu* menu, const std::string& name) {
      for (auto* w : menu->children)
        if (auto* row = dynamic_cast<ui::MenuItem*>(w))
          if (row->text == name) {
            row->step();
            return row;
          }
      throw std::runtime_error("Missing shortcut menu item: " + name);
    };
    ui::Menu main;
    appendPreferences(&main);
    auto shortcuts = [&] {
      return std::unique_ptr<ui::Menu>(
          item(&main, "Keyboard shortcuts")->createChildMenu());
    };
    auto choices = shortcuts();
    std::unique_ptr<ui::Menu> modifiers(
        item(choices.get(), "Modifier keys")->createChildMenu());
    auto* blocked = item(modifiers.get(), modifierChoices[1].label);
    require(blocked->disabled &&
                blocked->rightText.find("Save as") != std::string::npos,
            "Primary+Shift must explain the conflict with Rack Save As");
    auto* invalid = ::settingsToJson();
    for (auto* name : {"primary-shift", "unsupported"}) {
      json_object_set_new(invalid, "shortcutModifiers", json_string(name));
      ::settingsFromJson(invalid);
      require(prefs.modifiers.mask == modifierChoices[0].mask,
              "Unavailable preset falls back safely");
    }
    json_decref(invalid);
    // Move version off S, then exercise every preset and exact modifier mask.
    std::unique_ptr<ui::Menu> letters(
        item(choices.get(), "Save version")->createChildMenu());
    item(letters.get(), shortcutName(prefs.modifiers, GLFW_KEY_T))
        ->onAction(click);
    for (auto choice : modifierChoices) {
      choices = shortcuts();
      modifiers.reset(item(choices.get(), "Modifier keys")->createChildMenu());
      auto* row = item(modifiers.get(), choice.label);
      require(!row->disabled, "Modifier should be available after remapping S");
      row->onAction(click);
      auto* persisted = ::settingsToJson();
      prefs.modifiers = modifierChoices[0];
      ::settingsFromJson(persisted);
      json_decref(persisted);
      require(prefs.modifiers.mask == choice.mask,
              "Modifier choice lost on reload");
      for (int letter : prefs.keys) {
        mapped.keyName.clear();
        mapped.key = letter;
        for (int mask = 0; mask < 16; mask++) {
          mapped.mods = mask;
          require(matchesLetter(mapped, letter, choice.mask) ==
                      (mask == choice.mask),
                  "Shortcut modifier mask must match exactly");
        }
      }
      if (choice.mask == (RACK_MOD_CTRL | GLFW_MOD_SHIFT)) {
        choices = shortcuts();
        letters.reset(item(choices.get(), "Save version")->createChildMenu());
        for (char letter : std::string("ADOSZ"))
          require(item(letters.get(), shortcutName(choice, letter))->disabled,
                  "Reserved Rack shortcut must be disabled");
      }
    }
    prefs.modifiers = modifierChoices[2];
    target = next();
    key(GLFW_KEY_P);
    require(!system::exists(target), "Old modifier combination still active");
    key(GLFW_KEY_P, GLFW_PRESS, prefs.modifiers.mask);
    require(system::exists(target), "Alt+Shift Save Copy did not fire");
    key(prefs.keys[SaveBranch], GLFW_PRESS, prefs.modifiers.mask);
    require(APP->patch->path != current && system::exists(APP->patch->path),
            "Shift-based branch shortcut should save without prompting");
    item(choices.get(), "Restore defaults")->onAction(click);
    require(prefs.keys == defaultKeys &&
                prefs.modifiers.mask == modifierChoices[0].mask,
            "Restore defaults resets both modifiers and letters");
    ::settingsFromJson(root);
    std::puts(
        "Shortcut presets, exact masks, Rack conflicts, persistence and Shift "
        "branch passed");
  }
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
  require(browser->currentPath == APP->patch->path,
          "Header keeps the open patch path when selection moves");
  scene->box.size = Vec(1600, 1080);
  browser->step();
  require(browser->panel->box.size == Vec(1440, 980),
          "Browser expands on large displays");
  auto clickHeader = [&](cssettings::VersionBrowser::Heading* heading) {
    widget::EventContext ctx;
    event::Button press;
    press.context = &ctx;
    press.button = GLFW_MOUSE_BUTTON_LEFT;
    press.action = GLFW_PRESS;
    press.pos = heading->box.getCenter();
    browser->panel->onButton(press);
    browser->step();
    require(ctx.target == heading, "Header receives the panel click");
  };
  auto natural = browser->rows;
  auto* selection = browser->selected;
  clickHeader(browser->createdHeading);
  require(browser->rows[1]->stem == "patchx4" && browser->selected == selection,
          "Created sorts siblings newest first and preserves selection");
  render(browser->panel, "06-versions.png");
  clickHeader(browser->createdHeading);
  require(browser->rows[1]->stem == "patchx1",
          "Created reverses on second click");
  clickHeader(browser->patchHeading);
  require(browser->rows == natural, "Patch restores natural tree order");
  navigate(GLFW_KEY_LEFT);
  navigate(GLFW_KEY_LEFT);
  require(browser->rows.size() == 8, "Collapse");
  navigate(GLFW_KEY_RIGHT);
  event::DragDrop tabClick;
  tabClick.origin = browser->recentTab;
  tabClick.button = GLFW_MOUSE_BUTTON_LEFT;
  browser->recentTab->onDragDrop(tabClick);
  browser->step();
  require(
      browser->rows.size() == 15 && browser->rows.front()->stem == "patchx4",
      "Recent order");
  clickHeader(browser->modifiedHeading);
  require(browser->rows.front()->stem == "patchx",
          "Recent reverses its default sort");
  clickHeader(browser->modifiedHeading);
  require(browser->rows.front()->stem == "patchx4",
          "Modified toggles back to newest");
  render(browser->panel, "07-recent.png");
  scene->box.size = Vec(540, 460);
  browser->step();
  require(
      browser->panel->box.size.x < scene->box.size.x &&
          browser->searchZoom->box.pos.x > browser->recentTab->box.getRight() &&
          browser->open->box.getRight() < browser->cancel->box.pos.x,
      "Compact version browser controls stay separate");
  auto selectedRow =
      std::find(browser->rows.begin(), browser->rows.end(), browser->selected) -
      browser->rows.begin();
  auto selectedY = selectedRow * browser->rowHeight - browser->scroll->offset.y;
  require(selectedY >= 0 &&
              selectedY + browser->rowHeight <= browser->scroll->box.size.y,
          "Resizing keeps the selected patch visible");
  render(browser->panel, "15-narrow-browser.png");
  scene->box.size = Vec(1000, 700);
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
    require(standalone.root->path == custom,
            "No inferred parent for standalone hyphenated names");
    std::ofstream(parent) << "{}";
    cssettings::VersionTree related;
    cssettings::scanVersions(related, custom);
    require(related.root->path == parent && related.list(true, "").size() == 3,
            "Custom branches resolve with an unnumbered parent or missing "
            "numbered parent");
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
  auto* rootRow = browser->rows.front();
  event::Button toggle;
  widget::EventContext toggleContext;
  toggle.context = &toggleContext;
  toggle.button = GLFW_MOUSE_BUTTON_LEFT;
  toggle.action = GLFW_PRESS;
  toggle.pos = Vec(browser->indent(rootRow) + 8, 17);
  browser->list->onButton(toggle);
  browser->step();
  require(!rootRow->expanded && browser->rows.size() == 1,
          "Minus folds branch");
  browser->list->onButton(toggle);
  browser->step();
  require(rootRow->expanded && browser->rows.size() > 1, "Plus opens branch");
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
  cssettings::confirmSave(false, false);
  auto* b = badge();
  require(b && b->box.pos.x == 8 && b->box.pos.y > bar->box.getBottom(),
          "Confirmation at upper left under menu bar");
  require(b->wink == 0 && b->eyeClosure(.2) == 1 && b->eyeClosure(.35) == 0,
          "Single quick wink starts and ends with eyes open");
  render(b, "12-version.png");
  b->setAge(.2);
  render(b, "13-wink.png");
  b->setAge(.35);
  require(b->wink == 0 && b->smirk > 0, "Smile lingers after the wink");
  b->setAge(.5);
  require(b->smirk == 0, "Smile settles before fading");
  widget::Widget strip;
  strip.box.size = Vec(178, 36 * 38);
  for (int i = 0; i < 38; i++) {
    auto* frame = new cssettings::SaveBadge;
    frame->title = b->title;
    frame->setAge(i * .04);
    frame->box.pos.y = i * 36;
    strip.addChild(frame);
  }
  render(&strip, "14-save-animation.png");

  cssettings::confirmSave(false, true);
  require(b->wink == 0, "Next save restarts the wink");
  widget::EventContext context;
  event::Button event;
  event.context = &context;
  b->onButton(event);
  require(!context.target, "Badge must pass clicks through");
  b->expires = 0;
  b->step();
  require(b->requestedDelete, "Expired badge dismissed");
  scene->removeChild(b);
  delete b;
  cssettings::prefs.confirmations = false;
  auto* disabled = ::settingsToJson();
  cssettings::prefs.confirmations = true;
  ::settingsFromJson(disabled);
  json_decref(disabled);
  cssettings::saves().writePatch(false, true);
  require(!badge(), "Opt-out persists and suppresses save confirmations");
  cssettings::prefs.confirmations = true;
  std::puts(
      "Vatch Persions opt-in, logo menu, toolbar, version saves and shortcut checks "
      "passed");
}
