#pragma once
// Engine slots are not necessarily physical jacks. This fixture deliberately
// reserves port zero, and can remove a real jack when loading saved state.
namespace beekapoofixture {
static unsigned inspectionConstructions = 0;
struct ReservedPorts : engine::Module {
  bool omitInput = false, omitOutput = false, panelReady = false;
  json_t* dataToJson() override {
    if (!panelReady) throw std::runtime_error("Cannot serialize a module before its panel exists");
    return json_pack("{s:b,s:b}","omitInput",omitInput,"omitOutput",omitOutput);
  }
  ReservedPorts() {
    ++inspectionConstructions;
    config(1, 3, 3, 0);
    configParam(0, 0.f, 1.f, .4f, "Level");
    configInput(0, "Signal"); // obsolete, still allocated by the engine
    configInput(1, "A"); configInput(2, "B");
    configOutput(0, "Out"); // obsolete, still allocated by the engine
    configOutput(1, "A"); configOutput(2, "B");
  }
  void dataFromJson(json_t* data) override {
    omitInput = json_is_true(json_object_get(data, "omitInput"));
    omitOutput = json_is_true(json_object_get(data, "omitOutput"));
  }
};
struct ReservedPortsFace : app::ModuleWidget {
  ReservedPortsFace(ReservedPorts* m) {
    setModule(m);box.size=Vec(90,380);
    if(m)m->panelReady=true;
    addParam(createParam<SmallKnob>(Vec(30,20),m,0));
    for(int i=1;i<3;++i) {
      if(!m||!m->omitInput)addInput(createInput<JackSmallPointingDown>(Vec(10,80+i*40),m,i));
      if(!m||!m->omitOutput)addOutput(createOutput<JackSmallPointingUp>(Vec(50,80+i*40),m,i));
    }
  }
};
}
template<class Add,class Require>
void testBeekGenerationPorts(Add add,Require require) {
  using namespace beekapoo;
  auto* rack=APP->scene->rack;
  auto* model=createModel<beekapoofixture::ReservedPorts,beekapoofixture::ReservedPortsFace>("reserved-port-fixture");
  pluginInstance->addModel(model);
  auto sets=moduleSets();
  DEFER({rack->clear();APP->history->clear();moduleSets()=sets;pluginInstance->models.remove(model);delete model;});
  // Everything samples before constructing modules, including on a cold cache.
  std::vector<plugin::Model*> inspectionModels;
  for (int i=0;i<64;++i) {
    auto* candidate=createModel<beekapoofixture::ReservedPorts,beekapoofixture::ReservedPortsFace>("inspection-budget-"+std::to_string(i));
    pluginInstance->addModel(candidate); inspectionModels.push_back(candidate);
  }
  DEFER({for(auto* candidate:inspectionModels){pluginInstance->models.remove(candidate);delete candidate;}});
  beekapoofixture::inspectionConstructions=0;
  generated::Catalog bounded("everything",false,7);
  require(bounded.specs.size()<=7 && beekapoofixture::inspectionConstructions<=7,
      "Everything must bound cold constructor inspections before loading candidates");
  auto id=moduleSets().add(false,"",false);
  moduleSets().find(id)->modules={{model->plugin->slug,model->slug}};
  const auto& raw=generated::specFor(model);
  require(raw.outputs.front().port==0,"Regression fixture must include engine slots absent from the panel");
  const auto& usable=generated::panelSpecFor(model);
  require(usable.outputs.size()==2&&usable.outputs.front().port==1&&usable.outputs.front().requirements.front().anyOf==std::vector<int>{1},"Fallback must choose the first actual input, not reserved input zero");
  auto* owner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec()));
  owner->getModule<beekapoo::Module>()->setGenerationSet(id);
  require(owner->generateDefaultPatch(3),"Generator must import a patch containing reserved engine slots");
  for(int trial=0;trial<20;++trial)require(owner->regeneratePatch(),"Repeated generation must use only real jacks");
  for(auto* cable:rack->getCompleteCables())require(cable->cable->inputId>0&&cable->cable->outputId>0,"No generated cable may address a reserved slot");
  for(int failure=0;failure<4;++failure) {
    auto* root=generated::plan(3,nullptr,id);
    require(root,"Reserved-port fixture must plan a connected graph");
    auto* contents=json_object_get(root,"contents");
    auto* cables=json_object_get(contents,"cables");
    // Preserve several valid staged cables, plus a stack and a loopback,
    // before the final bad endpoint forces rollback.
    auto* valid=json_array_get(cables,0);
    auto* stack=json_deep_copy(valid);json_object_set_new(stack,"id",json_integer(900));json_array_append_new(cables,stack);
    auto* loop=json_deep_copy(valid);json_object_set_new(loop,"id",json_integer(901));
    json_object_set(loop,"outputModuleId",json_object_get(loop,"inputModuleId"));json_array_append_new(cables,loop);
    auto* broken=json_deep_copy(valid);json_object_set_new(broken,"id",json_integer(902));
    if(failure<2)json_object_set_new(broken,failure==0?"inputId":"outputId",json_integer(0));
    else {
      auto source=json_integer_value(json_object_get(broken,failure==2?"inputModuleId":"outputModuleId"));
      auto* nodes=json_object_get(contents,"modules");
      for(size_t i=0;i<json_array_size(nodes);++i) {
        auto* node=json_array_get(nodes,i);
        if(json_integer_value(json_object_get(node,"sourceId"))==source)
          json_object_set_new(node,"data",json_pack("{s:b}",failure==2?"omitInput":"omitOutput",true));
      }
    }
    json_array_append_new(cables,broken);
    auto ids=APP->engine->getModuleIds(),wires=APP->engine->getCableIds();
    auto* before=owner->toJson();auto history=APP->history->actionIndex;
    history::ModuleChange change;change.moduleId=owner->module->id;change.oldModuleJ=json_incref(before);
    require(!owner->importContents(root,"",-1,&change),"Unavailable jack must reject import without terminating Rack");
    auto* after=owner->toJson();
    require(json_equal(before,after)&&ids==APP->engine->getModuleIds()&&wires==APP->engine->getCableIds()&&history==APP->history->actionIndex,"Failed replacement must preserve the original patch, parameters, cables and history");
    json_decref(before);json_decref(after);json_decref(root);
  }
  std::fprintf(stderr,"Generation ports: reserved slots, repeat generation and missing-jack rollback passed\n");
}

// Optional local stress run against the user's installed binaries, isolated
// from their running Rack and patch. No audio device or user patch is opened.
template<class Add,class Require>
void testBeekEverythingStress(const std::string& output,Add add,Require require,int count) {
  using namespace beekapoo;
  // Real Rack has MIDI drivers; the renderer normally has none. Supply a
  // device-free driver so third-party MIDI widgets can query a driver name.
  struct SilentMidiDriver : midi::Driver {
    std::string getName() override { return "Preview (no devices)"; }
  };
  bool ownMidiDriver=midi::getDriverIds().empty();
  if(ownMidiDriver)midi::addDriver(0,new SilentMidiDriver);
  DEFER({if(ownMidiDriver)midi::destroy();});
  struct Loaded { plugin::Plugin* plugin; void* library; };
  std::vector<Loaded> loaded;
  auto& sets=moduleSets();auto originalSets=sets;
  DEFER({
    APP->scene->rack->clear();APP->history->clear();sets=originalSets;
    for(auto it=loaded.rbegin();it!=loaded.rend();++it) {
      plugin::plugins.erase(std::find(plugin::plugins.begin(),plugin::plugins.end(),it->plugin));
      delete it->plugin;dlclose(it->library);
    }
  });
  const char* jooperPath=std::getenv("BEEKAPOO_JOOPER_PLUGIN_DIR");
  std::vector<std::string> testPlugins={"Bogaudio","AudibleInstruments","Stoermelder-P1"};
  if(jooperPath)testPlugins.push_back("NYSTHI");
  for(const auto& slug:testPlugins) {
    auto path=slug=="NYSTHI"?std::string(jooperPath):asset::system(std::string("plugins/")+slug);
    auto binary=asset::plugin(pluginInstance,std::string("build/integration/")+slug+"-stress.dylib");
    void* library=dlopen(binary.c_str(),RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
    if(!library)throw std::runtime_error(dlerror());
    auto* plugin=new plugin::Plugin;plugin->path=path;
    loaded.push_back({plugin,library});plugin::plugins.push_back(plugin);
    auto init=reinterpret_cast<void(*)(plugin::Plugin*)>(dlsym(library,"init"));
    require(init,"Stress plugin must export init");
    auto* manifest=json_load_file((path+"/plugin.json").c_str(),0,nullptr);
    require(manifest,"Stress plugin manifest must load");
    plugin->fromJson(manifest);init(plugin);plugin->modulesFromJson(json_object_get(manifest,"modules"));json_decref(manifest);
  }
  auto* owner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec()));
  std::string testSet="everything";
  if(jooperPath) {
    testSet=sets.add(false,"",false);
    sets.find(testSet)->modules={{"NYSTHI","Jooper"}};
  }
  owner->getModule<beekapoo::Module>()->setGenerationSet(testSet);
  require(owner->generateDefaultPatch(4),"Everything must create a real patch with installed plugins");
  for(int i=0;i<count;++i) {
    require(owner->regeneratePatch(),owner->status.c_str());owner->step();
    for(auto* cw:APP->scene->rack->getCompleteCables())
      require(cw->inputPort&&cw->outputPort&&cw->inputPort->module==cw->cable->inputModule&&cw->outputPort->module==cw->cable->outputModule,"Stress cables must resolve to their real endpoints");
    APP->history->clear();
    if(i%25==0)std::fprintf(stderr,"Everything installed-plugin stress: %d/%d replacements\n",i+1,count);
  }
  if(jooperPath)std::fprintf(stderr,"Jooper: %d replacements with the installed NYSTHI binary passed\n",count);
  renderGeneratedBeekRow(owner,output+"/everything-tested-patch.png",1.f);
  std::fprintf(stderr,"Everything installed-plugin stress: %d replacements passed\n",count);
}
