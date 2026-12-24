#pragma once
template<class Add,class Require>
void testBeekGroupedNumbers(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack;
  for(bool numbered:{false,true}) {
    rack->clear();APP->history->clear();
    auto* first=add(plugin::getModel("Fundamental",numbered?"VCMixer":"VCA-1"),Vec());
    auto* second=numbered?first:add(plugin::getModel("Fundamental","VCA-1"),Vec(90,0));
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(300,0)));
    rack->deselectAll();rack->select(first,true);rack->select(second,true);owner->collapse();
    int a=numbered?1:0,b=numbered?2:0;
    owner->exposeParameter(first->module->id,a);owner->exposeParameter(second->module->id,b);
    owner->expose(first,first->getOutput(0));
    owner->getModule<beekapoo::Module>()->panelTheme.store(numbered?2:1);
    auto* one=dynamic_cast<beekapoo::ParametricKnob*>(owner->parameters[0].knob);
    auto* two=dynamic_cast<beekapoo::ParametricKnob*>(owner->parameters[1].knob);
    require(one&&two,"Number regression needs real VCA/mixer knobs");
    auto identityOne=one->identity,identityTwo=two->identity;
    auto shapeOne=one->profile,shapeTwo=two->profile;
    auto valueOne=one->getParamQuantity()->getValue(),valueTwo=two->getParamQuantity()->getValue();
    auto verify=[&] {
      require(one->groupedNumber&&two->groupedNumber,"Repeated level controls must show distinguishing numbers");
      int firstOrdinal=0,secondOrdinal=0,ordinal=0;
      for(auto& member:owner->members) {
        if(member.id!=first->module->id&&member.id!=second->module->id)continue;
        ++ordinal;if(member.id==first->module->id)firstOrdinal=ordinal;if(member.id==second->module->id)secondOrdinal=ordinal;
      }
      require((numbered?one->channelNumber:one->groupOrdinal)==(numbered?1:firstOrdinal)&&
              (numbered?two->channelNumber:two->groupOrdinal)==(numbered?2:secondOrdinal),
              "Native channel numbers are preserved; unnumbered duplicates follow module order");
      require(one->identity==identityOne&&two->identity==identityTwo,"Group numbering must not change control fingerprints");
      for(size_t i=0;i<shapeOne.size();++i)require(one->profile[i].equals(shapeOne[i])&&two->profile[i].equals(shapeTwo[i]),"Group numbering must preserve knob silhouettes");
      require(one->getParamQuantity()->getValue()==valueOne&&two->getParamQuantity()->getValue()==valueTwo,"Group numbering must preserve parameter values");
    };
    for(float width:{90.f,135.f,255.f,420.f,135.f}) {owner->requestedWidth=width;owner->layoutControls();verify();}
    auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
    capture(owner,output+(numbered?"/native-channel-numbers.png":"/duplicate-level-numbers.png"),scale,false);
    owner->box.pos=pos;parent->addChild(owner);
    auto& looks=owner->customization.looks;
    looks.grouping=beekapoo::Plain;
    owner->layoutControls();
    require(!one->groupedNumber&&!two->groupedNumber,"Unnumbered hides both badges");
    for(auto& p:owner->parameters)looks.overrides[{p.id,0,p.paramId}].grouping=beekapoo::Numbered;
    owner->layoutControls();verify();
    looks.overrides.clear();
    looks.grouping=beekapoo::Separate;
    owner->layoutControls();
    require(!one->groupedNumber&&!two->groupedNumber,"Individual captions hide badges");
    looks.grouping=beekapoo::Natural;
    owner->layoutControls();verify();
    owner->setControlLabels({{first->module->id,0,a}},"Solo");
    require(!one->groupedNumber&&!two->groupedNumber,"A separate caption must not display a redundant group number");
    owner->setControlLabels({{first->module->id,0,a}},"");verify();
    owner->arrangeByModule=true;owner->layoutControls();
    require(one->groupedNumber==numbered&&two->groupedNumber==numbered,"Separate module blocks must not number singleton controls");
  }
  rack->clear();APP->history->clear();
  std::puts("Grouped numbers: real VCA-1 duplicates, native mixer channels, resize, custom captions, module blocks and unchanged fingerprints passed");
}
template<class Add,class Require>
void testBeekButtonNumbers(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack;
  if(!plugin::getModel("computerscare","computerscare-bolyputtons"))
    pluginInstance->addModel(modelComputerscareBolyPuttons);
  for(bool numbered:{true,false}) {
    rack->clear();APP->history->clear();
    auto* boly=add(modelComputerscareBolyPuttons,Vec());
    if(!numbered)for(int id:{12,13})boly->module->getParamQuantity(id)->name="Gate";
    boly->module->getParamQuantity(13)->setImmediateValue(1);
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(180,0)));
    rack->deselectAll();rack->select(boly,true);owner->collapse();
    owner->exposeParameter(boly->module->id,12);owner->exposeParameter(boly->module->id,13);
    owner->expose(boly,boly->getOutput(0));
    owner->getModule<beekapoo::Module>()->panelTheme.store(numbered?1:2);
    auto* one=dynamic_cast<beekapoo::ExposedSwitch*>(owner->parameters[0].knob);
    auto* two=dynamic_cast<beekapoo::ExposedSwitch*>(owner->parameters[1].knob);
    require(one&&two,"Boly channels must render as buttons");
    auto face=[](beekapoo::ExposedSwitch* b) {for(auto* c:b->children)if(auto* f=dynamic_cast<beekapoo::ExposedSwitch::Face*>(c))return f;return (beekapoo::ExposedSwitch::Face*)nullptr;};
    auto* a=face(one);auto* b=face(two);require(a&&b,"Buttons must have real faces");
    auto seed=a->shapeSeed;auto size=a->box.size;auto state=boly->module->toJson();
    auto verify=[&] {
      require(a->label()==(numbered?"13":"A")&&b->label()==(numbered?"14":"B"),"Numbered button families use channel identity; unnumbered switches retain their states");
      require(!a->isPressed()&&b->isPressed(),"Toggle depth must still follow live state");
      require(seed==a->shapeSeed&&size.equals(a->box.size),"Number captions must not change artwork");
      auto* next=boly->module->toJson();require(json_equal(state,next),"Labeling must not change source module state");json_decref(next);
    };
    for(float width:{90.f,150.f,300.f,150.f}) {owner->requestedWidth=width;owner->layoutControls();verify();}
    auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
    capture(owner,output+(numbered?"/boly-channel-numbers.png":"/unnumbered-buttons.png"),scale,false);
    owner->box.pos=pos;parent->addChild(owner);
    owner->setControlLabels({{boly->module->id,0,12}},"Solo");verify();
    owner->setControlLabels({{boly->module->id,0,12}},"");verify();
    owner->arrangeByModule=true;owner->layoutControls();verify();
    if(numbered) {
      one->momentary=true;owner->layoutControls();
      require(a->label()=="13","Momentary numbered families use their channel number");
      bool caption=false;for(auto& label:owner->controlLabels)caption|=label.text=="Channel";
      require(caption,"Numbered momentaries need their family caption below");
      one->momentary=false;
      auto* q=one->getParamQuantity();float max=q->maxValue;q->maxValue=8;
      owner->layoutControls();require(one->faceNumber<0&&a->label()=="A","Multistate controls must retain their value labels");q->maxValue=max;
      owner->toggleParameter(boly->getParam(13));owner->layoutControls();
      require(a->label()=="13","One exposed member must retain its channel identity");
    }
    json_decref(state);
  }
  rack->clear();APP->history->clear();
  if(const char* file=std::getenv("BEEKAPOO_BUTTON_PATCH")) {
    if(!plugin::getModel("computerscare","computerscare-phlooper"))
      pluginInstance->addModel(modelPhlooperPreview);
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec()));
    require(owner->loadBeek(file),"Saved button reproduction must load");
    owner->requestedWidth=150;owner->layoutControls();owner->step();
    auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
    capture(owner,output+"/saved-button-labels.png",scale,false);
    owner->box.pos=pos;parent->addChild(owner);
  }
  rack->clear();APP->history->clear();
  std::puts("Button numbers: native Boly channels, toggle depth, momentaries, multistate fallback, singleton, resizing, custom captions and source state passed");
}
template<class Add,class Require>
void testBeekMatrixLabels(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack; rack->clear();APP->history->clear();
  for(auto* model:{modelComputerscareMolyPatrix,modelComputerscarePatchSequencer})
    if(!plugin::getModel("computerscare",model->slug))pluginInstance->addModel(model);
  auto* matrix=add(modelComputerscareMolyPatrix,Vec());
  auto* sequencer=add(modelComputerscarePatchSequencer,Vec(500,0));
  auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(1000,0)));
  rack->deselectAll();rack->select(matrix,true);rack->select(sequencer,true);owner->collapse();
  for(int id:{109,97,273,58,182,159,61})owner->exposeParameter(matrix->module->id,id);
  for(int id:{11,100})owner->exposeParameter(sequencer->module->id,id);
  owner->expose(matrix,matrix->getOutput(0));owner->expose(matrix,matrix->getInput(0));
  owner->getModule<beekapoo::Module>()->panelTheme.store(2);
  for(float width:{150.f,300.f,450.f,300.f}) {
    owner->requestedWidth=width;owner->layoutControls();
    for(auto& p:owner->parameters) {
      auto* q=p.knob->getParamQuantity();
      if(beekapoo::paramNumberCount(q->getLabel())<2)continue;
      if(auto* knob=dynamic_cast<beekapoo::ParametricKnob*>(p.knob)) {
        require(!knob->groupedNumber,"Matrix knobs must not get a misleading single-coordinate badge");
        bool found=false;
        for(auto& label:owner->controlLabels)found|=label.text==q->getLabel();
        require(found,"Every matrix knob retains both coordinates in its own caption");
      } else if(auto* button=dynamic_cast<beekapoo::ExposedSwitch*>(p.knob)) {
        require(button->faceNumber<0,"Matrix buttons are not one-dimensional channel buttons");
        for(auto* child:button->children)if(auto* face=dynamic_cast<beekapoo::ExposedSwitch::Face*>(child))
          require(face->label()==q->getLabel(),"Momentary matrix buttons retain the complete row/column label");
      }
    }
  }
  auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
  capture(owner,output+"/porkpork46-matrix-controls.png",scale,false);
  owner->box.pos=pos;parent->addChild(owner);
  std::map<std::string,float> sizes;
  for(auto& label:owner->controlLabels)if(label.readable&&!label.sizingGroup.empty()) {
    auto it=sizes.emplace(label.sizingGroup,label.preparedSize);
    require(it.second||it.first->second==label.preparedSize,"Related parameter captions must use one fitted font size");
  }
  rack->clear();APP->history->clear();
  if(const char* file=std::getenv("BEEKAPOO_MATRIX_PATCH")) {
    auto path=asset::system("plugins/AudibleInstruments");
    void* library=dlopen(asset::plugin(pluginInstance,"build/integration/audible-preview.dylib").c_str(),RTLD_NOW|RTLD_LOCAL|RTLD_FIRST);
    if(!library)throw std::runtime_error(dlerror());
    DEFER({dlclose(library);});
    plugin::Plugin audible;audible.path=path;
    auto* manifest=json_load_file((path+"/plugin.json").c_str(),0,nullptr);require(manifest,"Saved matrix patch requires Audible Instruments");
    audible.fromJson(manifest);
    auto init=reinterpret_cast<void(*)(plugin::Plugin*)>(dlsym(library,"init"));require(init,"Audible Instruments init must exist");init(&audible);
    audible.modulesFromJson(json_object_get(manifest,"modules"));json_decref(manifest);
    plugin::plugins.push_back(&audible);
    DEFER({rack->clear();APP->history->clear();plugin::plugins.pop_back();});
    auto* saved=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec()));
    require(saved->loadBeek(file),"Saved matrix reproduction must load");
    auto* patch=json_load_file(file,0,nullptr);require(patch,"Saved render patch must be readable");
    auto* modules=json_object_get(patch,"modules");
    for(size_t i=0;i<json_array_size(modules);++i) {
      auto* node=json_array_get(modules,i);
      if(beekapoo::isBeekPatchModule(node)) {
        saved->requestedWidth=json_number_value(json_object_get(json_object_get(node,"data"),"panelWidth"));break;
      }
    }
    json_decref(patch);saved->layoutControls();saved->step();
    float headerHeight=saved->titleFrame->box.size.y;
    for(bool hidden:{false,true}) {
      saved->getModule<beekapoo::Module>()->hideControls.store(hidden);saved->layoutControls();
      require(saved->titleFrame->box.size.y<=headerHeight,"Hiding controls compacts the saved patch header");
      auto* parent=saved->parent;auto pos=saved->box.pos;parent->removeChild(saved);saved->box.pos=Vec();
      capture(saved,output+(hidden?"/saved-parameters-hidden.png":"/saved-parameters-labels.png"),scale,false);
      saved->box.pos=pos;parent->addChild(saved);
      sizes.clear();
      for(auto& label:saved->controlLabels)if(label.readable&&!label.sizingGroup.empty()) {
        auto it=sizes.emplace(label.sizingGroup,label.preparedSize);
        require(it.second||it.first->second==label.preparedSize,"Saved patch related captions must share a font size");
      }
    }
  }
  std::puts("Matrix captions: Porkpork46 Moly Patrix and Father & Son controls retain both coordinates at multiple widths");
}
template<class Add,class Require>
void testBeekNumberNamespaces(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack;rack->clear();APP->history->clear();
  for(auto* model:{modelComputerscareOhPeas,modelComputerscareBolyPuttons})
    if(!plugin::getModel("computerscare",model->slug))pluginInstance->addModel(model);
  for(bool buttons:{false,true}) {
    auto* model=buttons?modelComputerscareBolyPuttons:modelComputerscareOhPeas;
    auto* first=add(model,Vec());auto* second=add(model,Vec(300,0));
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(600,0)));
    rack->deselectAll();rack->select(first,true);rack->select(second,true);owner->collapse();
    owner->getModule<beekapoo::Module>()->panelTheme.store(buttons ? 2 : 1);
    // Interleave exposure in reverse order; the prefixes follow saved module order.
    for(auto* source:{second,first}) {
      for(int id:buttons?std::vector<int>{2,3}:std::vector<int>{8,9,1})owner->exposeParameter(source->module->id,id);
    }
    auto check=[&](bool grouped) {
      if (grouped) {
        std::vector<std::pair<Vec, int>> reading;
        for (const auto& p : owner->parameters) {
          if (!buttons && p.paramId == 1) continue;
          int order = 0;
          for (const auto& member : owner->members) { ++order; if (member.id == p.id) break; }
          reading.push_back({p.knob->box.getCenter(), order * 1000 + p.paramId});
        }
        std::sort(reading.begin(), reading.end(), [](const std::pair<Vec, int>& a, const std::pair<Vec, int>& b) {
          return a.first.y != b.first.y ? a.first.y < b.first.y : a.first.x < b.first.x;
        });
        for (size_t i = 1; i < reading.size(); ++i)
          require(reading[i-1].second < reading[i].second,
                  "Numbered groups must read module then channel, left to right and top to bottom");
      }
      for(auto& p:owner->parameters) {
        int order=0;for(auto& member:owner->members){++order;if(member.id==p.id)break;}
        if(auto* k=dynamic_cast<beekapoo::ParametricKnob*>(p.knob)) {
          if(p.paramId==1) {
            if(grouped)require(k->numberLabel()==std::to_string(order),"Single unnumbered parameters use module numbers, never live values");
          } else require(k->numberLabel()==(grouped?std::to_string(order)+".":"")+std::to_string(p.paramId-5),"Knob badges namespace original channel numbers only across modules");
        } else if(auto* b=dynamic_cast<beekapoo::ExposedSwitch*>(p.knob)) {
          for(auto* child:b->children)if(auto* face=dynamic_cast<beekapoo::ExposedSwitch::Face*>(child))
            require(face->label()==(grouped?std::to_string(order)+".":"")+std::to_string(p.paramId+1),"Button faces namespace original channel numbers only across modules");
        }
      }
    };
    for(float width:{150.f,300.f,450.f,240.f}){owner->requestedWidth=width;owner->layoutControls();check(true);}
    auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
    capture(owner,output+(buttons?"/button-namespaces.png":"/knob-namespaces.png"),scale,false);
    owner->box.pos=pos;parent->addChild(owner);
    owner->arrangeByModule=true;owner->layoutControls();check(false);
    owner->arrangeByModule=false;owner->layoutControls();check(true);
    for(int id:buttons?std::vector<int>{2,3}:std::vector<int>{8,9,1})owner->toggleParameter(second->getParam(id));
    owner->layoutControls();check(false);
    rack->clear();APP->history->clear();
  }
  std::puts("Parameter namespaces: knobs/buttons, unchanged channel numbers, singleton names, reversed exposure, resizing, module blocks and removing a source passed");
}
// Resizing may abbreviate captions, never the source identity used for skins.
template<class Add,class Require>
void testBeekResizeSkins(const std::string& output,float scale,Add add,Require require) {
  auto* rack=APP->scene->rack;
  for(int example=0;example<2;++example) {
    rack->clear();APP->history->clear();
    auto* vco=add(plugin::getModel("Fundamental","VCO"),Vec());
    auto* random=add(plugin::getModel("Fundamental","Random"),Vec(180,0));
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(360,0)));
    rack->deselectAll();rack->select(vco,true);rack->select(random,true);owner->collapse();
    for(auto* source:{vco,random})for(auto* p:source->getParams()) {
      auto* q=p->getParamQuantity();
      bool wanted=source==vco?(q->name=="Frequency"||q->name=="Frequency modulation"||q->name=="FM mode")
                             :(q->name=="Internal trigger rate"||q->name=="Offset"||(example&&q->name=="Trigger probability"));
      if(!wanted)continue;
      if(q->name=="FM mode")q->name="Frequency modulation mode";
      if(q->name=="Offset")q->name="Channel 12 offset";
      q->setImmediateValue(q->getMinValue()+q->getRange()*.35f);
      owner->exposeParameter(source->module->id,p->paramId);
    }
    require(owner->parameters.size()==size_t(5+example),"Resize fixture must include long knob and switch labels");
    owner->expose(vco,vco->getInputs()[0]);owner->expose(vco,vco->getOutputs()[0]);
    owner->getModule<beekapoo::Module>()->panelTheme.store(example?2:1);
    owner->requestedWidth=360;owner->layoutControls();owner->step();
    auto fingerprint=[&] {
      std::vector<std::pair<std::string,std::vector<float>>> result;
      for(const auto& p:owner->parameters) {
        std::string identity;std::vector<float> geometry;
        if(auto* knob=dynamic_cast<beekapoo::ParametricKnob*>(p.knob)) {
          identity=knob->identity;
          for(auto point:knob->profile){geometry.push_back(point.x);geometry.push_back(point.y);}
          for(auto radius:knob->pointerRadii)geometry.push_back(radius);
          geometry.insert(geometry.end(),{float(knob->style.shape),float(knob->style.indicator),knob->style.pointer,float(knob->channelNumber),knob->style.lightness});
        } else if(auto* button=dynamic_cast<beekapoo::ExposedSwitch*>(p.knob)) {
          for(auto* child:button->children)if(auto* face=dynamic_cast<beekapoo::ExposedSwitch::Face*>(child)) {
            identity=std::to_string(face->shapeSeed);
            for(auto corner:face->cornerOffsets){geometry.push_back(corner.x);geometry.push_back(corner.y);}
            geometry.insert(geometry.end(),{face->box.size.x,face->box.size.y,face->upDepth,face->downDepth,face->borderWidth,button->skin.lightness});
          }
        }
        require(!identity.empty(),"Every control must participate in resize identity checks");
        geometry.push_back(p.knob->getParamQuantity()->getValue());
        result.push_back({identity,geometry});
      }
      return result;
    };
    auto original=fingerprint();
    // Cross abbreviation breakpoints in both directions, including minimum.
    for(int width:{45,60,75,90,120,180,270,360,270,120,75,45}) {
      owner->requestedWidth=width;owner->layoutControls();owner->step();
      require(fingerprint()==original,"Resize must preserve knob silhouettes, pointers, numbered identity, button geometry, shades and parameter values");
    }
    for(int width:{75,135,240}) {
      owner->requestedWidth=width;owner->layoutControls();owner->step();
      auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
      capture(owner,output+string::f("/resize-shapes-%d-%d.png",example,width),scale,false);
      owner->box.pos=pos;parent->addChild(owner);
    }
  }
  rack->clear();APP->history->clear();
  {
    auto* delay = add(plugin::getModel("Fundamental", "Delay"), Vec());
    auto* panel = static_cast<beekapoo::Beekapoo*>(
        add(modelBeekapooPreview, Vec(360, 0)));
    rack->deselectAll();
    rack->select(delay, true);
    panel->collapse();
    auto id = delay->module->id;
    for (int i = 0; i < 5; ++i) panel->exposeParameter(id, i);
    panel->setPanelArrangement(3);
    panel->setControlSize({{id, 0, 0}, {id, 0, 1}}, beekapoo::HugeSize);
    panel->setControlSize({{id, 0, 2}}, beekapoo::MediumSize);
    panel->getModule<beekapoo::Module>()->panelTheme.store(2);
    for (int width : {120, 240, 300, 450, 285}) {
      panel->requestedWidth = width;
      panel->layoutControls();
      panel->step();
      float diameters[5] = {};
      for (auto& p : panel->parameters)
        if (p.paramId < 5) diameters[p.paramId] = p.knob->box.size.x;
      require(diameters[0] > 0 && diameters[0] == diameters[1],
              "Delay Time and Feedback both Huge retain equal diameters");
      require(diameters[0] >= diameters[2], "Huge is at least as big as Medium");
    }
    auto* parent = panel->parent;
    auto pos = panel->box.pos;
    parent->removeChild(panel);
    panel->box.pos = Vec();
    capture(panel, output + "/delay-huge.png", scale, false);
    panel->box.pos = pos;
    parent->addChild(panel);
    rack->clear();
    APP->history->clear();
  }
  {
    auto* wave = add(plugin::getModel("Fundamental", "VCO2"), Vec());
    auto* delay = add(plugin::getModel("Fundamental", "Delay"), Vec(200,0));
    auto* panel = static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview, Vec(450,0)));
    rack->deselectAll();
    rack->select(wave,true);
    rack->select(delay,true);
    panel->collapse();
    auto w = wave->module->id, d = delay->module->id;
    panel->exposeParameter(w,3);
    for(int i=0;i<5;++i) panel->exposeParameter(d,i);
    panel->setPanelArrangement(1);
    panel->requestedWidth=435;
    panel->setControlSize({{d,0,0}},beekapoo::HugeSize);
    float last=0, peer=0;
    for(int size=beekapoo::SmallSize;size<=beekapoo::HugeSize;++size) {
      panel->setControlSize({{w,0,3}},size);
      panel->step();
      float current=0;
      for(auto& p:panel->parameters) {
        if(p.id==w && p.paramId==3) current=p.knob->box.size.x;
        if(p.id==d && p.paramId==0) peer=p.knob->box.size.x;
      }
      require(current>last,"Each manual size increases the solo wavetable knob");
      last=current;
    }
    require(last > 72 && peer > 72, "Huge grows beyond the former diameter at 29 HP");
    panel->requestedWidth=660;
    panel->layoutControls();
    panel->step();
    for(auto& p:panel->parameters) {
      if(p.id==w && p.paramId==3) last=p.knob->box.size.x;
      if(p.id==d && p.paramId==0) peer=p.knob->box.size.x;
    }
    require(last >= 105 && std::abs(last-peer)<5,"Huge matches across roomy blocks");
    beekapoo::Beekapoo::LabelSizeSlider heading(panel,true), caption(panel,false);
    heading.quantity->setValue(16);
    caption.quantity->setValue(10);
    json_t* settings = json_object();
    panel->customization.write(settings);
    beekapoo::PanelCustomization restored;
    restored.read(settings);
    json_decref(settings);
    require(restored.moduleLabelSize == 16 && restored.paramLabelSize == 10 &&
            restored.sizeFor({w,0,3}) == beekapoo::HugeSize,
            "Label limits and control sizes round-trip independently");
    panel->layoutControls();
    for(auto& label:panel->controlLabels) if(!label.targets.empty())
      require(label.fontSize==(label.targets.front().kind>=3?16:10),"Independent label limits");
    auto* parent=panel->parent;
    auto pos=panel->box.pos;
    parent->removeChild(panel);
    panel->box.pos=Vec();
    capture(panel,output+"/wave-huge.png",scale,false);
    panel->box.pos=pos;
    parent->addChild(panel);
    rack->clear();
    APP->history->clear();
  }
  std::puts("Resize skins: full source identity, continuous/snap knobs and switches, narrow/wide/back, both themes and unchanged source values passed");
}
#include "beekapoo-size-fuzz.hpp"
// Real Rack widget/text measurement at several compact widths, using long
// names found in the library checkout rather than short synthetic labels.
template<class Add,class Require>
void renderBeekLabels(const std::string& output,float scale,Add add,Require require) {
  if (std::getenv("BEEKAPOO_SIZE_FUZZ")) {
    fuzzBeekSizes(output,scale,add,require);
    return;
  }
  testBeekGroupedNumbers(output,scale,add,require);
  testBeekButtonNumbers(output,scale,add,require);
  testBeekNumberNamespaces(output,scale,add,require);
  testBeekMatrixLabels(output,scale,add,require);
  testBeekResizeSkins(output,scale,add,require);
  auto* rack=APP->scene->rack;
  auto* model=plugin::getModel("computerscare","demo-gain");
  const char* inputs[]={"Frequency modulation","Channel 12 CV input","Left clock input","High-pass filter input","Probability","1V/Octave pitch","Reset","Cutoff frequency","Threshold","Retrigger","External oscillator frequency","Right channel 2"};
  const char* outputs[]={"Right audio output","End of cycle","Sample and hold","Triangle"};
  int widths[]={90,120,180,285};
  for(int example=0;example<4;++example) {
    rack->clear();APP->history->clear();
    auto* child=add(model,Vec());
    child->module->paramQuantities[0]->name="Cutoff frequency";
    child->module->paramQuantities[5]->name="Channel";
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(300,0)));
    rack->deselectAll();rack->select(child,true);owner->collapse();
    for(int i=0;i<3;++i) {
      child->module->inputInfos[i]->name=inputs[example*3+i];
      owner->expose(child,child->getInput(i));
    }
    child->module->outputInfos[0]->name=outputs[example];owner->expose(child,child->getOutput(0));
    owner->exposeParameter(child->module->id,0);owner->exposeParameter(child->module->id,5);
    auto* state=owner->getModule<beekapoo::Module>();
    state->setPatchName("label "+std::to_string(example+1),true);state->panelTheme.store(example%2?2:1);
    owner->requestedWidth=widths[example];owner->layoutControls();owner->step();
    auto* parent=owner->parent;auto position=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
    capture(owner,output+string::f("/labels-%d.png",example+1),scale,false);
    owner->box.pos=position;parent->addChild(owner);
    int labelled=0;
    for(const auto& label:owner->controlLabels)if(label.required) {
      require(label.prepared&&label.readable&&!label.lines.empty(),"Every exposed jack must have a measured, rendered label");
      require(label.preparedSize>=6.5f,"Common library names must fit without microscopic labels");
      ++labelled;
    }
    require(labelled==4,"Every exposed input/output must reserve caption space");

  }
  // Ten controls / one output: the narrow and medium panels formerly lost
  // every caption despite room between the knobs (user's "shim peak" case).
  for(int example=0;example<4;++example) {
    rack->clear();APP->history->clear();
    std::vector<app::ModuleWidget*> sources;float x=0;
    for(const char* slug:{"VCO","VCO","Delay","Delay","Random"}) {
      auto* sourceModel=plugin::getModel("Fundamental",slug);require(sourceModel,"Parameter label previews need Fundamental loaded");
      auto* w=add(sourceModel,Vec(x,0));x+=w->box.size.x;sources.push_back(w);
    }
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(x+90,0)));
    rack->deselectAll();for(auto* w:sources)rack->select(w,true);owner->collapse();
    const char* names[]={"Frequency","Frequency modulation","Time","Time CV","Internal trigger rate","Trigger probability"};
    for(int i=0;i<5;++i)for(int j=0;j<2;++j) {
      std::string name=names[(i/2)*2+j];
      if(example==3&&j==1&&i==1)name="FM mode";
      if(example==3&&j==1&&i==4)name="Offset";
      bool found=false;
      for(auto* p:sources[i]->getParams())if(p->getParamQuantity()->name==name) {
        auto* q=p->getParamQuantity();q->setImmediateValue(q->getMinValue()+q->getRange()*float((i*5+j*3+example)%11)/10.f);
        owner->exposeParameter(p->module->id,p->paramId);found=true;break;
      }
      require(found,"Dense label fixture needs its real named control");
    }
    owner->expose(sources[2],sources[2]->getOutputs()[0]);
    int widths[]={90,135,270,180};
    auto* state=owner->getModule<beekapoo::Module>();
    state->setPatchName(beekapoo::generated::name(20261123+example*157),true);state->panelTheme.store(example%2?2:1);
    owner->requestedWidth=widths[example];owner->layoutControls();owner->step();
    auto* parent=owner->parent;auto pos=owner->box.pos;parent->removeChild(owner);owner->box.pos=Vec();
    capture(owner,output+string::f("/param-labels-%d.png",example+1),scale,false);
    owner->box.pos=pos;parent->addChild(owner);
    int captions=0;
    for(const auto& label:owner->controlLabels)if(!label.required) {
      require(label.prepared&&label.readable&&!label.lines.empty(),"Dense parameter captions must actually render, not just reserve space");
      require(label.preparedSize>=8.f,"Dense parameter labels must remain readable");++captions;
    }
    require(captions==(example==3?7:6),"Every parameter family needs a caption at these widths");
  }
  for(int width:{60,90,120,180,300})for(int count:{1,3,5,8,16}) {
    rack->clear();APP->history->clear();
    auto* child=add(model,Vec());
    auto* owner=static_cast<beekapoo::Beekapoo*>(add(modelBeekapooPreview,Vec(600,0)));
    rack->deselectAll();rack->select(child,true);owner->collapse();
    for(int i=0;i<count;++i)owner->expose(child,child->getInput(i));
    for(int i=0;i<3;++i)owner->expose(child,child->getOutput(i));
    for(int i=0;i<5;++i)owner->exposeParameter(child->module->id,i);
    owner->requestedWidth=width;owner->layoutControls();owner->step();
    int labelled=0;
    for(const auto& label:owner->controlLabels)if(label.required) {
      require(label.width>=14&&label.maxHeight>=8,"Dense grids must reserve usable label rectangles");
      ++labelled;
    }
    require(labelled<=count+3,"Each exposed port has at most one caption");
    for(const auto& p:owner->ports) {
      require(p.face->visible,"Physical minimum must retain every exposed port");
      auto* block=p.input?owner->inputFrame:owner->outputFrame;
      auto region=beekapoo::Beekapoo::frameContent(block);
      bool hasCaption=false;
      for(const auto& label:owner->controlLabels)if(label.required&&label.output==!p.input&&std::abs(label.pos.x-p.face->box.getCenter().x)<.01f&&label.pos.y>=p.face->box.getBottom()&&label.pos.y-p.face->box.getBottom()<10)hasCaption=true;
      // Missing captions are permitted only in physically packed rows.
      if(!hasCaption)require(region.size.y/float((p.input?count:3))<34,"A roomy port block must retain its labels");
    }
  }
  rack->clear();APP->history->clear();
  std::puts("Beek labels: long library names, all exposed input/output captions, small widths passed");
}
