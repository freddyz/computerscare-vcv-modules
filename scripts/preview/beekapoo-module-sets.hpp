#pragma once
#include "beekapoo-definitions.hpp"
#include "beekapoo-generation-ports.hpp"
template<class Add, class Require>
void testBeekModuleSets(const std::string& output, float scale, Add add, Require check) {
  auto require=[&](bool ok,const char* message){if(!ok)std::fprintf(stderr,"Module sets: %s\n",message);check(ok,message);};
  using namespace beekapoo;
  testBeekDefinitions(require);
  testBeekGenerationPorts(add,require);
  auto* rack=APP->scene->rack;
  auto initialSceneBox=APP->scene->box;
  DEFER({APP->scene->box=initialSceneBox;});
  APP->scene->box.size=Vec(1440,900);
  rack->clear();APP->history->clear();
  {
    plugin::Model candidate;
    candidate.plugin=pluginInstance;candidate.slug="selected-test-model";
    candidate.hidden=false;
    for (const auto* name : {"MIDI", "External", "Blank"}) {
      candidate.tagIds={tag::findId(name)};
      require(candidate.tagIds.front()>=0,"Eligibility regression must use a real Rack tag");
      require(generated::unavailableReason(&candidate).empty(),"A selected MIDI, External or Blank model must not be rejected by metadata");
    }
    candidate.hidden=true;require(!generated::unavailableReason(&candidate).empty(),"Hidden modules must not be generated even when saved in a set");candidate.hidden=false;
    candidate.tagIds={tag::findId("Expander")};
    require(!generated::unavailableReason(&candidate).empty(),"Expander handling stays unchanged for this pass");
    require(!generated::unavailableReason(modelBeekapooPreview).empty()&&!generated::unavailableReason(nullptr).empty(),"Recursive Beek generation and missing models stay excluded");

    engine::Module fixture;
    fixture.config(1,2,2,0);
    fixture.configInput(0,"Signal");fixture.configInput(1,"Gate");
    fixture.configOutput(0,"Mix");fixture.configOutput(1,"Aux");
    fixture.configParam(0,0.f,1.f,.5f,"Level");
    candidate.tagIds={tag::findId("Envelope generator")};
    beekapoo_patch::Spec explicitRules;
    explicitRules.outputs={{1,{{{0}}},1}};
    explicitRules.modulationInputs={{1}};
    explicitRules.inputRules={{0},{1}};
    auto explicitSpec=generated::describeModel(&candidate,&fixture,&explicitRules);
    require(explicitSpec.outputs.size()==1&&explicitSpec.outputs[0].port==1&&explicitSpec.outputs[0].priority==1&&explicitSpec.outputs[0].requirements[0].anyOf==std::vector<int>{0},"Explicit output rules override misleading names and tags");
    require(explicitSpec.modulationInputs.size()==1&&explicitSpec.modulationInputs[0].id==1&&explicitSpec.modulationInputs[0].prerequisites.empty(),"Explicit input candidates must not acquire guessed dependencies");
    require(explicitSpec.parameters.size()==1&&explicitSpec.parameters[0].prerequisites.empty(),"Port-label guesses must not leak into parameter eligibility for a JSON-defined model");
    auto fallback=generated::describeModel(&candidate,&fixture,nullptr);
    require(fallback.outputs.size()==2&&fallback.outputs[0].priority==1&&fallback.outputs[0].requirements[0].anyOf==std::vector<int>{1},"Unspecified models retain the existing label/tag fallback");
  }
  auto path=output+"/runtime/module-set-store-test.json";
  system::remove(path);
  ModuleSets saved(path);
  require(saved.find("fundamental")&&saved.find("fundamental")->modules.size()==8,"Fresh sets must contain the eight established Fundamental defaults");
  require(saved.find("default")&&saved.find("default")->name=="Default"&&saved.find("default")->modules==saved.find("fundamental")->modules&&saved.defaultId=="default","Read-only Default must contain the original eight modules and be the fresh installation default");
  require(!saved.remove("default"),"Built-in Default cannot be deleted");
  require(saved.find("everything") && saved.find("everything")->modules.empty() && ModuleSets::isReadOnly("everything"),"Everything is a read-only dynamic built-in");
  require(!saved.remove("everything") && saved.add(true,"everything").empty(),"Everything cannot be deleted or copied as an empty explicit set");
  saved.defaultId="everything";require(saved.save(),"Everything can be the saved default");
  ModuleSets everythingReloaded(path);
  require(everythingReloaded.defaultId=="everything" && everythingReloaded.find("everything"),"Everything survives reload as a built-in ID");
  auto* savedJson=json_load_file(path.c_str(),0,nullptr);
  auto* savedEntries=json_object_get(savedJson,"sets");
  for(size_t i=0;i<json_array_size(savedEntries);++i)
    require(std::string(json_string_value(json_object_get(json_array_get(savedEntries,i),"id")))!="everything","Everything must not serialize installed membership");
  json_decref(savedJson);
  auto copy=saved.add(true,"fundamental");
  saved.find(copy)->name="A — two modules";
  saved.find(copy)->modules={{"Fundamental","VCO"},{"Fundamental","VCF"},{"NotInstalled","MissingModel"}};
  saved.find(copy)->positions[ {"Fundamental","VCO"} ]={120,380};
  saved.defaultId=copy;require(saved.save(),"Set preferences must save atomically");
  ModuleSets reopened(path);
  require(reopened.defaultId==copy&&reopened.find(copy)->name=="A — two modules"&&reopened.find(copy)->modules.size()==3,"Names, IDs, default and unavailable models must survive reload");
  require(reopened.find(copy)->positions.at({"Fundamental","VCO"})==std::make_pair(120.f,380.f),"Module positions must survive reload");
  auto positionedCopy=reopened.add(true,copy);
  require(reopened.find(positionedCopy)->positions==reopened.find(copy)->positions,"Duplicating a set must retain arrangement");
  require(reopened.find(copy)->modules.count({"NotInstalled","MissingModel"}),"Missing models must not be discarded from saved sets");
  reopened.find("fundamental")->modules.clear();reopened.save();
  ModuleSets edited(path);require(edited.find("fundamental")->modules.empty(),"An intentionally emptied Fundamental set must remain empty");
  require(!edited.remove("fundamental")&&edited.remove(copy)&&edited.defaultId=="default","Deleting the default must retain a usable default set ID");
  auto& sets=moduleSets();
  struct Restore { ModuleSets& target; ModuleSets previous; ~Restore(){target=previous;} } restore{sets,sets};
  system::remove(path+".session");
  sets=ModuleSets(path+".session");
  {
    // Limit the fixture registry; never instantiate arbitrary user plugins in a test.
    auto registry=plugin::plugins;
    DEFER({plugin::plugins=registry;});
    auto* fundamental=plugin::getPlugin("Fundamental");
    plugin::plugins={fundamental};
    generated::Catalog all("everything");
    require(all.error.empty() && all.models.size()>8,"Everything includes additional installed models beyond Default");
    for(auto* model:fundamental->models) {
      auto definition=generated::definitions().find({fundamental->slug,model->slug});
      bool eligible=generated::unavailableReason(model).empty() &&
        (definition==generated::definitions().end() || definition->second.randomGeneration);
      if(eligible)eligible=!generated::specFor(model).outputs.empty();
      require((std::find(all.models.begin(),all.models.end(),model)!=all.models.end())==eligible,"Everything uses the same JSON and fallback eligibility as explicit sets");
    }
    std::string error;
    auto* plan=generated::plan(5,nullptr,"everything",&error);
    require(plan,error.c_str());json_decref(plan);
    plugin::plugins.clear();generated::Catalog none("everything");
    require(none.models.empty()&&!none.error.empty(),"Everything resolves the current installed registry on every generation");
  }
  auto subset=sets.add(true,"fundamental");
  sets.find(subset)->name="A · VCO + VCF";
  sets.find(subset)->modules={{"Fundamental","VCO"},{"Fundamental","VCF"}};
  {
    auto* selected=plugin::getModel("Fundamental","VCO");
    struct RestoreMetadata {
      plugin::Model* model;bool hidden;std::list<int> tags;
      ~RestoreMetadata(){model->hidden=hidden;model->tagIds=tags;}
    } metadata{selected,selected->hidden,selected->tagIds};
    selected->hidden=true;
    selected->tagIds={tag::findId("MIDI"),tag::findId("External"),tag::findId("Blank")};
    generated::Catalog allowed(subset);
    require(std::find(allowed.models.begin(),allowed.models.end(),selected)==allowed.models.end(),"Hidden models must be excluded from the actual generation catalog");
    selected->hidden=false;generated::Catalog visible(subset);require(std::find(visible.models.begin(),visible.models.end(),selected)!=visible.models.end(),"Visible MIDI/External/Blank metadata must not override the selected pool");
  }
  auto other=sets.add(true,subset);sets.find(other)->name="B · wavetable";
  sets.find(other)->modules={{"Fundamental","VCO2"},{"Fundamental","VCF"}};
  auto empty=sets.add(false);sets.find(empty)->name="Empty";
  sets.defaultId=subset;
  beekapoo::Module first,second;
  require(first.getGenerationSet()==subset&&second.getGenerationSet()==subset,"New modules use the global default");
  first.setGenerationSet(other);
  require(second.getGenerationSet()==subset,"Selecting a set is per module");
  auto* data=first.dataToJson();second.dataFromJson(data);json_decref(data);
  require(second.getGenerationSet()==other,"Selected set must survive patch/preset serialization");
  data=json_object();second.dataFromJson(data);json_decref(data);
  require(second.getGenerationSet()=="fundamental","Old patches retain the Fundamental selection, independent of the current default");
  for(const auto& id:{subset,other})for(int i=0;i<12;++i) {
    std::string error;
    auto* plan=generated::plan(5,nullptr,id,&error);
    require(plan,error.c_str());
    auto* modules=json_object_get(json_object_get(plan,"contents"),"modules");
    for(size_t n=0;n<json_array_size(modules);++n) {
      auto* node=json_array_get(modules,n);
      ModuleKey key{json_string_value(json_object_get(node,"plugin")),json_string_value(json_object_get(node,"model"))};
      require(sets.find(id)->modules.count(key),"Every generated model must be in the selected pool, including best-effort models");
    }
    json_decref(plan);
  }
  require(!generated::plan(4,nullptr,empty)&&!generated::plan(4,nullptr,"missing-id"),"Empty or deleted sets must fail without falling back to unrelated models");
  auto* owner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec()));
  auto* m=owner->getModule<beekapoo::Module>();
  require(owner->generateDefaultPatch(4),"Selected default must generate on a new module");
  require(m->getGenerationSet()==subset,"Generating content must preserve selected set");
  m->setGenerationSet(empty);
  auto ids=APP->engine->getModuleIds();auto cables=APP->engine->getCableIds();
  require(!owner->regeneratePatch()&&ids==APP->engine->getModuleIds()&&cables==APP->engine->getCableIds(),"Failed generation must leave the running patch and cable identities intact");
  auto growth=sets.add(false);sets.find(growth)->name="Growth filter";sets.find(growth)->modules={{"Fundamental","Delay"}};
  m->setGenerationSet(growth);
  auto before=owner->members.size();
  std::set<int64_t> originals;for(const auto& member:owner->members)originals.insert(member.id);
  for(int i=0;i<24 && owner->members.size()==before;++i)owner->growPatch();
  require(owner->members.size()>before,"Growth must be able to insert a selected non-VCA processor");
  for(const auto& member:owner->members)if(!originals.count(member.id))
    require(owner->find(member.id)->model->slug=="Delay","Growth must never insert a module outside the selected set");
  APP->history->undo();require(owner->members.size()==before,"Growth undo must remove the inserted module");
  APP->history->redo();require(owner->members.size()==before+1,"Growth redo must restore membership");
  m->setGenerationSet(subset);
  require(sets.save(),"Fixture starts with saved module sets");
  owner->editSubpatch();
  static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->setsButton->action();
  auto* editor=dynamic_cast<ModuleSetEditor*>(owner->moduleSetEditor.get());
  require(editor&&editor->brand=="Fundamental","Module sets must open from Edit with Fundamental selected");
  auto click=[&](ModuleSetEditor::Row* row) {
    widget::EventContext context;widget::Widget::ButtonEvent e;
    e.context=&context;e.action=GLFW_PRESS;e.button=GLFW_MOUSE_BUTTON_LEFT;row->onButton(e);
    require(e.isConsumed(),"Set row click must not reach Rack underneath");
  };
  auto readStore=[&] { std::ifstream file(sets.path);return std::string(std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()); };
  const auto originalStore=readStore();
  require(!editor->hasChanges()&&!editor->saveButton->enabled(),"Saved set starts clean with Save disabled");
  require(editor->setAnnotation(subset).find("Active")!=std::string::npos,"Dropdown explicitly names the active set");
  editor->choose("everything");editor->step();
  require(m->getGenerationSet()=="everything" && editor->setAnnotation("everything").find("Active")!=std::string::npos,"Choosing Everything immediately activates it for this Beek");
  auto* everythingData=m->dataToJson();
  beekapoo::Module restoredEverything;restoredEverything.dataFromJson(everythingData);json_decref(everythingData);
  require(restoredEverything.getGenerationSet()=="everything","Everything selection survives Beek serialization");
  require(editor->cards.empty() && editor->models->container->children.empty(),"Everything must construct no module previews, even in the hidden picker");
  for(auto* control:editor->collectionControls)require(!control->visible,"Everything hides collection and zoom controls");
  require(!editor->hasChanges(),"Selecting Everything does not dirty saved sets");
  editor->renameSet("Renamed");editor->deleteSet();editor->chooseSet(true,"Copy");editor->toggleModel({"Fundamental","Delay"});
  require(editor->selectedId()=="everything" && editor->current()->name=="Everything" && editor->current()->modules.empty()&&!editor->hasChanges(),"Everything cannot be modified through editor actions");
  auto* everythingParent=editor->parent;everythingParent->removeChild(editor);
  capture(editor,output+"/module-sets-everything.png",1,false);
  everythingParent->addChild(editor);
  editor->undo();editor->step();
  require(editor->selectedId()==subset && !editor->cards.empty() && !editor->models->container->children.empty(),"Undo Everything restores normal picker and collection previews");
  for(auto* control:editor->collectionControls)require(control->visible,"Normal sets restore collection controls");
  auto engineIds=APP->engine->getModuleIds(), cableIds=APP->engine->getCableIds();
  std::string historyName=APP->history->getUndoName();
  std::map<int64_t,std::vector<float>> liveValues;
  for(auto id:engineIds) {auto* module=APP->engine->getModule(id);for(auto& p:module->params)liveValues[id].push_back(p.getValue());}
  auto isolation=[&] {
    require(APP->engine->getModuleIds()==engineIds&&APP->engine->getCableIds()==cableIds,"Editing a set must never add/remove live modules or cables");
    for(auto id:engineIds) {auto* module=APP->engine->getModule(id);for(size_t i=0;i<module->params.size();++i)require(module->params[i].getValue()==liveValues[id][i],"Preview interaction must not affect live parameters");}
  };
  ModuleKey delay{"Fundamental","Delay"};
  auto pickerFor=[&](const ModuleKey& key) -> ModuleSetEditor::Card* {
    for(auto* w:editor->models->container->children)if(auto* c=dynamic_cast<ModuleSetEditor::Card*>(w))if(c->key==key)return c;
    return nullptr;
  };
  auto clickCard=[&](ModuleSetEditor::Card* card) {
    require(card,"Module card must exist");
    widget::EventContext context;widget::Widget::ButtonEvent e;e.context=&context;e.button=GLFW_MOUSE_BUTTON_LEFT;e.action=GLFW_PRESS;e.mods=0;
    card->onButton(e);require(e.isConsumed(),"Card click must not reach the live patch");editor->step();
  };
  auto checkFit=[&] {
    for(auto* c:editor->cards) {
      require(c->box.pos.x>=0&&c->box.pos.y>=0&&c->box.getRight()*editor->rackScale<=editor->rackScroll->box.size.x+.1f&&c->box.getBottom()*editor->rackScale<=editor->rackScroll->box.size.y+.1f,"All chosen previews must fit on the right");
      for(auto* other:editor->cards)if(other!=c)require(!c->box.intersects(other->box),"Automatically placed previews must not overlap");
    }
  };
  auto renderHover = [&](ModuleSetEditor::Card* card, const char* filename) {
    require(card, "Hover preview requires a module card");
    auto* parent = card->parent;
    auto pos = card->box.pos;
    parent->removeChild(card);
    card->box.pos = Vec();
    APP->event->setHoveredWidget(card);
    capture(card, output + filename, scale, false);
    APP->event->setHoveredWidget(nullptr);
    card->box.pos = pos;
    parent->addChild(card);
  };
  renderHover(pickerFor(delay), "/module-set-hover-add.png");
  clickCard(pickerFor(delay));require(editor->findCard(delay),"Click on the left must add a module immediately");
  renderHover(editor->findCard(delay), "/module-set-hover-remove.png");
  require(editor->hasChanges()&&editor->setChanged(subset)&&editor->saveButton->enabled(),"Membership edit marks the draft unsaved");
  require(!sets.find(subset)->modules.count(delay)&&readStore()==originalStore,"Unsaved membership stays out of live sets and disk");
  editor->undo();require(!editor->hasChanges(),"Undo back to saved contents clears the unsaved indicator");editor->redo();editor->step();
  auto* card=editor->findCard(delay);require(card->preview&&!card->preview->module,"Previews must remain null-module widgets");
  for(auto* port:card->preview->getPorts())require(port->visible,"Full browser previews must retain their ports");
  auto position=card->box.pos;
  widget::EventContext dragContext;widget::Widget::DragMoveEvent drag;drag.context=&dragContext;drag.mouseDelta=Vec(200,380);card->onDragMove(drag);
  require(card->box.pos==position,"Cards must not support manual reorganization");
  checkFit();
  clickCard(pickerFor(delay));require(!editor->findCard(delay),"Second left click must remove the module");
  editor->undo();editor->step();require(editor->findCard(delay),"Undo restores removed membership");
  editor->redo();editor->step();require(!editor->findCard(delay),"Redo repeats removal");
  clickCard(pickerFor(delay));clickCard(editor->findCard(delay));
  require(!editor->findCard(delay),"Click on the right must remove the module");
  widget::EventContext keyContext;widget::Widget::HoverKeyEvent undoKey;undoKey.context=&keyContext;undoKey.action=GLFW_PRESS;undoKey.key=GLFW_KEY_Z;undoKey.mods=RACK_MOD_CTRL;
  editor->onHoverKey(undoKey);editor->step();require(editor->findCard(delay),"Mod+Z restores right-side removal");
  widget::EventContext redoContext;undoKey.context=&redoContext;undoKey.mods=RACK_MOD_CTRL|GLFW_MOD_SHIFT;
  editor->onHoverKey(undoKey);editor->step();require(!editor->findCard(delay),"Mod+Shift+Z repeats removal");
  require(historyName==APP->history->getUndoName(),"Set edits must not enter patch history");
  editor->models->step();
  widget::EventContext wheelContext;widget::Widget::HoverScrollEvent wheel;wheel.context=&wheelContext;wheel.pos=Vec(50,50);wheel.scrollDelta=Vec(0,-100);
  editor->models->onHoverScroll(wheel);require(editor->models->offset.y>0,"Wheel over previews must scroll the picker");auto scrollBefore=editor->models->offset;
  clickCard(pickerFor(delay));require(editor->models->offset==scrollBefore,"Toggling membership must retain picker scroll");
  clickCard(pickerFor(delay));editor->models->offset=Vec();
  isolation();
  editor->choose(other);editor->step();
  require(m->getGenerationSet()==other,"Choosing a set applies it immediately to this Beek");
  editor->undo();require(m->getGenerationSet()==subset&&editor->selectedId()==subset,"Editor Undo restores both chosen set and selection");
  editor->redo();require(m->getGenerationSet()==other&&editor->selectedId()==other,"Editor Redo restores the active set");
  click(editor->defaultRow);require(editor->setAnnotation(other).find("Default")!=std::string::npos && editor->setAnnotation(subset).find("Default")==std::string::npos,"Dropdown marks only the default set");require(editor->draft.defaultId==other&&sets.defaultId==subset,"Default checkbox changes only the unsaved draft");
  beekapoo::Module next;require(next.getGenerationSet()==subset,"Unsaved default must not affect new modules");
  editor->renameSet("B · wavetable + filter");
  require(sets.find(other)->name=="B · wavetable"&&editor->setChanged(other),"Rename stays in draft until Save");
  editor->undo();editor->step();require(editor->current()->name=="B · wavetable","Undo must refresh the displayed name");
  editor->redo();editor->step();require(editor->current()->name=="B · wavetable + filter","Redo must restore the displayed name");
  editor->change([&]{editor->current()->modules.insert({"NotInstalled","MissingModel"});});editor->step();
  auto* missing=editor->findCard({"NotInstalled","MissingModel"});require(missing&&!missing->preview,"Unavailable models remain editable placeholders");
  editor->undo();editor->step();isolation();
  require(readStore()==originalStore,"Membership, rename, defaults and undo/redo never autosave");
  require(editor->saveChanges()&&!editor->hasChanges(),"Save commits the draft and clears unsaved state");
  require(sets.defaultId==other&&sets.find(other)->name=="B · wavetable + filter","Save publishes the name and default");
  ModuleSets committed(sets.path);require(committed.defaultId==other&&committed.find(other)->name==sets.find(other)->name,"Saved edits survive reload");
  editor->renameSet("Unsaved rename");
  auto savedPath=sets.path;sets.path=output+"/missing-parent/sets.json";
  require(!editor->saveChanges()&&editor->hasChanges()&&sets.find(other)->name!="Unsaved rename","Failed save keeps the draft dirty and global sets untouched");
  sets.path=savedPath;editor->undo();require(!editor->hasChanges(),"Undo failed-save edit returns to saved state");
  auto sceneBox=APP->scene->box;
  for (Vec size : {Vec(480,360), Vec(1440,900), Vec(900,1200)}) {
    APP->scene->box.size=size;editor->step();
    require(std::abs(editor->zoom->box.pos.x-12)<.01f &&
                std::abs(editor->zoom->box.pos.y-12)<.01f &&
                std::abs(size.x-editor->zoom->box.getRight()-12)<.01f &&
                std::abs(size.y-editor->zoom->box.getBottom()-12)<.01f,
            "Set editor must fill the window with equal 12-pixel margins on every side");
    checkFit();
  }
  APP->scene->box=sceneBox;
  editor->choose("default");editor->search->setText("");editor->step();
  auto standard=editor->current()->modules;auto undoCount=editor->editCursor;
  clickCard(pickerFor({"Fundamental","Delay"}));
  clickCard(editor->findCard({"Fundamental","VCO"}));
  editor->addModel({"Fundamental","VCO2"});editor->deleteSet();editor->renameSet("Changed");
  require(editor->current()->modules==standard&&editor->current()->name=="Default"&&editor->editCursor==undoCount,"Default rejects adding, removing, renaming and deleting without pushing undo entries");
  require(!editor->renameSetButton->enabled()&&!editor->deleteSetButton->enabled(),"Read-only set disables rename/delete without moving toolbar actions");
  editor->chooseSet(true,"Default copy");auto copyId=editor->selectedId();editor->step();require(m->getGenerationSet()=="default"&&!sets.find(copyId),"New copy stays private until Save");require(!editor->readOnly()&&editor->current()->modules==standard,"Duplicate Default makes an editable copy");
  clickCard(editor->findCard({"Fundamental","VCO"}));require(editor->current()->modules.size()==standard.size()-1,"Duplicate membership is editable");
  editor->undo();editor->step();require(editor->current()->modules==standard,"Undo restores editable duplicate membership");
  require(sets.find("default")->modules==standard,"Editing a copy must leave Default intact");
  ModuleSets disk(sets.path);require(disk.find("default")->modules==standard,"Read-only Default survives saving and reloading other sets");
  editor->choose("default");editor->step();
  require(editor->hint.find("No available")==std::string::npos,"Switching sets must clear stale generation errors");
  editor->fitRack();
  checkFit();
  const float fitScale=editor->rackScale;
  editor->zoomInButton->action();editor->step();
  require(std::abs(editor->rackScale-fitScale*1.25f)<.001f,"Zoom in must enlarge module previews");
  for(auto* c:editor->cards)require(c->box.getRight()*editor->rackScale<=editor->rackZoom->box.size.x+.1f && c->box.getBottom()*editor->rackScale<=editor->rackZoom->box.size.y+.1f,"Zoomed previews must remain reachable by scrolling");
  editor->zoomOutButton->action();editor->step();
  require(std::abs(editor->rackScale-fitScale)<.001f,"Zoom out must reverse zoom in");
  editor->zoomInButton->action();editor->zoomFitButton->action();editor->step();checkFit();isolation();
  require(editor->rackZoomFactor==1.f && std::abs(editor->rackScale-fitScale)<.001f,"Fit must restore automatic sizing without editing the module set");
  require(editor->panel->box.size.y>=360,"Editor keeps useful content height without shrinking text to fit a fixed 900-pixel canvas");
  require(editor->buttons.front()->text=="Done"&&editor->buttons.front()->box.pos.x==16,"Done belongs at the top left");
  editor->choose(copyId);require(editor->saveChanges(),"Save publishes the new copy");
  editor->toggleModel({"Fundamental","Delay"});editor->step();
  require(editor->setAnnotation(copyId).find("Active")!=std::string::npos&&editor->setAnnotation(copyId).find("Unsaved")!=std::string::npos,"Active and Unsaved are independent dropdown indicators");
  require(editor->setButton->labelFont()==APP->window->uiFont,"Editor controls use Rack's UI font");
  struct DrawProbe : widget::Widget {
    int base=0,light=0;
    void draw(const DrawArgs&) override {++base;}
    void drawLayer(const DrawArgs&,int layer) override {if(layer==1)++light;}
  };
  auto* drawProbe=new DrawProbe;drawProbe->box.size=Vec(10,10);editor->cards.front()->preview->addChild(drawProbe);
  // A fresh capture of the complete browser previews, including display layers.
  APP->scene->box.size=Vec(1440,900);
  editor->step();
  auto* editorParent=editor->parent;editorParent->removeChild(editor);
  capture(editor,output+"/module-sets-window.png",1,false);
  editorParent->addChild(editor);
  require(editor->zoom->getZoom()==1.f,"Normal-width editor renders its controls at native scale");
  editor->showSetMenu();
  auto* dropdown = dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
  require(dropdown && dropdown != editor, "Set selector opens a native dropdown");
  dropdown->step();
  capture(APP->scene,output+"/module-sets-dropdown.png",1,false);
  APP->scene->removeChild(dropdown);delete dropdown;
  auto pos=editor->panel->box.pos;auto* panelParent=editor->panel->parent;panelParent->removeChild(editor->panel);editor->panel->box.pos=Vec();
  capture(editor->panel,output+"/module-sets.png",scale,false);editor->panel->box.pos=pos;panelParent->addChild(editor->panel);
  require(drawProbe->base>0&&drawProbe->light==drawProbe->base,"Browser display layer must render exactly once, not double-draw text or lights");
  // A larger collection must also fit, then render another set without changing the patch.
  editor->chooseSet(false, "Oscillators + modulation");
  auto createdId=editor->selectedId();editor->undo();require(!editor->draft.find(createdId)&&sets.find(m->getGenerationSet()),"Undo New removes the draft and retains a saved active set");
  editor->redo();require(editor->selectedId()==createdId&&editor->draft.find(createdId)&&!sets.find(createdId),"Redo New restores the same private draft");
  editor->deleteSet();require(!editor->draft.find(createdId)&&sets.find(m->getGenerationSet()),"Deleting a draft retains a valid active set");
  editor->undo();require(editor->draft.find(createdId)&&!sets.find(createdId),"Undo Delete restores the unsaved set");
  for(const auto& slug:{"VCO","VCO2","LFO","Noise","ADSR","Delay","VCF","VCA","8vert","Mixer","SequentialSwitch1","SequentialSwitch2"}) {
    auto* model=plugin::getModel("Fundamental",slug);
    if(model&&generated::unavailableReason(model).empty())editor->addModel({"Fundamental",slug});
  }
  bool previousDark=settings::preferDarkPanels;settings::preferDarkPanels=true;
  editor->rackDirty=editor->dirty=true;editor->step();checkFit();isolation();
  pos=editor->panel->box.pos;panelParent->removeChild(editor->panel);editor->panel->box.pos=Vec();
  capture(editor->panel,output+"/module-sets-expanded.png",scale,false);editor->panel->box.pos=pos;panelParent->addChild(editor->panel);
  settings::preferDarkPanels=previousDark;
  APP->scene->box=sceneBox;editor->step();
  editor->search->setText("VC");editor->step();require(!editor->models->container->children.empty(),"Search should retain matching module names");
  widget::EventContext context;widget::Widget::HoverKeyEvent key;key.context=&context;key.action=GLFW_PRESS;key.key=GLFW_KEY_ESCAPE;key.mods=0;key.pos=Vec();
  editor->onHoverKey(key);
  require(!editor->closed&&editor->closePrompt,"Escape with unsaved changes must ask before discarding");
  auto* prompt=editor->closePrompt.get();APP->scene->removeChild(prompt);delete prompt;
  require(editor->hasChanges(),"Canceling close preserves drafts");
  require(editor->saveChanges()&&m->getGenerationSet()==createdId&&!editor->hasChanges(),"Saving a new set makes it active");
  editor->onHoverKey(key);
  require(editor->closed&&owner->editSession,"Escape must close sets without exiting Subpatch editing");
  auto finalChoice=m->getGenerationSet();APP->history->undo();require(m->getGenerationSet()==subset,"Closing the editor records the final choice as one Rack undo action");APP->history->redo();require(m->getGenerationSet()==finalChoice,"Rack Redo restores the final choice");
  editor->parent->removeChild(editor);delete editor;
  owner->editModuleSets();auto* discardEditor=dynamic_cast<ModuleSetEditor*>(owner->moduleSetEditor.get());discardEditor->step();
  auto baseline=readStore();auto savedName=discardEditor->current()->name;
  discardEditor->renameSet("Do not save");discardEditor->close(true);
  require(readStore()==baseline&&sets.find(createdId)->name==savedName,"Discard closes without changing saved sets");
  discardEditor->parent->removeChild(discardEditor);delete discardEditor;
  static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->finish(true);
  rack->clear();APP->history->clear();
  auto envelope=sets.add(false);sets.find(envelope)->modules={{"Fundamental","ADSR"}};
  auto* lfo=add(plugin::getModel("Fundamental","LFO"),Vec());
  auto* envelopeOwner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec(300,0)));
  rack->select(lfo,true);envelopeOwner->collapse();
  envelopeOwner->getModule<beekapoo::Module>()->setGenerationSet(envelope);
  require(envelopeOwner->growPatch()&&envelopeOwner->members.size()==2,"Grow must connect required inputs when adding a module without an existing insertion cable");
  for(const auto& member:envelopeOwner->members)if(member.id!=lfo->module->id) {
    auto* w=envelopeOwner->find(member.id);
    require(w->model->slug=="ADSR","Envelope-only pool must add an envelope");
    auto wires=rack->getCompleteCablesOnPort(w->getInput(4));
    require(wires.size()==1&&wires.front()->cable->outputModule==lfo->module,"Added envelope must receive an existing output at its required input, without signal typing");
  }
  rack->clear();APP->history->clear();
  std::puts("Module sets: disk persistence, defaults, per-module selection, generation, inference, growth, undo and editor interactions passed");
}
