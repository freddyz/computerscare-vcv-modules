#pragma once
// Use the same resize callback as the native handles, including layout minimums.
template<class Add,class Require>
void testBeekResize(Add add,Require require,plugin::Model* model) {
  auto* rack=APP->scene->rack;
  for(bool editing:{false,true})for(bool grouped:{false,true}) {
    rack->clear();APP->history->clear();
    auto* child=add(model,Vec());
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(600,0)));
    rack->deselectAll();rack->select(child,true);owner->collapse();
    for(int p:{0,1,2})owner->exposeParameter(child->module->id,p);
    owner->arrangeByModule=grouped;owner->groupPortsByModule=grouped;
    owner->requestedWidth=300;owner->layoutControls();
    if(editing)owner->editSubpatch();
    owner->step();
    auto settle=[&] {
      owner->step();
      if(auto* session=static_cast<beekapoo::RackEditSession*>(owner->editSession.get()))session->step();
    };
    auto initial=owner->box;
    auto* left=add(model,initial.pos-Vec(90,0));
    auto* right=add(model,Vec(initial.getRight(),initial.pos.y));
    if(editing)right->box.size.x=15; // Fits the actual gap before the first member.
    const Rect leftBox=left->box,rightBox=right->box;
    auto unchanged=[&] {
      require(left->box.pos==leftBox.pos&&right->box.pos==rightBox.pos,"Resize never pushes either neighbour");
      require(!owner->box.intersects(left->box)&&!owner->box.intersects(right->box),"Final responsive panel never overlaps either neighbour");
      require(owner->getModule<beekapoo::Module>()->panelWidth.load()==owner->requestedWidth,"Accepted width stays synchronized with saved state");
    };
    owner->rightHandle->resize(Rect(initial.pos,initial.size+Vec(90,0)),true);
    settle();unchanged();
    require(owner->box.pos==initial.pos&&owner->box.size==initial.size,"Blocked right resize must retain the previous box");
    owner->leftHandle->resize(Rect(initial.pos-Vec(90,0),initial.size+Vec(90,0)),false);
    settle();unchanged();
    require(owner->box.pos==initial.pos&&owner->box.size==initial.size,"Blocked left resize must retain the previous box");
    // A requested width below the responsive minimum must keep the right
    // edge anchored after layout expands it to its real minimum width.
    owner->leftHandle->resize(Rect(Vec(initial.getRight()-15,initial.pos.y),Vec(15,380)),false);
    settle();unchanged();
    require(std::abs(owner->box.getRight()-initial.getRight())<.01f,"Left resize preserves its opposite edge after minimum-width adjustment");
    owner->leftHandle->resize(initial,false);settle();unchanged();
    require(owner->box.pos==initial.pos&&owner->box.size==initial.size,"Resizing into free space still works");
    float shift=editing?150.f:90.f;
    right->box.pos.x+=shift;
    float growth=editing?15.f:60.f; // Docked edit has a one-HP gap before the first member.
    owner->rightHandle->resize(Rect(initial.pos,initial.size+Vec(growth,0)),true);settle();
    require(owner->box.size.x==initial.size.x+growth&&owner->box.pos==initial.pos,"Right resize can grow into available space without snapping the panel after release");
    require(right->box.pos==rightBox.pos+Vec(shift,0)&&left->box.pos==leftBox.pos,"Successful resize leaves neighbours fixed");
    if(editing)static_cast<beekapoo::RackEditSession*>(owner->editSession.get())->finish(true);
  }
  rack->clear();APP->history->clear();
  std::puts("Beek resize: both handles, normal/edit modes, grouped/ungrouped layouts, responsive minimums and fixed neighbours passed");
}
