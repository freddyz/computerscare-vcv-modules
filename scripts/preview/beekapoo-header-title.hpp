#pragma once
// Reproduce a saved title using only the contained modules in an isolated Rack.
template<class Add, class Require>
void testBeekHeaderTitle(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack; rack->clear(); APP->history->clear();
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec()));
  auto* m=owner->getModule<beekapoo::Module>();
  std::string savedName="Live Gerij";
  float savedWidth=135;
  if(const char* file=std::getenv("BEEKAPOO_HEADER_PATCH")) {
    auto* patch=json_load_file(file,0,nullptr);require(patch,"Header reproduction patch must load");
    DEFER({json_decref(patch);});
    auto* modules=json_object_get(patch,"modules");bool found=false;
    for(size_t i=0;i<json_array_size(modules);++i) {
      auto* node=json_array_get(modules,i);if(!beekapoo::isBeekPatchModule(node))continue;
      auto* data=json_object_get(node,"data");
      savedName=json_string_value(json_object_get(data,"name"));
      savedWidth=json_number_value(json_object_get(data,"panelWidth"));
      auto* group=json_deep_copy(json_object_get(data,"group"));
      json_object_set(group,"contents",json_object_get(data,"contents"));
      require(owner->importContents(group),"Import only contained modules, no outer audio device");
      json_decref(group);found=true;break;
    }
    require(found,"Saved patch must contain Beekapoo");
  } else require(owner->generateDefaultPatch(4),"Header fixture needs modules");
  owner->step();m->restorePatchName(savedName,false);
  owner->requestedWidth=savedWidth;owner->layoutControls();
  struct CheckedPanel:widget::Widget {
    std::function<void(NVGcontext*)> check;
    void draw(const DrawArgs& args) override {check(args.vg);widget::Widget::draw(args);}
  } panel;
  auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();panel.addChild(owner);
  panel.check=[&](NVGcontext* vg) {
    nvgSave(vg);
    nvgFontFaceId(vg,computerscare::type::handle(computerscare::type::Face::Display));
    nvgTextAlign(vg,NVG_ALIGN_LEFT|NVG_ALIGN_TOP);
    auto name=computerscare::type::alternates(m->displayPatchName(owner->appearance.modules),owner->appearance.modules);
    auto plan=beekapoo::drawing::layoutHeaderTitle(vg,name,owner->headerArtworkArea.size);
    size_t copied=0;
    for(const auto& row:plan.lines)for(size_t i=row.start;i<row.end;++i)if(name[i]!=' '&&name[i]!='\n')++copied;
    size_t expected=0;for(char c:name)if(c!=' '&&c!='\n')++expected;
    require(copied==expected,"Header plan must retain every non-whitespace byte of the title");
    float stretch=std::max(1.f,std::min(3.f,(owner->headerArtworkArea.size.y-2)/std::max(1.f,plan.ink.size.y)));
    nvgScale(vg,1,stretch);nvgFontSize(vg,plan.fontSize);
    for(const auto& row:plan.lines) {
      float bounds[4];nvgTextBounds(vg,0,row.y,name.c_str()+row.start,name.c_str()+row.end,bounds);
      require(bounds[2]-std::min(0.f,plan.ink.pos.x)<=owner->headerArtworkArea.size.x+1,"Title must fit horizontally after stretch");
      require((bounds[3]-plan.ink.pos.y)*stretch<=owner->headerArtworkArea.size.y+1,"Every title line must remain inside its section after stretch");
    }
    nvgRestore(vg);
  };
  for(float width:{60.f,90.f,savedWidth,180.f}) {
    owner->requestedWidth=width;owner->layoutControls();panel.box.size=owner->box.size;
    for(float zoom:{1.f,1.5f,scale})capture(&panel,output+string::f("/title-%.0f-%.1f.png",width,zoom),zoom,false);
  }
  owner->requestedWidth=savedWidth;owner->layoutControls();panel.box.size=owner->box.size;
  capture(&panel,output+"/saved-title.png",scale,false);
  panel.removeChild(owner);owner->box.pos=pos;parent->addChild(owner);
  require(!owner->regenerateButton->isPressed(),"New Subpatch starts released");
  require(owner->regeneratePatch(),"New Subpatch must generate successfully");
  require(owner->regenerateButton->isPressed(),"New Subpatch shows a down state after regeneration, including CV and shortcuts");
  owner->regeneratedUntil=0;
  require(!owner->regenerateButton->isPressed(),"New Subpatch releases when its pulse expires");
  owner->regeneratedUntil=system::getTime()+5;
  auto* button=owner->regenerateButton;
  auto buttonPos=button->box.pos;owner->removeChild(button);button->box.pos=Vec();
  capture(button,output+"/new-subpatch-down.png",4,false);
  owner->regeneratedUntil=0;capture(button,output+"/new-subpatch-up.png",4,false);
  button->box.pos=buttonPos;owner->addChild(button);
  std::puts("Header regression: complete title and bounds at four widths and three zooms; New Subpatch down/up state passed");
  rack->clear();APP->history->clear();
}
