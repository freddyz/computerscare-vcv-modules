#pragma once
// Reproduce a saved title using only the contained modules in an isolated Rack.
template<class Add, class Require>
void testBeekHeaderTitle(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack; rack->clear(); APP->history->clear();
  // Native browser insertion generates its name after creating the widget.
  {
    auto* fresh=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec()));
    auto* batch=new history::ComplexAction;
    auto* action=new history::ModuleAdd;
    action->setModule(fresh);batch->push(action);APP->history->push(batch);
    fresh->step();
    require(!fresh->getModule<beekapoo::Module>()->getPatchName().empty() &&
            fresh->headerArtworkArea.size.y>0,
            "Browser add must show the generated title before any resize");
    auto* edit=fresh->managementButtons[0];
    require(fresh->box.size.x==8*RACK_GRID_WIDTH && edit->visible && edit->icon==3 && edit->iconAndText &&
            edit->label()==std::to_string(fresh->members.size()),
            "Default browser add shows the Edit eye and count at 8 HP");
    fresh->growButton->action();
    auto* overlay=dynamic_cast<ui::MenuOverlay*>(APP->scene->children.back());
    require(overlay,"Three-dot menu opens");
    auto* menu=dynamic_cast<ui::Menu*>(overlay->children.front());
    require(menu && !menu->children.empty(),"Three-dot menu has entries");
    auto* first=dynamic_cast<ui::MenuItem*>(menu->children.front());
    require(first && first->text=="Edit Subpatch","Edit Subpatch is first with Edit visible");
    APP->scene->removeChild(overlay);delete overlay;
    auto* parent=fresh->parent;
    parent->removeChild(fresh);fresh->box.pos=Vec();
    capture(fresh,output+"/browser-add.png",scale,false);
    parent->addChild(fresh);
    rack->clear();APP->history->clear();
  }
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
      require(owner->loadBeek(file,json_integer_value(json_object_get(node,"id"))),"Import only contained modules, no outer audio device");
      found=true;break;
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
    float stretch=(owner->headerArtworkArea.size.y-2)/std::max(1.f,plan.ink.size.y);
    float origin=owner->headerArtworkArea.getBottom()-1-plan.ink.getBottom()*stretch;
    require(std::abs(origin+plan.ink.pos.y*stretch-owner->headerArtworkArea.pos.y-1)<.01f &&
            std::abs(origin+plan.ink.getBottom()*stretch-owner->headerArtworkArea.getBottom()+1)<.01f,
            "Visible title outlines fill the shared artwork height");
    nvgScale(vg,1,stretch);nvgFontSize(vg,plan.fontSize);
    for(const auto& row:plan.lines) {
      float bounds[4];nvgTextBounds(vg,0,row.y,name.c_str()+row.start,name.c_str()+row.end,bounds);
      require(bounds[2]-std::min(0.f,plan.ink.pos.x)<=owner->headerArtworkArea.size.x+1,"Title must fit horizontally after stretch");
    }
    nvgRestore(vg);
  };
  for(float width:{60.f,90.f,savedWidth,180.f,300.f,420.f,600.f}) {
    owner->requestedWidth=width;owner->layoutControls();panel.box.size=owner->box.size;
    for(float zoom:{1.f,1.5f,scale})capture(&panel,output+string::f("/title-%.0f-%.1f.png",width,zoom),zoom,false);
  }
  auto savedMembers=owner->members;
  auto* edit=owner->managementButtons[0];
  auto savedPressed=edit->pressed;
  for(int count:{6,24,123}) for(float width:{45.f,60.f,75.f,90.f,105.f,120.f,150.f,165.f,180.f}) {
    owner->members.resize(count);
    owner->layoutHeaderControls(width);
    if(width<90) {
      auto* cv=owner->getInput(beekapoo::Module::ACTIONS_INPUT);
      require(!edit->visible && cv->box.getRight()<owner->growButton->box.pos.x &&
              owner->growButton->box.getRight()<owner->headerLogoArea.pos.x,
              "Compact header keeps the CV, menu and logo separate");
      continue;
    }
    require(edit->visible && edit->label()==(owner->editShowsText ? "Edit " : "")+std::to_string(count),"Visible Edit button retains the full module count");
    auto* editParent=edit->parent;auto editPos=edit->box.pos;
    editParent->removeChild(edit);edit->box.pos=Vec();
    for(bool down:{false,true}) {
      edit->pressed=[down]{return down;};
      CheckedPanel countPanel;
      countPanel.box.size=edit->box.size;
      countPanel.addChild(edit);
      countPanel.check=[&](NVGcontext* vg) {
        nvgSave(vg);
        nvgFontFaceId(vg,edit->labelFont()->handle);
        edit->textInset=edit->iconAndText?edit->iconTextInset:2;
        auto area=edit->labelArea(edit->geometry(down));
        auto text=edit->displayLabel();auto fit=edit->fitText(vg,text,area);
        float bounds[4];nvgTextBounds(vg,fit.origin.x,fit.origin.y,text.c_str(),nullptr,bounds);
        require(bounds[0]>=area.pos.x-.01f && bounds[2]<=area.getRight()+.01f &&
                bounds[1]>=area.pos.y-.01f && bounds[3]<=area.getBottom()+.01f,
                "Full module count fits the face in both button states");
        nvgRestore(vg);
      };
      capture(&countPanel,output+string::f("/module-count-%d-%.0f-%s.png",count,width,down?"down":"up"),3,false);
      countPanel.removeChild(edit);
    }
    edit->box.pos=editPos;editParent->addChild(edit);
  }
  edit->pressed=savedPressed;owner->members=savedMembers;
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
