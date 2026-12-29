#pragma once
// Print captures use real widgets and menus; no actions are invoked.
inline void renderContextMenus(plugin::Plugin& plugin, const std::string& output,
                               float scale) {
  settings::preferDarkPanels = false;
  auto previous = *bndGetTheme();
  auto light = previous;
  light.backgroundColor = nvgRGB(255, 255, 255);
  for (auto* t : {&light.menuTheme, &light.menuItemTheme, &light.regularTheme,
                 &light.sliderTheme, &light.optionTheme, &light.textFieldTheme}) {
    t->innerColor = nvgRGB(248, 248, 248);
    t->innerSelectedColor = nvgRGB(223, 223, 223);
    t->outlineColor = nvgRGB(125, 125, 125);
    t->itemColor = nvgRGB(35, 35, 35);
    t->textColor = nvgRGB(65, 65, 65);
    t->textSelectedColor = nvgRGB(20, 20, 20);
    t->shadeTop = t->shadeDown = 0;
  }
  light.menuItemTheme.textColor = nvgRGB(22, 22, 22);
  light.sliderTheme.itemColor = nvgRGB(205, 205, 205);
  bndSetTheme(light);
  DEFER({ bndSetTheme(previous); });
  std::vector<plugin::Model*> models = {
      modelComputerscareKnolyPobs, modelComputerscareVolyPector,
      modelComputerscareBolyPuttons, modelComputerscareDebug,
      modelComputerscareOhPeas, modelComputerscarePatchSequencer,
      modelComputerscareLaundrySoup, modelComputerscareILoveCookies,
      modelComputerscareRolyPouter, modelComputerscareTolyPools,
      modelComputerscareTolyPoolsV2, modelComputerscareSolyPequencer,
      modelComputerscareFolyPace, modelComputerscareBlank,
      modelComputerscareBlankExpander, modelComputerscareStolyFickPigure,
      modelComputerscareGolyPenerator, modelComputerscareMolyPatrix,
      modelComputerscareHorseADoodleDoo, modelComputerscarePortaloof,
      modelComputerscareSlolyPit, modelComputerscareBlunch,
      modelComputerscareMelyPorge, modelComputerscarePhlooper, modelComputerscareBeekapoo};
  auto* manifest = json_load_file((plugin.path + "/plugin.json").c_str(), 0, nullptr);
  if (!manifest) throw std::runtime_error("Missing plugin manifest");
  DEFER({ json_decref(manifest); });
  plugin.brand = "computerscare";
  auto* records = json_array();
  DEFER({ json_decref(records); });
  auto renderMenu = [&](ui::Menu* menu, const std::string& name) {
    // Menu::step needs a parent; leave ample room to prevent viewport clipping.
    widget::Widget sheet;
    sheet.box.size = Vec(4096, 8192);
    sheet.addChild(menu);
    menu->step();
    auto size = menu->box.size;
    menu->box.pos = Vec(2, 2);
    sheet.box.size = size.plus(Vec(4, 4));
    capture(&sheet, output + "/" + name + ".png", scale, false);
    sheet.removeChild(menu);
    return size;
  };
  std::set<std::string> captured;
  const char* selected = std::getenv("CONTEXT_MENU_MODULES");
  std::string selection = selected ? "," + std::string(selected) + "," : "";
  for (auto* model : models) {
    if (!selection.empty() && selection.find("," + model->slug + ",") == std::string::npos) continue;
    json_t* metadata = nullptr;
    size_t index; json_t* item;
    json_array_foreach(json_object_get(manifest, "modules"), index, item)
      if (model->slug == json_string_value(json_object_get(item, "slug"))) metadata = item;
    if (!metadata || !captured.insert(model->slug).second)
      throw std::runtime_error("Missing or duplicate menu model: " + model->slug);
    model->plugin = &plugin;
    model->name = json_string_value(json_object_get(metadata, "name"));
    auto* module = model->createModule();
    APP->engine->addModule(module);
    std::unique_ptr<app::ModuleWidget> face(model->createModuleWidget(module));
    face->step();
    capture(face.get(), output + "/" + model->slug + "-panel.png", scale);
    if (captured.size() == 1) {
      face->createContextMenu();
      auto* overlay = APP->scene->children.back();
      ui::Menu* common = nullptr;
      for (auto* child : overlay->children)
        if (auto* m = dynamic_cast<ui::Menu*>(child)) common = m;
      if (!common) throw std::runtime_error("Rack context menu missing");
      while (common->children.size() > 12) {
        auto* child = common->children.back();common->removeChild(child);delete child;
      }
      for (int i=0;i<2;++i) {auto* child=common->children.front();common->removeChild(child);delete child;}
      overlay->removeChild(common);
      renderMenu(common,"rack-common");delete common;
      APP->scene->removeChild(overlay);delete overlay;
    }
    std::unique_ptr<ui::Menu> menu(new ui::Menu);
    face->appendContextMenu(menu.get());
    while (!menu->children.empty() && dynamic_cast<ui::MenuSeparator*>(menu->children.front())) {
      auto* child=menu->children.front();menu->removeChild(child);delete child;
    }
    if(menu->children.empty())menu->addChild(createMenuLabel("No additional options"));
    auto size = renderMenu(menu.get(), model->slug + "-menu");
    auto* row = json_pack("{s:s,s:s,s:b,s:f,s:f,s:f,s:f}",
        "slug",model->slug.c_str(),"name",model->name.c_str(),
        "hidden",json_is_true(json_object_get(metadata,"hidden")),
        "menuWidth",double(size.x+4),"menuHeight",double(size.y+4),
        "panelWidth",double(face->box.size.x),"panelHeight",double(face->box.size.y));
    auto* entries=json_array();
    for(auto* child:menu->children) {
      if(auto* i=dynamic_cast<ui::MenuItem*>(child))
        json_array_append_new(entries,json_pack("{s:s,s:s}","text",i->text.c_str(),"right",i->rightText.c_str()));
      else if(auto* l=dynamic_cast<ui::MenuLabel*>(child))
        json_array_append_new(entries,json_pack("{s:s}","label",l->text.c_str()));
    }
    json_object_set_new(row,"entries",entries);json_array_append_new(records,row);
  }
  if(selection.empty() && captured.size()!=json_array_size(json_object_get(manifest,"modules")))
    throw std::runtime_error("Not every manifest module was captured");
  json_dump_file(records,(output+"/menus.json").c_str(),JSON_INDENT(2));
  std::printf("Captured %zu real module panels and light context menus\n", captured.size());
}
