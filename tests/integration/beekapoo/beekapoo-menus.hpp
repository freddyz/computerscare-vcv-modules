#pragma once

inline beekapoo::BeekapooRackHooks* findBeekRackHooks() {
  for (auto* child : APP->scene->children)
    if (auto* hooks = dynamic_cast<beekapoo::BeekapooRackHooks*>(child))
      return hooks;
  return nullptr;
}

template <class Require>
void testBeekMenuStartup(Require require) {
#ifdef ARCH_MAC
  require(APP->engine->getModuleIds().empty(),
          "Menu startup test must begin with an empty patch");
  if (auto* hooks = findBeekRackHooks()) {
    APP->scene->removeChild(hooks);
    delete hooks;
  }
  auto* context = APP;
  contextSet(nullptr);
  for (int i = 0; i < 4; ++i) installBeekapooRackHooks();
  contextSet(context);
  // Reproduce plugin init before Rack creates its Context. Only native UI
  // events may complete installation: no module widget or manual retry.
  for (int i = 0; i < 100 && !findBeekRackHooks(); ++i) {
    previewPollEvents();
    system::sleep(.005);
  }
  require(findBeekRackHooks(),
          "An empty patch must get selection support after UI startup");
  for (int i = 0; i < 4; ++i) installBeekapooRackHooks();
  int count = 0;
  for (auto* child : APP->scene->children)
    count += dynamic_cast<beekapoo::BeekapooRackHooks*>(child) != nullptr;
  require(count == 1, "Deferred and repeated installation must not add hooks twice");
  std::puts("Beek selection menu: deferred startup without any module passed");
#endif
}

template <class Require>
void testBeekEditMenu(const std::string& screenshot, float scale,
                     bool selectedGroup, Require require, bool available = true) {
  ui::Button* edit = nullptr;
  std::function<void(widget::Widget*)> findEdit = [&](widget::Widget* root) {
    if (auto* button = dynamic_cast<ui::Button*>(root))
      if (button->text == string::translate("MenuBar.edit")) edit = button;
    for (auto* child : root->children) findEdit(child);
  };
  findEdit(APP->scene->menuBar);
  require(edit, "Rack's native Edit button must exist");
  widget::Widget::ActionEvent action;
  edit->onAction(action);
  ui::MenuOverlay* overlay = nullptr;
  ui::Menu* menu = nullptr;
  for (auto* child : APP->scene->children)
    if (auto* candidate = dynamic_cast<ui::MenuOverlay*>(child)) {
      overlay = candidate;
      for (auto* content : candidate->children)
        if (auto* m = dynamic_cast<ui::Menu*>(content)) menu = m;
    }
  require(menu && overlay, "Edit must open Rack's actual menu");
  auto* hooks = findBeekRackHooks();
  require(hooks, "Selection support must already be installed");
  hooks->step();
  // Visiting another menu must not append Create twice or wrap actions again.
  ui::Menu unrelated;
  unrelated.addChild(createMenuItem("Other action", "", [] {}));
  hooks->wrapMenus(&unrelated);
  hooks->step();
  int creates = 0, removes = 0, duplicates = 0, disconnects = 0;
  for (auto* child : menu->children) {
    if (auto* item = dynamic_cast<beekapoo::CreateBeekapooMenuItem*>(child)) {
      ++creates;
      require(!item->disabled, "Eligible selection must enable Create Beekapoo");
    }
    removes += dynamic_cast<beekapoo::GroupDeleteMenuItem*>(child) != nullptr;
    duplicates += dynamic_cast<beekapoo::GroupDuplicateMenuItem*>(child) != nullptr;
    disconnects += dynamic_cast<beekapoo::GroupDisconnectMenuItem*>(child) != nullptr;
  }
  require(creates == int(available && APP->scene->rack->getSelected().size() >= 2),
          "Edit must match Beekapoo browser availability");
  require(removes == int(selectedGroup) && duplicates == 2 * int(selectedGroup) &&
              disconnects == int(selectedGroup),
          "Edit must preserve Beek contents for native delete, duplicate and disconnect");
  if (!screenshot.empty()) {
    menu->step();
    auto position = menu->box.pos;
    overlay->removeChild(menu);
    menu->box.pos = Vec();
    capture(menu, screenshot, scale, false);
    menu->box.pos = position;
    overlay->addChild(menu);
  }
  APP->scene->removeChild(overlay);
  delete overlay;
}

template <class Add, class Require>
void testBeekContextMenu(const std::string& output, float scale, Add add,
                         Require require, plugin::Model* gain) {
  auto* rack = APP->scene->rack;
  auto* member = add(gain, Vec());
  auto* owner = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(300, 0)));
  auto* outside = add(gain, Vec(600, 0));
  rack->select(member, true);
  owner->collapse();
  auto* scene = APP->scene;
  scene->box.size = Vec(1100, 750);
  auto* plugin = owner->model->plugin;
  auto name = owner->model->name;
  auto brand = plugin->brand;
  owner->model->name = "Beekapoo";
  plugin->brand = "computerscare";
  DEFER({
    owner->model->name = name;
    plugin->brand = brand;
  });
  using MenuAction = std::pair<std::string, std::string>;
  std::vector<MenuAction> native;
  outside->createContextMenu();
  auto* nativeOverlay = scene->children.back();
  for (auto* row : nativeOverlay->children.front()->children)
    if (auto* item = dynamic_cast<ui::MenuItem*>(row))
      native.emplace_back(item->text, item->rightText);
  scene->removeChild(nativeOverlay);
  delete nativeOverlay;
  require(!native.empty(), "The regular module must supply native actions");
  auto checkHints = [&](ui::Menu* menu, bool enabled) {
    std::string section;
    int matched = 0;
    for (auto* row : menu->children) {
      if (auto* label = dynamic_cast<ui::MenuLabel*>(row)) section = label->text;
      auto* item = dynamic_cast<ui::MenuItem*>(row);
      if (!item) continue;
      std::string hint;
      if (item->text == "Edit Subpatch") hint = "[E]";
      else if (item->text == "Quick Save Subpatch") hint = "[⇧S]";
      else if (item->text.find("Arrange/Rename") == 0) {
        require(section == "Controls", "Arrange/Rename belongs under Controls");
        hint = "[A]";
      } else continue;
      require(item->rightText == (enabled ? hint : ""), "Menu shortcuts follow preferences");
      ++matched;
    }
    require(matched == 3, "Both menus include Edit, Quick Save and Arrange");
  };
  auto& shortcutsDisabled = beekapoo::preferences().disablePanelShortcuts;
  bool previous = shortcutsDisabled;
  DEFER({ shortcutsDisabled = previous; });
  for (bool disabled : {true, false}) {
    shortcutsDisabled = disabled;
    owner->growButton->action();
    auto* overlay = scene->children.back();
    auto* menu = dynamic_cast<ui::Menu*>(overlay->children.front());
    require(menu, "Three-dot menu opens");
    checkHints(menu, !disabled);
    scene->removeChild(overlay);
    delete overlay;
  }
  for (bool selected : {false, true}) {
    rack->deselectAll();
    if (selected) rack->select(outside, true);
    owner->createContextMenu();
    auto* overlay = scene->children.back();
    auto* menu = dynamic_cast<ui::Menu*>(overlay->children.front());
    require(menu, "Rack must open the actual module context menu");
    checkHints(menu, true);
    auto heading = menu->children.begin();
    auto* title = dynamic_cast<ui::MenuLabel*>(*heading++);
    auto* byline = dynamic_cast<ui::MenuLabel*>(*heading);
    require(title && title->text == owner->model->name &&
                byline && byline->text == plugin->brand,
            "Beekapoo must keep Rack's module name and brand first");
    std::vector<std::string> actions;
    std::vector<MenuAction> rows;
    ui::MenuItem* ranges = nullptr;
    ui::MenuItem* theme = nullptr;
    for (auto* row : menu->children)
      if (auto* item = dynamic_cast<ui::MenuItem*>(row)) {
        actions.push_back(item->text);
        rows.emplace_back(item->text, item->rightText);
        if (item->text == "Random ranges") ranges = item;
        if (item->text == "Theme") theme = item;
      }
    const std::vector<std::string> subpatch = {
        "Edit Subpatch", "Rename…", "Load Subpatch…", "Quick Save Subpatch", "Save Subpatch...", "Eject Subpatch"};
    require(rows.size() >= native.size() + subpatch.size() &&
                std::equal(native.begin(), native.end(), rows.begin()),
            "Beekapoo must keep the native actions and shortcuts in Rack order");
    require(std::equal(subpatch.begin(), subpatch.end(), actions.begin() + native.size()),
            "Subpatch actions must follow the native actions in order");
    require(std::count(actions.begin(), actions.end(), "Add selected modules") == int(selected),
            "Add selected must appear only with an eligible selection");
    require(ranges, "Random ranges must be a submenu");
    std::unique_ptr<ui::Menu> rangeMenu(ranges->createChildMenu());
    require(rangeMenu && rangeMenu->children.size() == 4,
            "Random ranges must contain all four sliders");
    if (selected) {
      for (auto* row : rangeMenu->children) {
        auto* slider = dynamic_cast<ui::Slider*>(row);
        require(slider && slider->box.size.y == BND_WIDGET_HEIGHT,
                "Random range sliders use Rack's standard menu height");
        auto* quantity = static_cast<engine::ParamQuantity*>(slider->quantity);
        quantity->setImmediateValue(.98765f);
        std::string text = quantity->getString();
        auto* vg = APP->window->vg;
        nvgSave(vg);
        float labelWidth = bndLabelWidth(vg, -1, text.c_str());
        nvgRestore(vg);
        require(slider->box.size.x >= labelWidth,
                "The complete label and percentage fit on one line");
      }
      overlay->addChild(rangeMenu.get());
      rangeMenu->step();
      overlay->removeChild(rangeMenu.get());
      rangeMenu->box.pos = Vec();
      capture(rangeMenu.get(), output + "/random-ranges-menu.png", scale, false);
    }
    require(theme, "Theme must be a submenu");
    auto* submenu = theme->createChildMenu();
    require(submenu, "Theme must contain both scopes");
    std::vector<std::string> themeRows;
    for (auto* row : submenu->children) {
      if (auto* label = dynamic_cast<ui::MenuLabel*>(row))
        themeRows.push_back(label->text);
      else if (auto* item = dynamic_cast<ui::MenuItem*>(row)) {
        themeRows.push_back(item->text);
        std::unique_ptr<ui::Menu> nested(item->createChildMenu());
        require(!nested, "Every theme choice must be directly selectable");
      }
    }
    require(themeRows == std::vector<std::string>{
                "This module", "Default", "Light", "Dark",
                "All Beekapoos", "Default (Rack)", "Light", "Dark"},
            "Theme must show both sets of choices together");
    if (selected) {
      overlay->addChild(submenu);
      menu->step();
      submenu->step();
      overlay->removeChild(menu);
      overlay->removeChild(submenu);
      widget::Widget preview;
      menu->box.pos = Vec(0, 0);
      float submenuY = std::min(theme->box.pos.y, menu->box.size.y - submenu->box.size.y);
      submenu->box.pos = Vec(menu->box.size.x + 8, submenuY);
      preview.box.size = Vec(submenu->box.getRight(), menu->box.size.y);
      preview.addChild(menu);
      preview.addChild(submenu);
      capture(&preview, output + "/beek-theme-menu.png", scale, false);
    } else {
      delete submenu;
    }
    scene->removeChild(overlay);
    delete overlay;
  }
}
