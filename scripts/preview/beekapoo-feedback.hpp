#pragma once
// Real Fundamental processors, created by the generator without a source.
template<class Add, class Require>
void testBeekFeedback(const std::string& output,float scale,Add add,Require require) {
  using namespace beekapoo;
  auto* rack=APP->scene->rack;
  auto& sets=moduleSets();
  struct Restore {
    ModuleSets& sets;ModuleSets old;
    ~Restore(){sets=old;}
  } restore{sets,sets};
  auto id=sets.add(false);
  const std::vector<std::vector<std::string>> pools{
    {"VCF","Delay","Process","Logic","Compare"}, {"Logic"}, {"Compare"}, {"VCMixer"}};
  for(size_t example=0;example<pools.size();++example) {
    rack->clear();APP->history->clear();
    sets.find(id)->modules.clear();
    for(const auto& slug:pools[example])sets.find(id)->modules.insert({"Fundamental",slug});
    auto* owner=static_cast<Beekapoo*>(add(modelBeekapooPreview,Vec()));
    owner->getModule<beekapoo::Module>()->setGenerationSet(id);
    require(owner->generateDefaultPatch(4),"Processor-only set must generate four real modules");
    owner->step();
    require(owner->members.size()==4,"Feedback generation must retain the requested module count");
    require(owner->getModule<beekapoo::Module>()->clockEnabled,"New generated Beek must enable Clock by default");
    for(const auto& member:owner->members) {
      auto* w=owner->find(member.id);
      bool outgoing=false;std::set<int> incoming;
      std::map<int,std::pair<int64_t,int>> sources;
      for(auto* wire:rack->getCompleteCables()) {
        auto* c=wire->cable;
        outgoing|=c->outputModule==w->module;
        if(c->inputModule==w->module) {
          incoming.insert(c->inputId);
          sources[c->inputId]={c->outputModule->id,c->outputId};
        }
      }
      require(outgoing&&!incoming.empty(),"Each processor must have an internal input and output cable");
      if(w->model->slug=="Logic"||w->model->slug=="Compare") {
        require(incoming.count(0)&&incoming.count(1),"Logic and Compare require both A and B");
        require(sources[0]!=sources[1],"Paired inputs must use different sources when alternatives are available");
      }
      if(w->model->slug=="VCMixer") {
        require(incoming.count(1)&&(incoming.count(5)||incoming.count(2)),"VCA MIX requires IN1 plus CV1 or IN2");
        require(sources[1]!=sources[incoming.count(5)?5:2],"Mixer pair should use different sources");
      }
    }
    APP->engine->stepBlock(256);
    owner->getModule<beekapoo::Module>()->panelTheme=example%2?2:1;
    owner->requestedWidth=180;owner->layoutControls();owner->step();
    renderGeneratedBeekRow(owner,output+"/feedback-"+std::to_string(example+1)+".png",scale,false,.5f,1.f);
  }
  rack->clear();APP->history->clear();
  std::puts("Feedback generation: four real processors without a source, Logic/Compare A+B, clock default and native DSP passed");
}
