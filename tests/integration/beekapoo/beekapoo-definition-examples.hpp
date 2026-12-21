#pragma once
// Render real generated patches from the default set or the complete supported
// pool. Never hand-wire or alter generated recipes.
template<class Add,class Require>
void renderBeekDefinitionExamples(const std::string& output,float scale,Add add,Require require) {
  using namespace beekapoo;
  auto* rack=APP->scene->rack;
  auto& sets=moduleSets();
  struct Restore {
    ModuleSets& sets;ModuleSets old;bool dark;
    ~Restore(){sets=old;settings::preferDarkPanels=dark;}
  } restore{sets,sets,settings::preferDarkPanels};
  const bool defaultsOnly=std::getenv("BEEKAPOO_DEFAULT_EXAMPLES")!=nullptr;
  std::string id="default";
  if(!defaultsOnly){
    id=sets.add(false);sets.find(id)->name="Fundamental definitions";
    for(const auto& entry:generated::definitions()) sets.find(id)->modules.insert({entry.first.first,entry.first.second});
  }
  const char* prefix=defaultsOnly?"default":"fundamental";
  const char* wanted[]={"SHASR","Pulses","Quantizer","8vert","Mutes"};
  auto* manifest=json_array();
  for(int example=0;example<5;++example) {
    rack->clear();APP->history->clear();
    settings::preferDarkPanels=example%2;
    json_t* root=nullptr;
    for(int attempt=0;attempt<500;++attempt) {
      json_decref(root);root=generated::plan(defaultsOnly?3+example:5+example%3,nullptr,id);
      if(!root)continue;
      if(defaultsOnly)break;
      auto* nodes=json_object_get(json_object_get(root,"contents"),"modules");
      bool found=false;std::set<std::string> extra;
      for(size_t n=0;n<json_array_size(nodes);++n) {
        std::string slug=json_string_value(json_object_get(json_array_get(nodes,n),"model"));
        found|=slug==wanted[example];
        auto& defaults=defaultModuleSlugs();
        if(std::find(defaults.begin(),defaults.end(),slug)==defaults.end()) extra.insert(slug);
      }
      if(found&&extra.size()>=2)break;
      if(attempt==499){json_decref(root);root=nullptr;}
    }
    require(root,"Could not generate a varied definition example");
    auto* owner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec()));
    owner->getModule<beekapoo::Module>()->setGenerationSet(id);
    require(owner->importContents(root),"Generated example must instantiate real modules and cables");
    json_decref(root);
    owner->namedTopologyReady=false;owner->refreshGeneratedName();
    owner->getModule<beekapoo::Module>()->panelTheme.store(example%2?2:1);
    owner->requestedWidth=180;owner->layoutControls();owner->step();
    auto* monitor=add(plugin::getModel("Fundamental","Scope"),Vec(2400,0));
    for(const auto& port:owner->ports) if(!port.input) {
      auto* source=owner->originalPort(port);
      auto* cable=new engine::Cable;
      cable->outputModule=source->module;cable->outputId=source->portId;
      cable->inputModule=monitor->module;cable->inputId=0;
      APP->engine->addCable(cable);
      auto* wire=new app::CableWidget;wire->setCable(cable);wire->color=nvgRGB(235,145,45);rack->addCable(wire);
      break;
    }
    for(const auto& member:owner->members){
      bool used=false;
      for(auto* wire:rack->getCompleteCables())used|=wire->cable->outputModule->id==member.id;
      require(used,"Every generated module must have a physical outgoing cable, including the final monitor connection");
      auto* model=owner->find(member.id)->model;
      require(!model->hidden,"Rendered patch must not contain hidden modules");
      if(defaultsOnly){
        const auto& defaults=defaultModuleSlugs();
        require(model->plugin->slug=="Fundamental"&&std::find(defaults.begin(),defaults.end(),model->slug)!=defaults.end(),"Default examples must use only the default module set");
      }
    }
    // Process real modules to populate native meters/displays, with no audio device.
    APP->engine->stepBlock(8192);
    owner->step();
    auto image=string::f("%s-patch-%d.png",prefix,example+1);
    renderGeneratedBeekRow(owner,output+"/"+image,scale,false,.5f,1.f,false,{monitor});
    auto combined=string::f("%s-beek-%d.png",prefix,example+1);
    renderGeneratedBeekRow(owner,output+"/"+combined,scale,false,.5f,1.f,true,{monitor});
    owner->getModule<beekapoo::Module>()->setGenerationSet("default");
    owner->saveBeek(output+string::f("/%s-beek-%d.vcv",prefix,example+1));
    std::string names;
    for(auto member:owner->members){if(!names.empty())names+=" / ";names+=owner->find(member.id)->model->slug;}
    json_array_append_new(manifest,json_pack("{s:s,s:s,s:s,s:s}","image",image.c_str(),"combined",combined.c_str(),"modules",names.c_str(),"name",owner->getModule<beekapoo::Module>()->getPatchName().c_str()));
    std::fprintf(stderr,"Example %d: %s\n",example+1,names.c_str());
  }
  require(json_dump_file(manifest,(output+"/definition-examples.json").c_str(),JSON_INDENT(2))==0,"Example manifest must save");json_decref(manifest);
  rack->clear();APP->history->clear();
}
