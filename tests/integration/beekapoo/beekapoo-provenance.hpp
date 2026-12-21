#pragma once
// Exercise generation metadata through native Rack serialization and history.
template<class Add, class Require>
void testBeekGenerationRecord(const std::string& output, Add add, Require require) {
  using Owner = beekapoo::Beekapoo;
  auto* rack = APP->scene->rack;
  auto settle = [&] { for (int i=0;i<3;++i) rack->step(); };
  rack->clear(); APP->history->clear();
  auto* owner = static_cast<Owner*>(add(modelBeekapooPreview,Vec()));
  require(owner->generation.version==0,"A manually created Beek has no invented generation record");
  require(owner->generateDefaultPatch(6),"Generation record fixture generates");
  owner->refreshAppearance();
  require(owner->generation.version==beekapoo::generatorVersion,"Fresh generation records algorithm version");
  require(owner->generation.originalTopologyHash==beekapoo::generationHash(owner->appearance.wiring),"Imported topology matches generation fingerprint despite new module IDs");
  require(owner->generation.rulesHash.size()==16,"Generation records recipe fingerprint");
  // Simulate a patch created by an older algorithm so overwriting its origin
  // during load, editing or history cannot accidentally pass this test.
  owner->generation.version=77;
  auto* original=owner->generation.toJson(); DEFER({json_decref(original);});
  auto verify = [&](Owner* target) {
    target->saveGroup();
    auto* saved=target->module->toJson(); DEFER({json_decref(saved);});
    auto* group=json_object_get(json_object_get(saved,"data"),"group");
    require(json_equal(original,json_object_get(group,"generation")),"Save retains exact generation origin");
    require(!json_object_get(json_object_get(saved,"data"),"contents"),"Provenance does not reintroduce duplicate child state");
  };
  owner->rename("Renamed generated patch");
  if(!owner->parameters.empty()) {
    auto p=owner->parameters.front();
    auto* child=owner->find(p.id);
    auto* q=child->module->getParamQuantity(p.paramId);
    q->setValue(q->getMinValue());
  }
  verify(owner);
  auto archive=output+"/generation-origin.vcv";
  auto id=owner->module->id;
  APP->patch->save(archive); APP->patch->load(archive); settle();
  owner=dynamic_cast<Owner*>(rack->getModule(id)); require(owner,"Generated Beek reloads");verify(owner);
  owner->duplicateAction(false); settle();
  Owner* copy=nullptr;
  for(auto* w:rack->getModules())if(auto* o=dynamic_cast<Owner*>(w))if(o!=owner)copy=o;
  require(copy,"Generated Beek duplicates");verify(copy);
  copy->refreshAppearance();
  require(copy->generation.originalTopologyHash==beekapoo::generationHash(copy->appearance.wiring),"Duplicated topology retains fingerprint across ID remapping");
  // An internal wiring edit changes the graph, not its saved origin.
  app::CableWidget* cable=nullptr;
  for(auto* c:rack->getCompleteCables())if(copy->contains(c->cable->inputModule)&&copy->contains(c->cable->outputModule)){cable=c;break;}
  require(cable,"Generated fixture has an internal cable");
  auto* removal=new history::CableRemove;removal->setCable(cable);
  rack->removeCable(cable);delete cable;APP->history->push(removal);
  copy->refreshAppearance();verify(copy);
  require(copy->generation.originalTopologyHash!=beekapoo::generationHash(copy->appearance.wiring),"Internal rewiring differs from original topology");
  APP->history->undo();settle();copy->refreshAppearance();verify(copy);
  require(copy->generation.originalTopologyHash==beekapoo::generationHash(copy->appearance.wiring),"Undo restores original topology fingerprint");
  require(owner->regeneratePatch(),"Full regeneration succeeds");settle();
  require(owner->generation.version==beekapoo::generatorVersion,"Full regeneration replaces old version");
  APP->history->undo();settle();verify(owner);
  APP->history->redo();settle();
  require(owner->generation.version==beekapoo::generatorVersion,"Redo restores new generation version");
  auto* plain=beekapoo::generated::plan(4);require(plain,"Untracked import fixture");
  json_object_del(plain,"generation");
  require(owner->importContents(plain),"Untracked import succeeds");json_decref(plain);
  require(owner->generation.version==0,"Import without provenance clears previous origin");
  rack->clear();APP->history->clear();
  std::puts("Beek generation provenance checks passed");
}
