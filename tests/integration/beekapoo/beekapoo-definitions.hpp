#pragma once
// Exercise runtime JSON against real installed Fundamental modules, not just
// the standalone planner's generated test fixture.
template<class Require>
void testBeekDefinitions(Require require) {
  using namespace beekapoo;
  const auto& definitions = generated::definitions();
  require(std::count_if(definitions.begin(), definitions.end(), [](const beekapoo_definitions::Table::value_type& entry) {
    return entry.first.first == "Fundamental";
  }) == 26, "Expected the deliberately limited Fundamental definitions");
  require(!definitions.count({"Fundamental","Split"})&&!definitions.count({"Core","MIDIToCVInterface"}),"Uncertain and Core definitions must be omitted");
  for(const auto& entry:definitions) {
    if (entry.first.first != "Fundamental") continue;
    auto* model=plugin::getModel(entry.first.first,entry.first.second);
    require(model&&!model->hidden,"Every bundled definition must name an installed visible Fundamental model");
    std::unique_ptr<engine::Module> module(model->createModule());
    require(generated::validDefinition(entry.second,module.get()),("Invalid native IDs/ranges: "+entry.first.second).c_str());
    auto before=module->toJson();
    const auto& actual=generated::specFor(model,module.get());
    require(actual.explicitParameters&&actual.parameters.size()==entry.second.parameters.size(),"Explicit parameter inventories must not be extended by fallback guesses");
    auto after=module->toJson();
    require(json_equal(before,after),"Reading/exposing definitions must not initialize existing module state");
    json_decref(before);json_decref(after);
    for(const auto& range:actual.initial) for(int i=0;i<=100;++i) {
      float value=range.sample(float(i)/100);
      auto* q=module->getParamQuantity(range.param);
      require(std::isfinite(value)&&value>=q->getMinValue()&&value<=q->getMaxValue(),"Every sampled recipe value must fit the native parameter");
    }
  }
  {
    auto& sets=moduleSets();
    struct Restore{ModuleSets& target;ModuleSets old;~Restore(){target=old;}} restore{sets,sets};
    auto id=sets.add(false);sets.find(id)->modules={{"Fundamental","VCO"},{"Fundamental","Quantizer"}};
    std::set<std::string> scales;
    for(int attempt=0;attempt<12;++attempt){
      auto* patch=generated::plan(4,nullptr,id);require(patch,"Quantizer test pool must generate");
      auto* nodes=json_object_get(json_object_get(patch,"contents"),"modules");
      for(size_t i=0;i<json_array_size(nodes);++i){
        auto* node=json_array_get(nodes,i);
        if(std::string(json_string_value(json_object_get(node,"model")))!="Quantizer")continue;
        auto* notes=json_object_get(json_object_get(node,"data"),"enabledNotes");
        require(json_array_size(notes)==12,"Quantizer scale must serialize twelve notes");
        std::string pattern;int enabled=0;
        for(int n=0;n<12;++n){bool on=json_is_true(json_array_get(notes,n));enabled+=on;pattern+=on?'1':'0';}
        require(enabled>=3&&enabled<=9,"Quantizer must use a nonempty, nonchromatic randomized scale");scales.insert(pattern);
        std::unique_ptr<engine::Module> quantizer(plugin::getModel("Fundamental","Quantizer")->createModule());
        quantizer->fromJson(node);
        auto* data=quantizer->dataToJson();require(json_equal(notes,json_object_get(data,"enabledNotes")),"Quantizer scale must survive native save/load");json_decref(data);
        quantizer->inputs[0].setChannels(1);
        engine::Module::ProcessArgs args;args.sampleRate=48000;args.sampleTime=1.f/48000;args.frame=0;
        for(int n=-24;n<=24;++n){
          quantizer->inputs[0].setVoltage(n/24.f);quantizer->process(args);
          int note=(int(std::round(quantizer->outputs[0].getVoltage()*12))%12+12)%12;
          require(json_is_true(json_array_get(notes,note)),"Quantizer DSP must use its generated scale");
        }
      }
      json_decref(patch);
    }
    require(scales.size()>1,"Quantizer scales must vary between generated instances");
  }
  // Grow still sees exactly its pre-migration recipes and output inventories.
  for(const auto& old:beekapoo_growth::library()) {
    auto* model=plugin::getModel("Fundamental",old.slug);
    require(&generated::specFor(model,nullptr,true)==&old,"Grow must use the frozen existing catalog");
  }
  auto* delay=plugin::getModel("Fundamental","Delay");
  require(generated::specFor(delay).outputs.size()==2&&generated::specFor(delay,nullptr,true).outputs.size()==1,"New Wet output must not change Grow");
  auto* pulsesModel=plugin::getModel("Fundamental","Pulses");
  const auto& pulses=generated::specFor(pulsesModel);
  require(pulses.initial.empty()&&pulses.parameters.size()==10,"Pulses must expose its buttons without initializing them as held");
  for(int row=0;row<10;++row) {
    const auto& button=pulses.parameters[row];
    require(beekapoo_patch::controlUseful(button,[](int){return false;},[&](int out){return out==row||out==row+10;}),"Pulses button must match either output in its row");
    require(!beekapoo_patch::controlUseful(button,[](int){return false;},[&](int out){return out==(row+1)%10;}),"Unrelated Pulses buttons must not be offered for a used row");
  }
  std::unique_ptr<engine::Module> pulsesModule(pulsesModel->createModule());
  engine::Module::ProcessArgs args;args.sampleRate=48000;args.sampleTime=1.f/48000;args.frame=0;
  pulsesModule->process(args);
  pulsesModule->params[3].setValue(1);
  pulsesModule->process(args);
  require(pulsesModule->outputs[3].getVoltage()>5&&pulsesModule->outputs[13].getVoltage()>5,"Exposed Pulses push must produce both trigger and gate");
  auto* root=json_load_file(asset::plugin(pluginInstance,"res/Beekapoo/patch-rules/Fundamental.json").c_str(),0,nullptr);
  require(root,"Definition test must read the actual bundled JSON");
  auto* vco=json_object_get(json_object_get(root,"modules"),"VCO");
  auto* params=json_object_get(vco,"parameters");
  auto* freq=json_object_get(params,"2");
  json_object_set_new(freq,"initial",json_pack("{s:[[f,f],[f,f]],s:[[i]]}","ranges",-24.,-12.,0.,12.,"requiresInputs",1));
  auto parsed=beekapoo_definitions::parse(root);
  const auto& mixInputs=parsed.at({"Fundamental","VCMixer"}).modulationInputs;
  require(std::any_of(mixInputs.begin(),mixInputs.end(),[](const beekapoo_patch::Control& c){return c.id==5;}),"Optional mixer CV1 must remain eligible for exposure");
  const auto& ranges=parsed.at({"Fundamental","VCO"}).initial;
  auto it=std::find_if(ranges.begin(),ranges.end(),[](const beekapoo_patch::Range& r){return r.param==2;});
  require(it!=ranges.end()&&it->requiresInputs.size()==1,"Conditional initialization must survive runtime parsing");
  for(int i=0;i<=100;++i){float v=it->sample(i/100.f);require((v>=-24&&v<=-12)||(v>=0&&v<=12),"Split ranges must not interpolate through the forbidden middle");}
  json_object_set_new(freq,"initial",json_pack("{s:[i,i,i]}","choices",-12,0,12));
  parsed=beekapoo_definitions::parse(root);
  require(parsed.at({"Fundamental","VCO"}).initial.front().sample(.5f)==0,"Discrete initial choices must remain discrete");
  auto rejects=[&](){try{beekapoo_definitions::parse(root);return false;}catch(const std::exception&){return true;}};
  json_object_set_new(freq,"initial",json_pack("{s:[[i,i]]}","ranges",12,-12));
  require(rejects(),"Reversed ranges must fail before any module is changed");
  json_object_del(freq,"initial");
  json_object_set_new(vco,"preferredOutputs",json_pack("[i]",99));
  require(rejects(),"Unknown preferred output must fail");
  json_object_del(vco,"preferredOutputs");
  auto* logic=json_object_get(json_object_get(root,"modules"),"Logic");
  require(parsed.at({"Fundamental","Logic"}).preferDifferentSources==std::vector<std::vector<int>>{{0,1}},"Source preference must survive runtime parsing");
  for(const char* bad:{"[[0]]","[[]]","[[0,99]]","[[0,0]]","[[true,1]]","[0]","null"}) {
    json_object_set_new(logic,"preferDifferentSources",json_loads(bad,JSON_DECODE_ANY,nullptr));
    require(rejects(),"Invalid source preference must fail runtime parsing");
  }
  json_object_set_new(logic,"preferDifferentSources",json_pack("[[i,i]]",0,1));
  auto* input=json_object_get(json_object_get(vco,"inputs"),"0");
  json_object_set_new(input,"requiresInputs",json_pack("[[i]]",0));
  require(rejects(),"Circular requirements must fail");
  json_decref(root);
}

template <class Add, class Require>
void testBeekAudibleDefinitions(Add add, Require require) {
  using namespace beekapoo;
  const auto pluginPath = asset::system("plugins/AudibleInstruments");
  const auto libraryPath = asset::plugin(pluginInstance, "build/integration/audible-preview.dylib");
  void* library = dlopen(libraryPath.c_str(), RTLD_NOW | RTLD_LOCAL | RTLD_FIRST);
  if (!library) throw std::runtime_error(dlerror());
  DEFER({ dlclose(library); });
  plugin::Plugin audible;
  audible.path = pluginPath;
  auto* manifest = json_load_file((pluginPath + "/plugin.json").c_str(), 0, nullptr);
  require(manifest, "Audible Instruments manifest must be available");
  DEFER({ json_decref(manifest); });
  auto init = reinterpret_cast<void (*)(plugin::Plugin*)>(dlsym(library, "init"));
  require(init, "Audible Instruments init must be available");
  audible.fromJson(manifest);
  init(&audible);
  audible.modulesFromJson(json_object_get(manifest, "modules"));
  plugin::plugins.push_back(&audible);
  DEFER({ APP->scene->rack->clear(); APP->history->clear(); plugin::plugins.pop_back(); });

  auto& sets = moduleSets().sets;
  sets.push_back({"audible-definition-preview", "Audible Instruments", {}, {}});
  DEFER({ sets.pop_back(); });
  for (const auto& entry : generated::definitions()) {
    if (entry.first.first != audible.slug) continue;
    auto* model = plugin::getModel(entry.first.first, entry.first.second);
    require(model && !model->hidden, "An Audible recipe must refer to a native module");
    std::unique_ptr<engine::Module> module(model->createModule());
    require(generated::validDefinition(entry.second, module.get()),
            ("Invalid Audible Instruments native IDs/ranges: " + model->slug).c_str());
    sets.back().modules.insert({audible.slug, model->slug});
    if (entry.second.initialData.empty()) continue;
    auto* data = json_loads(entry.second.initialData.c_str(), 0, nullptr);
    module->dataFromJson(data);
    auto* serialized = module->dataToJson();
    const char* key;
    json_t* value;
    json_object_foreach(data, key, value) {
      require(json_equal(value, json_object_get(serialized, key)),
              ("Native mode failed to round-trip: " + model->slug + "/" + key).c_str());
    }
    json_decref(serialized);
    json_decref(data);
  }
  require(sets.back().modules.size() == 17, "Expected the curated Audible Instruments inventory");
  for (bool growth : {false, true}) {
    generated::Catalog catalog(sets.back().id, growth);
    std::set<std::string> slugs;
    for (auto* model : catalog.models) slugs.insert(model->slug);
    require(slugs.count("Kinks") && !slugs.count("Shades") &&
                !slugs.count("Marbles") && !slugs.count("Blinds"),
            "Random generation must include Kinks and skip the three disabled models");
  }
  auto* rack = APP->scene->rack;
  for (int attempt = 0; attempt < 6; ++attempt) {
    auto* patch = generated::plan(5, nullptr, sets.back().id);
    require(patch, "Audible Instruments must generate a connected patch");
    auto* owner = static_cast<Beekapoo*>(add(modelBeekapooPreview, Vec(300, 0)));
    bool imported = owner->importContents(patch);
    json_decref(patch);
    require(imported && owner->members.size() == 5,
            "Generated Audible Instruments patch must instantiate in Rack");
    rack->clear();
    APP->history->clear();
  }
  std::puts("Audible Instruments: native recipe IDs/ranges, mode round trips and generated patch creation passed");
}
