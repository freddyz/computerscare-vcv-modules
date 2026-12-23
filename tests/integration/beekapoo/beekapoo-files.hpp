// Isolated renderer only: never opens or replaces the user's live patch.
template <class Require>
void testBeekAudioImportDialog(const std::string& path,const std::string& output,float scale,Require require) {
  beekapoo::BeekPatchFile file(path);
  auto* scene=APP->scene;auto* events=APP->event;
  auto* previousRoot=events->rootWidget;events->rootWidget=scene;
  auto size=scene->box.size;scene->box.size=Vec(1000,650);
  widget::Widget focus;events->setSelectedWidget(&focus);
  int imports=0;bool converted=true;
  auto create=[&] {
    auto* dialog=beekapoo::makeBeekImportDialog(file,path,[&](int64_t,bool audio){++imports;converted=audio;});
    require(dialog,"Audio choices must use a modal dialog");scene->addChild(dialog);dialog->step();return dialog;
  };
  auto key=[&](int code,int mods=0) {
    require(events->handleKey(Vec(2,2),code,0,GLFW_PRESS,mods),"Modal must consume keys even outside its panel");
    events->handleKey(Vec(2,2),code,0,GLFW_RELEASE,mods);
  };
  auto click=[&](Vec pos) {events->handleButton(pos,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);events->handleButton(pos,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);};
  auto destroy=[&](beekapoo::BeekImportDialog* dialog){scene->removeChild(dialog);delete dialog;};
  auto* dialog=create();
  require(dialog->title=="Import Patch"&&dialog->choices[0].description=="Remove the Audio Interface and expose its inputs/outputs","Audio import wording must use the patch heading and concise Expose description");
  require(events->getSelectedWidget()==dialog && dialog->selected==0,"Modal must own keyboard focus with Expose initially selected");
  require((dialog->panel->box.getCenter()-scene->box.size*.5f).norm()<.1f,"Import dialog must be centered in the Rack window");
  click(Vec(2,2));require(!dialog->closed && imports==0,"Clicking the dimmed backdrop must not dismiss or load");
  key(GLFW_KEY_DOWN);require(dialog->selected==1 && imports==0,"Down must select Keep without importing or scrolling Rack");
  key(GLFW_KEY_R,RACK_MOD_CTRL);require(imports==0 && events->getSelectedWidget()==dialog,"Rack shortcuts must not escape modal keyboard focus");
  click(dialog->rows[0]->getAbsoluteOffset(dialog->rows[0]->box.size*.5f));
  require(dialog->selected==0 && events->getSelectedWidget()==dialog,"Mouse selection must retain dialog keyboard focus");
  capture(scene,output+"/38-audio-import-dialog.png",scale,false);
  for(float width:{400.f,640.f,1000.f}) {
    scene->box.size=Vec(width,500);dialog->step();
    require(dialog->panel->box.pos.x>=0 && dialog->panel->box.getRight()<=width,"Modal must fit narrower Rack windows");
    require(dialog->loadButton->box.getRight()<dialog->panel->box.size.x && dialog->cancelButton->box.pos.x>=0,"Dialog buttons must remain inside its panel");
  }
  key(GLFW_KEY_DOWN);key(GLFW_KEY_ENTER);
  require(imports==1 && !converted && dialog->closed && events->getSelectedWidget()==&focus,"Enter must load exactly the chosen option and restore focus");
  dialog->submit();require(imports==1,"Repeated input must not import twice");destroy(dialog);
  dialog=create();key(GLFW_KEY_ESCAPE);require(dialog->closed && imports==1,"Escape must cancel without importing");destroy(dialog);
  dialog=create();click(dialog->cancelButton->getAbsoluteOffset(dialog->cancelButton->box.size*.5f));require(dialog->closed && imports==1,"Cancel button must not import");destroy(dialog);
  events->setSelectedWidget(nullptr);events->rootWidget=previousRoot;scene->box.size=size;
  std::puts("Beek import modal: centering, focus, native mouse/keyboard routing, blocked backdrop/shortcuts, resize, confirm and cancel passed");
}

template <class Add, class Require>
void testBeekImportReview(const std::string& output,float scale,Add add,Require require,plugin::Model* gainModel) {
  auto* receiver=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(600,0)));
  auto* source=add(gainModel,Vec(0,0));
  auto* distant=add(gainModel,Vec(24000,24000));
  json_int_t audioId=900001;while(audioId==source->module->id||audioId==distant->module->id||audioId==receiver->module->id)++audioId;
  auto* root=json_object();auto* modules=json_array();auto* cables=json_array();
  json_object_set_new(root,"version",json_string(APP_VERSION.c_str()));
  json_object_set_new(root,"modules",modules);json_object_set_new(root,"cables",cables);
  auto* nearNode = source->toJson();
  auto* farNode = distant->toJson();
  json_object_set_new(nearNode, "pos", json_pack("[i,i]", 0, 0));
  json_object_set_new(farNode, "pos", json_pack("[i,i]", 120, 20));
  json_array_append_new(modules, nearNode);
  json_array_append_new(modules, farNode);
  json_array_append_new(modules,json_pack("{s:I,s:s,s:s,s:[i,i]}","id",audioId,"plugin","Core","model","AudioInterface2","pos",80,0));
  json_array_append_new(cables,json_pack("{s:I,s:I,s:i,s:I,s:i}","id",json_int_t(900002),"outputModuleId",json_int_t(source->module->id),"outputId",0,"inputModuleId",audioId,"inputId",0));
  beekapoo::BeekTemporaryDirectory temporary;
  json_dump_file(root,system::join(temporary.path,"patch.json").c_str(),JSON_INDENT(2));
  auto path=output+"/import-review.vcv";system::archiveDirectory(path,temporary.path,1);
  require(receiver->loadBeek(path,-1,true),"Focused import review must load the patch");
  require(receiver->members.size() == 2, "Import must restore both modules");
  Vec separation = receiver->members[0].position - receiver->members[1].position;
  require(std::abs(separation.x) == 120 * RACK_GRID_WIDTH &&
              std::abs(separation.y) == 20 * RACK_GRID_HEIGHT,
          "Import must preserve gaps in the original patch");
  auto verifyDefaults = [&](int expectedInputs, int expectedOutputs) {
    int inputs = 0, outputs = 0;
    for (const auto& port : receiver->ports)
      (port.input ? inputs : outputs)++;
    auto validCount = [](int count, int expected) {
      return expected < 0 ? count >= 1 && count <= 3 : count == expected;
    };
    require(validCount(inputs, expectedInputs) && validCount(outputs, expectedOutputs),
            "Import must use interface mappings for wired directions and random defaults for unwired directions");
    require(receiver->parameters.size() >= 3 &&
            receiver->parameters.size() <= 3 + receiver->members.size(),
            "Plain imports must pick a small set of parameters");
    for (const auto& parameter : receiver->parameters)
      require(parameter.paramId != 1, "Random defaults must skip momentary parameters");
  };
  auto renderPanel = [&](const char* filename) {
    receiver->step();
    auto* parent = receiver->parent;
    auto position = receiver->box.pos;
    parent->removeChild(receiver);
    receiver->box.pos = Vec();
    capture(receiver, output + "/" + filename, scale, false);
    receiver->box.pos = position;
    parent->addChild(receiver);
  };
  verifyDefaults(-1, 1);
  renderPanel("import-playback-defaults.png");
  auto* imported = receiver->toJson();
  APP->history->undo();
  APP->history->redo();
  receiver->step();
  auto* redone = receiver->toJson();
  auto group = [](json_t* node) { return json_object_get(json_object_get(node, "data"), "group"); };
  for (const char* key : {"parameters", "ports", "members"})
    require(json_equal(json_object_get(group(imported), key),
                       json_object_get(group(redone), key)),
            "Redo must preserve the exact exposures and member positions");
  json_decref(imported);
  json_decref(redone);
  testBeekAudioImportDialog(path,output,scale,require);

  json_array_append_new(cables, json_pack(
      "{s:I,s:I,s:i,s:I,s:i}", "id", json_int_t(900003),
      "outputModuleId", audioId, "outputId", 0,
      "inputModuleId", json_int_t(source->module->id), "inputId", 0));
  auto loadAudio = [&](const char* name, int inputs, int outputs) {
    json_dump_file(root, system::join(temporary.path, "patch.json").c_str(), 0);
    auto file = output + "/" + name + ".vcv";
    system::archiveDirectory(file, temporary.path, 1);
    require(receiver->loadBeek(file, -1, true), "Import must load Audio Interface fixture");
    verifyDefaults(inputs, outputs);
  };
  loadAudio("audio-both-directions", 1, 1);
  json_array_remove(cables, 0);
  loadAudio("audio-capture-only", 1, -1);
  json_array_clear(cables);
  loadAudio("audio-unwired", -1, -1);
  json_array_remove(modules, 2);
  json_dump_file(root, system::join(temporary.path, "patch.json").c_str(), 0);
  auto plainPatch = output + "/ordinary-patch.vcv";
  system::archiveDirectory(plainPatch, temporary.path, 1);
  require(receiver->loadBeek(plainPatch), "Import must load a plain Rack patch");
  verifyDefaults(-1, -1);
  auto selection = output + "/ordinary-selection.vcvs";
  json_dump_file(root, selection.c_str(), 0);
  require(receiver->loadBeek(selection), "Import must load a native selection");
  verifyDefaults(-1, -1);
  json_decref(root);

  auto preset = output + "/ordinary-module.vcvm";
  source->save(preset);
  auto* beforePreset = receiver->toJson();
  auto presetModuleIds = APP->engine->getModuleIds();
  auto presetCableIds = APP->engine->getCableIds();
  bool presetRejected = false;
  try {
    receiver->loadBeek(preset);
  } catch (const std::exception&) {
    presetRejected = true;
  }
  auto* afterPreset = receiver->toJson();
  require(presetRejected && json_equal(beforePreset, afterPreset) &&
              presetModuleIds == APP->engine->getModuleIds() &&
              presetCableIds == APP->engine->getCableIds(),
          "Module preset imports must be rejected without changing the patch");
  json_decref(beforePreset);
  json_decref(afterPreset);
  auto singleSelection = output + "/single-module-selection.vcvs";
  auto* singleRoot = json_pack("{s:[o]}", "modules", source->toJson());
  json_dump_file(singleRoot, singleSelection.c_str(), 0);
  json_decref(singleRoot);
  require(receiver->loadBeek(singleSelection) && receiver->members.size() == 1,
          "Import must still load a single-module selection");
  verifyDefaults(-1, -1);
  renderPanel("import-selection-defaults.png");
  auto savedPath = output + "/standalone-beek.vcv";
  receiver->saveBeek(savedPath);
  beekapoo::BeekPatchFile saved(savedPath);
  auto makeChoice = [&](const beekapoo::BeekPatchFile& file,
                        const std::string& filename) {
    return std::unique_ptr<beekapoo::BeekImportDialog>(
        beekapoo::makeBeekImportDialog(file, filename, [](int64_t, bool) {}));
  };
  require(!makeChoice(saved, savedPath) && receiver->loadBeek(savedPath),
          "A standalone Beek must load without asking which modules to import");
  renderPanel("import-standalone-beek.png");

  auto* broken = json_deep_copy(saved.root);
  auto childId = json_int_t(receiver->members.front().id);
  for (const auto& entry : saved.modules)
    if (entry.first != saved.beeks.front()) childId = entry.first;
  json_array_append_new(json_object_get(broken, "cables"),
                        json_pack("{s:I,s:I,s:i,s:I,s:i}",
                                  "id", json_int_t(900004),
                                  "outputModuleId", childId, "outputId", 0,
                                  "inputModuleId", childId, "inputId", 99999));
  auto brokenPath = output + "/invalid-import-port.vcvs";
  json_dump_file(broken, brokenPath.c_str(), 0);
  json_decref(broken);
  auto* rack = APP->scene->rack;
  require(rack->requestModulePos(receiver, receiver->box.pos),
          "Rollback fixture must have a non-colliding Beek position");
  auto* before = receiver->toJson();
  auto moduleIds = APP->engine->getModuleIds();
  auto cableIds = APP->engine->getCableIds();
  require(!receiver->loadBeek(brokenPath),
          "Invalid port must fail during module import");
  auto* after = receiver->toJson();
  require(json_equal(before, after) &&
              moduleIds == APP->engine->getModuleIds() &&
              cableIds == APP->engine->getCableIds(),
          "Failed import must restore host state, expander links and cables");
  json_decref(before);
  json_decref(after);

  auto* boundaryPatch = json_deep_copy(saved.root);
  auto* boundaryModules = json_object_get(boundaryPatch, "modules");
  json_t* boundaryGroup = nullptr;
  for (size_t i = 0; i < json_array_size(boundaryModules); ++i) {
    auto* node = json_array_get(boundaryModules, i);
    if (beekapoo::isBeekPatchModule(node))
      boundaryGroup = group(node);
  }
  auto saveWithOutputs = [&](const char* name, int count) {
    auto* exposure = json_array();
    json_array_append_new(exposure, json_pack("{s:I,s:i,s:b}", "module",
                                             childId, "port", 0, "input", 1));
    for (int i = count - 1; i >= 0; --i)
      json_array_append_new(exposure, json_pack("{s:I,s:i,s:b}", "module",
                                               childId, "port", i, "input", 0));
    json_object_set_new(boundaryGroup, "ports", exposure);
    auto filename = output + "/" + name + ".vcvs";
    json_dump_file(boundaryPatch, filename.c_str(), 0);
    return filename;
  };
  auto fourOutputs = saveWithOutputs("four-output-beek", 4);
  auto oneOutput = saveWithOutputs("one-output-beek", 1);
  json_decref(boundaryPatch);
  require(receiver->loadBeek(fourOutputs), "Load exact exposed slots");
  auto slot = [&](bool input, int index) -> app::PortWidget* {
    std::vector<const beekapoo::Beekapoo::Port*> faces;
    for (const auto& port : receiver->ports)
      if (port.input == input) faces.push_back(&port);
    std::stable_sort(faces.begin(), faces.end(),
                     [](const beekapoo::Beekapoo::Port* a,
                        const beekapoo::Beekapoo::Port* b) {
                       Vec x = a->face->box.getCenter();
                       Vec y = b->face->box.getCenter();
                       return x.y == y.y ? x.x < y.x : x.y < y.y;
                     });
    return size_t(index) < faces.size() ? receiver->findPort(*faces[index])
                                       : nullptr;
  };
  auto wire = [&](app::PortWidget* from, app::PortWidget* to, NVGcolor color) {
    auto* cable = new engine::Cable;
    cable->outputModule = from->module;
    cable->outputId = from->portId;
    cable->inputModule = to->module;
    cable->inputId = to->portId;
    APP->engine->addCable(cable);
    auto* widget = new app::CableWidget;
    widget->setCable(cable);
    widget->color = color;
    rack->addCable(widget);
  };
  const auto red = nvgRGB(180, 40, 40), blue = nvgRGB(30, 70, 200);
  wire(source->getOutput(0), slot(true, 0), red);
  wire(source->getOutput(0), slot(true, 0), blue);
  for (int i : {0, 1, 3}) wire(slot(false, i), distant->getInput(i), red);
  wire(slot(false, 0), slot(true, 0), blue);
  wire(slot(false, 0), slot(true, 0), red);
  auto verifyWiring = [&](bool allOutputs) {
    auto count = [&](app::PortWidget* from, app::PortWidget* to, NVGcolor color) {
      int matches = 0;
      for (auto* cable : rack->getCompleteCables())
        if (cable->outputPort == from && cable->inputPort == to &&
            color::toHexString(cable->color) == color::toHexString(color))
          ++matches;
      return matches;
    };
    for (auto color : {red, blue})
      require(count(source->getOutput(0), slot(true, 0), color) == 1,
              "Import must retain each stacked input cable with its color");
    for (auto color : {red, blue})
      require(count(slot(false, 0), slot(true, 0), color) == 1,
              "Import must retain each stacked self-patch between available slots");
    for (int i : {0, 1, 3})
      require(count(slot(false, i), distant->getInput(i), red) ==
                  (allOutputs || i == 0 ? 1 : 0),
              "Import must route each retained output to its original destination");
    require(rack->getCompleteCables().size() == (allOutputs ? 7 : 5),
            "Import must drop only cables whose slot is missing");
  };
  auto oldMember = receiver->members.front().id;
  require(receiver->loadBeek(singleSelection) &&
              receiver->members.front().id != oldMember,
          "Single-module selection import must replace the internal module");
  verifyWiring(true);
  require(receiver->loadBeek(path, -1, true),
          "Audio import must also retain patched slots where ports are available");
  verifyWiring(true);
  require(receiver->loadBeek(oneOutput), "Import with fewer exposed outputs");
  verifyWiring(false);
  APP->history->undo();
  receiver->step();
  verifyWiring(true);
  APP->history->redo();
  receiver->step();
  verifyWiring(false);

  auto* loose = source->toJson();
  int64_t looseId = 0;
  while (saved.modules.count(looseId)) ++looseId;
  json_object_set_new(loose, "id", json_integer(looseId));
  json_array_append_new(json_object_get(saved.root, "modules"), loose);
  auto mixedPath = output + "/beek-with-loose-module.vcvs";
  json_dump_file(saved.root, mixedPath.c_str(), 0);
  beekapoo::BeekPatchFile mixed(mixedPath);
  auto choice = makeChoice(mixed, mixedPath);
  require(choice && choice->choices.size() == 2 &&
          choice->choices.back().owner == beekapoo::beekEntirePatch,
          "A Beek with loose modules must still offer Entire patch");
  std::puts("Import checks: defaults, audio directions, redo, standalone Beek and loose-module choice passed");
}

template <class Add, class Require>
void testBeekPatchFiles(const std::string& output,float scale,Add add,Require require,plugin::Model* gainModel) {
  auto* rack=APP->scene->rack;
  pluginInstance->addModel(modelPhlooperPreview);
  struct Cleanup {~Cleanup(){pluginInstance->models.remove(modelPhlooperPreview);}} cleanup;
  using P=ComputerscarePhlooper;
  auto* sample=add(modelPhlooperPreview,Vec());auto sampleId=sample->module->id;
  auto* audio=static_cast<P*>(sample->module);
  const int frames=512;
  audio->loop.size=audio->loop.captured=frames;audio->loop.initial=false;audio->frames=frames;audio->createdLoops=16;
  audio->params[P::COUNT].setValue(3);audio->params[P::LENGTH].setValue(.75f);
  for(int voice=0;voice<16;++voice) {
    audio->loop.stereo[voice]=true;
    for(int i=0;i<frames*2;++i)audio->loop.audio[voice][i]=std::sin(float(i)*.037f)*(voice==2?.4f:.2f);
  }
  // The fixture contains recorded audio in all voices. Let the audio callback
  // publish its storage snapshot, as it does during normal playback.
  engine::Module::ProcessArgs audioArgs{48000.f,1.f/48000.f,0};
  for(int i=0;i<64;++i)audio->process(audioArgs);
  auto* gain=add(gainModel,Vec(600,0));
  auto* outside=add(gainModel,Vec(2000,0));auto outsideId=outside->module->id;
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(900,0)));auto ownerId=owner->module->id;
  auto wire=[&](app::ModuleWidget* from,int out,app::ModuleWidget* to,int in) {
    auto* c=new engine::Cable;c->outputModule=from->module;c->outputId=out;c->inputModule=to->module;c->inputId=in;
    APP->engine->addCable(c);auto* cw=new app::CableWidget;cw->setCable(c);cw->color=nvgRGB(50,180,120);rack->addCable(cw);
  };
  wire(sample,P::OUT_L,gain,0);wire(gain,0,outside,0);
  rack->deselectAll();rack->select(sample,true);rack->select(gain,true);owner->collapse();
  owner->exposeParameter(sampleId,P::LENGTH);owner->toggleRandomLock(sampleId,P::LENGTH);owner->requestedWidth=240;owner->layoutControls();owner->saveGroup();
  owner->expose(gain,gain->getOutput(1));wire(gain,1,owner,beekapoo::Module::ACTIONS_INPUT);
  auto path=output+"/shared-beek.vcv";
  auto patchPath=APP->patch->path;auto historyIndex=APP->history->actionIndex;
  owner->saveBeek(path);
  require(APP->patch->path==patchPath && APP->history->actionIndex==historyIndex,"Export must leave patch path and history alone");
  {
    beekapoo::BeekPatchFile saved(path);
    require(!json_object_get(json_object_get(saved.modules.at(ownerId),"data"),"contents"),"Export stores each inner module only once, with no embedded contents");
    require(saved.modules.size()==3 && saved.beeks.size()==1 && !saved.modules.count(outsideId),"Export must contain only the Beek and its children");
    require(json_array_size(json_object_get(saved.root,"cables"))==2,"Export must retain child and wrapper CV wiring, excluding outside cables");
    require(system::exists(system::join(saved.temporary.path,"modules",std::to_string(sampleId),"audio-index.txt")),"Export must bundle Phlooper patch storage");
    require(!json_object_get(saved.root,"path"),"Export must omit the current patch path");
  }
  {
    beekapoo::BeekTemporaryDirectory presets;
    auto dir=system::join(presets.path,"Beek_Presets");
    auto first=owner->saveBeekVersion(dir);
    require(system::getFilename(first).find("-1.vcv")!=std::string::npos,"One-click saves start at one");
    auto original=owner->getModule<beekapoo::Module>()->getPatchName();
    bool custom=owner->getModule<beekapoo::Module>()->hasCustomPatchName();
    audio->params[P::LENGTH].setValue(.5f);
    auto second=owner->saveBeekVersion(dir);
    auto prefix=first.substr(0,first.size()-5);
    require(second==prefix+"2.vcv","Parameter changes retain the generated filename");
    require(APP->patch->path==patchPath&&APP->history->actionIndex==historyIndex,"One-click export must not replace the open patch or create an undo edit");
    beekapoo::BeekPatchFile saved(first);
    require(system::exists(system::join(saved.temporary.path,"modules",std::to_string(sampleId),"audio-index.txt")),"Quick saves retain patch assets");
    owner->saveBeek(prefix+"9.vcv");
    require(owner->saveBeekVersion(dir)==prefix+"10.vcv","Existing versions must be skipped without overwriting or reusing a gap");
    owner->getModule<beekapoo::Module>()->setPatchName("My custom / panel title",true);
    auto renamed=owner->saveBeekVersion(dir);
    require(renamed==system::join(dir,"my-custom-panel-title-1.vcv"),"Custom titles determine a safe preset filename and start their own version series");
    require(owner->saveBeekVersion(dir)==system::join(dir,"my-custom-panel-title-2.vcv"),"Repeated custom-name saves increment without overwriting");
    beekapoo::BeekPatchFile renamedFile(renamed);
    auto* renamedData=json_object_get(renamedFile.modules.at(ownerId),"data");
    require(std::string(json_string_value(json_object_get(renamedData,"name")))=="My custom / panel title","The preset preserves the exact custom panel title");
    require(system::exists(first),"Earlier versions remain present");
    audio->params[P::LENGTH].setValue(.75f);owner->getModule<beekapoo::Module>()->restorePatchName(original,custom);
  }
  auto* target=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(2600,0)));
  auto* previous=add(gainModel,Vec(3000,0));auto previousId=previous->module->id;
  rack->deselectAll();rack->select(previous,true);target->collapse();
  auto before=APP->history->actionIndex;
  require(target->loadBeek(path),"Exported Beek must import into an existing instance");
  require(APP->history->actionIndex==before+1 && target->members.size()==2 && !rack->getModule(previousId),"Import must replace contents as one Undo action");
  auto loadedAudio=[&](beekapoo::Beekapoo* host) -> P* {
    for(auto& member:host->members)if(auto* m=dynamic_cast<P*>(APP->engine->getModule(member.id)))return m;
    return nullptr;
  };
  auto checkAudio=[&](P* m) {
    require(m && m->loop.size==frames,"Imported Phlooper must read assets during onAdd");
    for(int voice:{0,2,15})for(int i:{0,39,321,900})
      require(std::abs(m->loop.audio[voice][i]-std::sin(float(i)*.037f)*(voice==2?.4f:.2f))<.00001f,"Shared WAV samples must preserve recorded audio");
    require(std::abs(m->params[P::LENGTH].getValue()-.75f)<.00001f,"Shared Phlooper controls must be restored");
  };
  auto* imported=loadedAudio(target);checkAudio(imported);
  require(imported->id!=sampleId && target->randomLocks.count({imported->id,P::LENGTH}),"Imports must use fresh IDs and remap locks");
  auto importedId=imported->id;
  APP->history->undo();target->step();
  require(target->members.size()==1 && target->contains(APP->engine->getModule(previousId)) && !APP->engine->getModule(importedId),"Undo must restore the previous group");
  APP->history->redo();target->step();checkAudio(loadedAudio(target));
  require(!APP->engine->getModule(previousId),"Redo must remove the former group again");
  // Exercise Rack's own loader, not Beek's importer.
  APP->patch->load(path);
  auto* opened=dynamic_cast<beekapoo::Beekapoo*>(rack->getModule(ownerId));
  require(opened,"Rack's native loader must open the exported Beek");opened->step();
  require(opened->members.size()==2 && APP->engine->getModuleIds().size()==3,"Native opening must restore exactly the exported Subpatch");checkAudio(loadedAudio(opened));
  auto* secondChild=add(gainModel,Vec(1200,0));auto secondChildId=secondChild->module->id;
  auto* second=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(1500,0)));auto secondId=second->module->id;
  rack->deselectAll();rack->select(secondChild,true);second->collapse();
  auto multiple=output+"/two-beeks.vcv";APP->patch->save(multiple);
  omitBeekArchiveContents(multiple); // Import must work from native modules alone, including assets.
  auto* receiver=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(1800,0)));
  bool choose=false;try{receiver->loadBeek(multiple);}catch(const Exception&){choose=true;}
  require(choose && receiver->members.empty(),"Multi-Beek files must require a choice before changing the target");
  require(receiver->loadBeek(multiple,secondId) && receiver->members.size()==1 && !loadedAudio(receiver),"Choosing a Beek must import only its own children");
  {
    beekapoo::BeekPatchFile file(multiple);
    int64_t chosen=-1;
    auto* dialog=beekapoo::makeBeekImportDialog(file,multiple,[&](int64_t id,bool){chosen=id;});
    require(dialog&&dialog->choices.size()==3&&dialog->choices.back().title=="Entire patch","Every multi-Beek import must offer the entire patch");
    auto* scene=APP->scene;auto size=scene->box.size;scene->box.size=Vec(900,600);
    scene->addChild(dialog);dialog->step();dialog->choose(2);
    capture(scene,output+"/entire-patch-import.png",scale,false);
    dialog->submit();require(chosen==beekapoo::beekEntirePatch,"Entire patch choice must bypass automatic single-Beek selection");
    scene->removeChild(dialog);delete dialog;scene->box.size=size;
    // The original fixture has a CV connection to the wrapper's own actions.
    // Refuse unsupported control semantics before modifying the destination.
    auto before=receiver->toJson();auto history=APP->history->actionIndex;
    bool refused=false;try{receiver->loadBeek(multiple,beekapoo::beekEntirePatch);}catch(const Exception&){refused=true;}
    auto after=receiver->toJson();require(refused&&json_equal(before,after)&&APP->history->actionIndex==history,"Unsupported wrapper action wiring must not silently disappear or partially import");json_decref(before);json_decref(after);
    auto* wires=json_object_get(file.root,"cables");
    for(size_t i=json_array_size(wires);i-- >0;) {
      auto* c=json_array_get(wires,i);
      if(json_integer_value(json_object_get(c,"inputModuleId"))==ownerId&&json_integer_value(json_object_get(c,"inputId"))==beekapoo::Module::ACTIONS_INPUT)json_array_remove(wires,i);
    }
    int64_t looseId=0;while(file.modules.count(looseId))++looseId;
    auto* loose=json_deep_copy(file.modules.at(secondChildId));json_object_set_new(loose,"id",json_integer(looseId));
    json_array_append_new(json_object_get(file.root,"modules"),loose);
    auto* firstGroup=json_object_get(json_object_get(file.modules.at(ownerId),"data"),"group");
    auto* secondGroup=json_object_get(json_object_get(file.modules.at(secondId),"data"),"group");
    int64_t firstGain=-1;
    auto* children=json_object_get(firstGroup,"members");
    for(size_t i=0;i<json_array_size(children);++i){auto id=json_integer_value(json_object_get(json_array_get(children,i),"id"));if(id!=sampleId)firstGain=id;}
    auto labels=[&](json_t* group,int64_t child,const char* prefix) {
      auto* names=json_array();
      for(int kind=0;kind<3;++kind)
        json_array_append_new(names,json_pack("{s:I,s:i,s:i,s:s}","module",json_int_t(child),"kind",kind,"index",0,"name",(std::string(prefix)+std::to_string(kind)).c_str()));
      json_object_set_new(group,"customLabels",names);
      beekapoo::PanelOrder order;
      order.saved={{child,beekapoo::PanelKey::Param,3},{child,beekapoo::PanelKey::Param,0}};
      order.write(group);
      json_object_set_new(group,"arrangeByModule",json_true());
    };
    labels(firstGroup,firstGain,"First ");labels(secondGroup,secondChildId,"Second ");
    auto verifyLabels=[&] {
      require(receiver->customization.labels.size()==6,"Entire patch must preserve every parameter, input and output custom label");
      const auto& order=receiver->customization.order.saved;
      require(receiver->arrangeByModule && order.size()>=4,"Entire patch retains custom layout");
      for (const auto& entry:receiver->customization.labels) {
        if(entry.first.kind!=0)continue;
        auto id=entry.first.module;
        auto it=std::find(order.begin(),order.end(),beekapoo::PanelKey(id,beekapoo::PanelKey::Param,3));
        require(it!=order.end() && it+1!=order.end() && *(it+1)==beekapoo::PanelKey(id,beekapoo::PanelKey::Param,0),
                "Imported order refers to the same remapped control as its label");
      }
      std::set<std::string> names;
      for(const auto& label:receiver->customization.labels) {
        names.insert(label.second);
        require(receiver->contains(APP->engine->getModule(label.first.module))&&label.first.index==0,"Combined labels must reference their remapped child and exact control");
        require(label.second=="First "+std::to_string(label.first.kind)||label.second=="Second "+std::to_string(label.first.kind),"Combining must preserve label kinds");
      }
      require(names.size()==6,"Labels on separate Beeks must not overwrite each other");
    };
    auto port=[&](json_t* group,int64_t child,int input,bool shared) {
      auto* p=json_pack("{s:I,s:i,s:b,s:i}","module",json_int_t(child),"port",input,"input",true,"route",0);
      if(shared){json_object_set_new(p,"shared",json_integer(731));json_object_set_new(p,"targets",json_pack("[{s:I,s:i,s:I}]","module",json_int_t(child),"port",1,"bridge",json_int_t(-1)));}
      json_array_append_new(json_object_get(group,"ports"),p);
    };
    port(firstGroup,firstGain,2,false);port(secondGroup,secondChildId,0,true);
    auto cable=[&](int64_t from,int out,int64_t to,int in) {
      json_array_append_new(wires,json_pack("{s:I,s:I,s:i,s:I,s:i,s:s}","id",json_int_t(900000+json_array_size(wires)),"outputModuleId",json_int_t(from),"outputId",out,"inputModuleId",json_int_t(to),"inputId",in,"color","#30a070"));
    };
    cable(looseId,0,ownerId,beekapoo::Module::inputBase);cable(looseId,0,ownerId,beekapoo::Module::inputBase);
    cable(secondChildId,0,ownerId,beekapoo::Module::inputBase);
    cable(firstGain,1,secondId,beekapoo::Module::inputBase);cable(secondChildId,0,secondId,beekapoo::Module::inputBase);
    cable(ownerId,0,firstGain,2);cable(secondId,0,secondChildId,0);cable(secondId,0,secondChildId,1);
    json_dump_file(file.root,system::join(file.temporary.path,"patch.json").c_str(),JSON_INDENT(2));
    auto whole=output+"/whole-patch.vcv";system::archiveDirectory(whole,file.temporary.path,1);
    auto oldChild=receiver->members.front().id;history=APP->history->actionIndex;
    require(receiver->loadBeek(whole,beekapoo::beekEntirePatch),"Entire patch must combine wrappers and loose modules");
    int verification=0;
    auto verify=[&] {
      ++verification;
      for(int tick=0;tick<3;++tick)rack->step();
      require(receiver->members.size()==4,"Entire patch must import every child and loose module exactly once");checkAudio(loadedAudio(receiver));
      verifyLabels();
      require(receiver->randomLocks.count({loadedAudio(receiver)->id,P::LENGTH}),"Whole-patch import must retain locks on exposed parameters");
      for(const auto& member:receiver->members)require(!dynamic_cast<beekapoo::Module*>(APP->engine->getModule(member.id)),"Whole patch must not create nested Beek wrappers");
      int routes=0;
      for(const auto& p:receiver->ports)if(p.route>=0) {
        ++routes;int incoming=0;
        for(auto* c:rack->getCompleteCables())if(c->cable->inputModule==receiver->module&&c->cable->inputId==beekapoo::Module::inputBase+p.route)++incoming;
        bool shared=p.shared.key>=0;
        if(incoming!=(shared?2:3)) throw std::runtime_error("Whole-patch route count: phase="+std::to_string(verification)+" route="+std::to_string(p.route)+" shared="+std::to_string(shared)+" incoming="+std::to_string(incoming));
        require(!shared||p.shared.extra.size()==1,"Shared input fanout must survive the merge");
      }
      require(routes==2,"Equal route numbers in separate Beeks must become distinct routes");
      auto* engine=receiver->getModule<beekapoo::Module>();
      for(const auto& p:receiver->ports)if(p.route>=0) {
        auto& in=engine->inputs[beekapoo::Module::inputBase+p.route];in.channels=4;
        for(int ch=0;ch<4;++ch)in.setVoltage(float(ch+1),ch);
      }
      engine::Module::ProcessArgs args{48000.f,1.f/48000.f,0};engine->process(args);
      for(const auto& p:receiver->ports)if(p.route>=0)for(int ch=0;ch<4;++ch)
        require(std::abs(engine->outputs[p.route].getVoltage(ch)-(ch+1))<.0001f,"Merged input routes must preserve every polyphonic voice");
      checkBeekCablePresentation(require);
    };
    verify();require(APP->history->actionIndex==history+1,"Entire patch replacement must be one Undo action");
    APP->history->undo();receiver->step();require(receiver->members.size()==1&&receiver->members.front().id==oldChild,"Undo must restore the previous Beek");
    APP->history->redo();receiver->step();verify();
    auto roundtrip=output+"/whole-patch-roundtrip.vcv";receiver->saveBeek(roundtrip);require(receiver->loadBeek(roundtrip),"Combined patch must save and reload");verify();
    beekapoo::BeekPatchFile single(roundtrip);std::unique_ptr<beekapoo::BeekImportDialog> singleDialog(beekapoo::makeBeekImportDialog(single,roundtrip,[](int64_t,bool){}));
    require(!singleDialog,"A standalone Beek must skip the import choice");
    beekapoo::BeekPatchFile withAudio(whole);
    int64_t audioId=0;while(withAudio.modules.count(audioId))++audioId;
    json_array_append_new(json_object_get(withAudio.root,"modules"),json_pack("{s:I,s:s,s:s}","id",json_int_t(audioId),"plugin","Core","model","AudioInterface2"));
    auto* audioWires=json_object_get(withAudio.root,"cables");
    json_array_append_new(audioWires,json_pack("{s:I,s:I,s:i,s:I,s:i}","id",json_int_t(990001),"outputModuleId",json_int_t(looseId),"outputId",0,"inputModuleId",json_int_t(audioId),"inputId",0));
    json_array_append_new(audioWires,json_pack("{s:I,s:I,s:i,s:I,s:i}","id",json_int_t(990002),"outputModuleId",json_int_t(audioId),"outputId",0,"inputModuleId",json_int_t(looseId),"inputId",4));
    json_dump_file(withAudio.root,system::join(withAudio.temporary.path,"patch.json").c_str(),JSON_INDENT(2));
    auto audioPath=output+"/whole-patch-audio.vcv";system::archiveDirectory(audioPath,withAudio.temporary.path,1);
    beekapoo::BeekPatchFile audioFile(audioPath);
    std::unique_ptr<beekapoo::BeekImportDialog> audioDialog(beekapoo::makeBeekImportDialog(audioFile,audioPath,[](int64_t,bool){},true));
    require(audioDialog&&audioDialog->choices.size()==2&&audioDialog->choices[0].owner==beekapoo::beekEntirePatch&&audioDialog->choices[0].convertAudio&&!audioDialog->choices[1].convertAudio,"Entire patch must retain both audio choices without falling back to a single Beek");
    require(receiver->loadBeek(audioPath,beekapoo::beekEntirePatch,true)&&receiver->members.size()==4,"Whole-patch Audio conversion must retain all non-Audio modules");checkAudio(loadedAudio(receiver));
    verifyLabels();
    std::set<int> audioRoutes;bool capture=false;
    for(const auto& p:receiver->ports)if(p.route>=0){require(audioRoutes.insert(p.route).second,"Converted Audio inputs must not reuse an existing merged route");capture|=p.shared.label.find("Audio 2")!=std::string::npos;}
    require(audioRoutes.size()==3&&capture,"Audio capture remains exposed alongside the original shared inputs");
    for(int tick=0;tick<3;++tick)rack->step();checkBeekCablePresentation(require);
  }
  rack->deselectAll();rack->select(second,true);
  auto selection=output+"/shared-beek.vcvs";beekapoo::saveBeekapooSelection(selection);
  require(receiver->loadBeek(selection) && receiver->members.size()==1,"Load Beek must accept native selections");
  require(receiver->loadBeek(selection,beekapoo::beekEntirePatch) && receiver->members.size()==1,"Entire patch must also load native selections with embedded Beek contents");
  // Damage file endpoints independently. Failure must retain the destination,
  // including its live state, and never silently succeed with fewer cables.
  for(int failure=0;failure<7;++failure) {
    beekapoo::BeekPatchFile valid(multiple);
    auto* root=json_deep_copy(valid.root);
    auto* cable=json_pack("{s:I,s:I,s:i,s:I,s:i}","id",json_int_t(880001),"inputModuleId",json_int_t(secondChildId),"inputId",0,"outputModuleId",json_int_t(secondChildId),"outputId",0);
    if(failure==0)json_object_set_new(cable,"inputId",json_integer(999999));
    if(failure==1)json_object_set_new(cable,"outputId",json_integer(999999));
    if(failure==2)json_object_del(cable,"inputId");
    if(failure==3)json_object_set_new(cable,"outputId",json_string("0"));
    if(failure==4)json_object_set_new(cable,"inputModuleId",json_integer(-1));
    if(failure==5)json_object_set_new(cable,"outputModuleId",json_integer(9007199254740991LL));
    if(failure==6)json_object_set_new(cable,"inputId",json_integer(4294967296LL));
    json_array_append_new(json_object_get(root,"cables"),cable);
    auto broken=output+"/invalid-endpoint.vcvs";json_dump_file(root,broken.c_str(),JSON_INDENT(2));json_decref(root);
    rack->requestModulePos(receiver, receiver->box.pos);
    auto before=receiver->toJson();auto ids=APP->engine->getModuleIds();auto wires=APP->engine->getCableIds();
    bool failed=false;try{failed=!receiver->loadBeek(broken,secondId);}catch(const Exception&){failed=true;}
    auto after=receiver->toJson();
    if(!(failed&&json_equal(before,after)&&APP->engine->getModuleIds()==ids&&APP->engine->getCableIds()==wires)) {
      json_dump_file(before,(output+"/failed-import-before.json").c_str(),JSON_INDENT(2));
      json_dump_file(after,(output+"/failed-import-after.json").c_str(),JSON_INDENT(2));
      throw std::runtime_error("Invalid cable rollback: case="+std::to_string(failure)+" rejected="+std::to_string(failed)+" state="+std::to_string(json_equal(before,after))+" modules="+std::to_string(APP->engine->getModuleIds()==ids)+" cables="+std::to_string(APP->engine->getCableIds()==wires));
    }
    json_decref(before);json_decref(after);
  }
  {
    beekapoo::BeekPatchFile valid(multiple);
    auto* root=json_deep_copy(valid.root);auto* modules=json_object_get(root,"modules");
    for(size_t i=0;i<json_array_size(modules);++i) {
      auto* node=json_array_get(modules,i);
      if(json_integer_value(json_object_get(node,"id"))==secondChildId)json_object_set_new(node,"plugin",json_string("not-installed"));
    }
    auto missing=output+"/missing-plugin.vcvs";json_dump_file(root,missing.c_str(),JSON_INDENT(2));json_decref(root);
    auto ids=APP->engine->getModuleIds();auto index=APP->history->actionIndex;bool failed=false;
    try{receiver->loadBeek(missing,secondId);}catch(const Exception&){failed=true;}
    require(failed && APP->engine->getModuleIds()==ids && APP->history->actionIndex==index,"Missing plugins must fail before changing the rack or history");
  }
  {
    // An ordinary stereo patch, with a Core Audio descriptor removed before
    // dependency loading. No audio backend is created in this test.
    auto* root=json_object();auto* nodes=json_array();auto* cables=json_array();
    json_object_set_new(root,"version",json_string(APP_VERSION.c_str()));
    json_object_set_new(root,"modules",nodes);json_object_set_new(root,"cables",cables);
    auto* childNode = secondChild->toJson();
    json_object_set_new(childNode, "pos", json_pack("[i,i]", 0, 0));
    json_array_append_new(nodes, childNode);
    auto* portal=add(modelComputerscarePortaloof,Vec(24000,24000));
    auto* portalNode = portal->toJson();
    json_object_set_new(portalNode, "pos", json_pack("[i,i]", 120, 20));
    json_array_append_new(nodes, portalNode);
    const json_int_t audioId=17;
    json_array_append_new(nodes,json_pack("{s:I,s:s,s:s}","id",audioId,"plugin","Core","model","AudioInterface2"));
    for(int channel=0;channel<2;++channel)
      json_array_append_new(cables,json_pack("{s:i,s:I,s:i,s:I,s:i}","id",100+channel,"inputModuleId",audioId,"inputId",channel,"outputModuleId",json_int_t(secondChildId),"outputId",channel));
    beekapoo::BeekTemporaryDirectory raw;
    json_dump_file(root,system::join(raw.path,"patch.json").c_str(),JSON_INDENT(2));
    auto stereo=output+"/ordinary-stereo.vcv";system::archiveDirectory(stereo,raw.path);
    require(receiver->loadBeek(stereo,-1,true) && receiver->members.size()==2 && receiver->ports.size()>=3 && receiver->ports.size()<=5,"Ordinary patches must expose stereo outputs and preserve Portaloof without opening an audio device");
    bool keptPortaloof = false;
    for (const auto& member : receiver->members)
      keptPortaloof |= member.widget && member.widget->model == modelComputerscarePortaloof;
    Vec separation = receiver->members[0].position - receiver->members[1].position;
    require(keptPortaloof && std::abs(separation.x) == 120 * RACK_GRID_WIDTH &&
                std::abs(separation.y) == 20 * RACK_GRID_HEIGHT,
            "Converted patch imports must retain Portaloof and preserve the original layout");
    require(receiver->ports[0].portId!=receiver->ports[1].portId && !receiver->ports[0].input && !receiver->ports[1].input,"Stereo conversion must expose the original left/right source ports");
    testBeekAudioImportDialog(stereo,output,scale,require);
    auto ids=APP->engine->getModuleIds();
    json_object_set_new(json_array_get(cables,1),"inputId",json_integer(2));
    json_dump_file(root,system::join(raw.path,"patch.json").c_str(),JSON_INDENT(2));system::archiveDirectory(stereo,raw.path);
    bool refused=false;try{receiver->loadBeek(stereo,-1,true);}catch(const Exception&){refused=true;}
    require(refused && APP->engine->getModuleIds()==ids,"Multichannel Audio conversion must fail before touching the target");
    {beekapoo::BeekPatchFile invalid(stereo);std::unique_ptr<beekapoo::BeekImportDialog> choice(beekapoo::makeBeekImportDialog(invalid,stereo,[](int64_t,bool){}));require(choice && choice->choices[0].title=="Expose" && choice->choices[1].title=="Keep","Audio import must offer only Expose and Keep");}
    while (json_array_size(nodes)>1) json_array_remove(nodes,1);
    json_array_clear(cables);
    auto plain=output+"/ordinary-selection.vcvs";json_dump_file(root,plain.c_str(),JSON_INDENT(2));json_decref(root);
    require(receiver->loadBeek(plain) && receiver->members.size()==1 && receiver->ports.size()>=2 && receiver->ports.size()<=6 && !receiver->parameters.empty(),"Ordinary selections must wrap modules and pick default exposures");
  }
  auto* menu=createMenu();receiver->appendContextMenu(menu);menu->step();
  bool save=false,load=false;for(auto* child:menu->children)if(auto* item=dynamic_cast<ui::MenuItem*>(child)){save|=item->text=="Save Subpatch...";load|=item->text=="Load Subpatch…";}
  require(save && load,"Context menu must provide Save and Load Subpatch");
  auto* overlay=menu->parent;overlay->removeChild(menu);menu->box.pos=Vec();
  capture(menu,output+"/37-save-load-beek.png",scale,false);
  overlay->addChild(menu);APP->scene->removeChild(overlay);delete overlay;
  rack->clear();
  std::puts("Save/Load Beek: standard .vcv, Phlooper WAV assets, native Open, ID isolation, atomic Undo/Redo, multi-Beek choice, .vcvs and missing plugin checks passed");
}
