#pragma once
inline void renderBeekKnobSamples(const std::string& output,float scale) {
  const std::vector<std::string> names={"Frequency","Cutoff frequency","Resonance","Pulse width","Gain","Frequency modulation","Channel 1 CV","Channel 2 CV","Attack","Decay","Time","Spread","Steps","Octave","Fine"};
  const std::vector<std::string> sources={"Fundamental/VCO","Fundamental/VCF","Fundamental/VCF","Fundamental/VCO","Fundamental/VCA-1","Fundamental/LFO","Fundamental/8vert","Fundamental/8vert","Fundamental/ADSR","Fundamental/ADSR","Fundamental/Delay","computerscare/VolyPector","Fundamental/SEQ3","AudibleInstruments/Plaits","Fundamental/VCO"};
  const std::vector<std::vector<std::string>> patches={
    {"Fundamental/VCO","Fundamental/LFO","Fundamental/VCF"},
    {"Fundamental/VCO","Fundamental/VCO","Fundamental/VCA-1","Fundamental/Delay"},
    {"Fundamental/8vert","Fundamental/ADSR","computerscare/SlolyPit"},
    {"Fundamental/ADSR","Fundamental/Delay","computerscare/VolyPector"},
    {"AudibleInstruments/Plaits","Fundamental/SEQ3","Fundamental/VCO"}
  };
  // Curate the spectrum using real module collections, never forced artwork.
  const int shapes[]={1,6,7,6,1,6,0,3,8,6,6,6,1,6,5};
  const int sides[]={3,0,0,0,4,0,0,0,0,0,0,0,5,0,0};
  const std::vector<std::string> pool={"Fundamental/VCO","Fundamental/LFO","Fundamental/VCF","Fundamental/VCA-1","Fundamental/ADSR","Fundamental/Delay","Fundamental/8vert","Fundamental/SEQ3","computerscare/SlolyPit","AudibleInstruments/Plaits"};
  engine::Module module;module.config(15,0,0,0);
  struct Sheet : widget::Widget {
    std::vector<std::string> names,sources;
    void draw(const DrawArgs& args) override {
      auto font=computerscare::type::font();
      for(int i=0;i<15;++i) {
        float x=(i%5)*150,y=(i/5)*145;bool dark=i%2;
        nvgBeginPath(args.vg);nvgRect(args.vg,x,y,150,145);
        nvgFillColor(args.vg,dark?nvgRGB(37,37,37):nvgRGB(214,214,214));nvgFill(args.vg);
        if(!font)continue;
        nvgFontFaceId(args.vg,font->handle);nvgFontSize(args.vg,13);
        nvgTextAlign(args.vg,NVG_ALIGN_CENTER|NVG_ALIGN_TOP);
        nvgFillColor(args.vg,dark?nvgRGB(235,235,235):nvgRGB(28,28,28));
        nvgTextBox(args.vg,x+7,y+97,136,names[i].c_str(),nullptr);
        nvgFontSize(args.vg,8);nvgFillColor(args.vg,dark?nvgRGB(164,164,164):nvgRGB(94,94,94));
        nvgText(args.vg,x+75,y+131,sources[i].c_str(),nullptr);
      }
      widget::Widget::draw(args);
    }
  } sheet;
  sheet.names=names;sheet.sources=sources;sheet.box.size=Vec(750,435);
  for(int i=0;i<15;++i) {
    bool discrete=i==12||i==13;float maximum=discrete?8.f:1.f;
    auto* q=module.configParam(i,0,maximum,0,names[i]);q->snapEnabled=discrete;
    float value=maximum*float((i*7+3)%19)/18.f;
    module.params[i].setValue(discrete?std::round(value):value);
    auto* knob=new beekapoo::ParametricKnob;
    knob->module=&module;knob->paramId=i;knob->initParamQuantity();knob->snap=discrete;
    int group=i/3;
    auto identity=beekapoo::patchIdentity(patches[group],{{0,group%3,1,0},{1,1,2,group%4}});
    for(unsigned sample=0;;++sample) {
      auto style=beekapoo::controlStyle(names[i],sources[i],identity);
      if(style.shape==shapes[i]&&(!sides[i]||3+style.lobes%3==sides[i]))break;
      if(sample>=4096)throw std::runtime_error("Unable to find knob spectrum family");
      std::vector<std::string> collection={sources[i]};
      uint64_t hash=beekapoo::mixIdentity(sample,i/3);
      for(unsigned m=0;m<2+sample%8;++m) {
        hash=beekapoo::mixIdentity(hash,m+1);
        collection.push_back(pool[hash%pool.size()]);
      }
      identity=beekapoo::patchIdentity(collection,{{0,group%3,1,0},{1,1,2,group%4}});
    }
    knob->setIdentity(names[i],sources[i],identity);knob->setDark(i%2);knob->step();
    float size=68+float((i*3)%5)*3;
    auto* transform=new widget::TransformWidget;
    transform->box=Rect(Vec((i%5)*150+75-size/2,(i/5)*145+48-size/2),Vec(size,size));
    transform->scale(Vec(size/24,size/24));transform->addChild(knob);sheet.addChild(transform);
  }
  capture(&sheet,output+"/knobs-15.png",scale,false);
}
inline void renderBeekKnobNumbers(const std::string& output,float scale) {
  engine::Module module;module.config(12,0,0,0);
  struct Sheet : widget::Widget {
    void draw(const DrawArgs& args) override {
      for(int i=0;i<12;++i){nvgBeginPath(args.vg);nvgRect(args.vg,(i%3)*120,(i/3)*110,120,110);nvgFillColor(args.vg,i%2?nvgRGB(37,37,37):nvgRGB(214,214,214));nvgFill(args.vg);}
      widget::Widget::draw(args);
    }
  } sheet;sheet.box.size=Vec(360,440);
  for(int row=0;row<4;++row) {
    beekapoo::PatchIdentity identity;
    for(int candidate=0;;++candidate) {
      identity=beekapoo::patchIdentity({"Maker "+std::to_string(candidate)+"/VCO"},{});
      if(beekapoo::mixIdentity(identity.manufacturerTypes,0x6e756d626572ull)%4==unsigned(row))break;
    }
    for(int col=0;col<3;++col) {
      int i=row*3+col;
      std::string name=col==0?"Channel "+std::to_string(row+1)+" level":col==1?"Steps":"Channel 16 CV";
      auto* q=module.configParam(i,0,16,0,name);q->snapEnabled=col==1;module.params[i].setValue(9+row);
      auto* knob=new beekapoo::ParametricKnob;knob->module=&module;knob->paramId=i;knob->initParamQuantity();knob->snap=col==1;
      knob->setGroupedNumber(true);
      knob->setIdentity(name,col==1?"Sequencer":"VCA",identity);knob->setDark(i%2);knob->step();
      auto* transform=new widget::TransformWidget;transform->box=Rect(Vec(col*120+24,row*110+19),Vec(72,72));
      transform->scale(Vec(3,3));transform->addChild(knob);sheet.addChild(transform);
    }
  }
  capture(&sheet,output+"/knob-numbers.png",scale,false);
}
inline void renderBeekNewKnobs(const std::string& output,float scale,bool strokes=false) {
  struct Sheet : widget::Widget {
    void draw(const DrawArgs& args) override {
      auto font=computerscare::type::font();
      for(int i=0;i<15;++i) {
        float x=(i%5)*140,y=(i/5)*140;bool dark=i%2;
        nvgBeginPath(args.vg);nvgRect(args.vg,x,y,140,140);
        nvgFillColor(args.vg,dark?nvgRGB(37,37,37):nvgRGB(214,214,214));nvgFill(args.vg);
        if(font) {
          nvgFontFaceId(args.vg,font->handle);nvgFontSize(args.vg,16);
          nvgTextAlign(args.vg,NVG_ALIGN_CENTER|NVG_ALIGN_MIDDLE);
          nvgFillColor(args.vg,dark?nvgRGB(230,230,230):nvgRGB(28,28,28));
          nvgText(args.vg,x+70,y+121,std::to_string(i+1).c_str(),nullptr);
        }
      }
      widget::Widget::draw(args);
    }
  } sheet;
  sheet.box.size=Vec(700,420);
  engine::Module module;module.config(15,0,0,0);
  const std::vector<std::string> pool={"Fundamental/LFO","Fundamental/VCF","Fundamental/Delay","Fundamental/8vert","Fundamental/ADSR","Fundamental/VCMixer","computerscare/SlolyPit"};
  const char* names[]={"Frequency","Resonance","Cutoff","Pulse width","Attack","Decay","Time","Gain","Level","Frequency modulation","Tune","Drive","Spread","Shape","Fine"};
  const int shapes[]={6,6,6,6,6,6,6,6,0,6,6,6,5,1,7};
  const char* marks[]={"Edge blob","Twin stroke","Ladder","Zigzag","Coil","Rim patch","Wedge","Fin","Tab","Blade","Broken ring","Beads","Bent arm","Hatched","Twin stroke"};
  for(int i=0;i<15;++i) {
    auto wanted=i==14?beekapoo::KnobMark::TwinStroke:beekapoo::KnobMark(i+1);
    if(strokes)wanted=i<5?beekapoo::KnobMark::Beads:i<10?beekapoo::KnobMark::Zigzag:beekapoo::KnobMark::Coil;
    beekapoo::PatchIdentity identity;
    bool found=false;
    for(unsigned sample=0;sample<100000;++sample) {
      std::vector<std::string> modules={"Fundamental/VCO"};
      auto seed=beekapoo::mixIdentity(sample,i+21);
      for(unsigned j=0;j<2+sample%7;++j) {seed=beekapoo::mixIdentity(seed,j+1);modules.push_back(pool[seed%pool.size()]);}
      identity=beekapoo::patchIdentity(modules,{{0,int(sample%4),1,int(sample%2)}});
      auto style=beekapoo::controlStyle(names[i],"Fundamental/VCO",identity);
      auto mark=beekapoo::knobMarkStyle(beekapoo::controlHash(beekapoo::paramFamily(names[i])),beekapoo::controlHash("Fundamental/VCO"),identity);
      const float weights[]={.55f,.85f,1.2f,1.6f,2.f};
      const int caps[]={NVG_ROUND,NVG_BUTT,NVG_SQUARE};
      bool detail=!strokes||i<5||(mark.width==weights[i%5]&&mark.cap==caps[i%3]&&!mark.tipDot);
      if(mark.kind==wanted&&style.shape==(strokes?6:shapes[i])&&detail){found=true;break;}
    }
    if(!found)throw std::runtime_error("Missing new knob family in hash spectrum");
    module.configParam(i,0,1,.5f,names[i]);
    module.params[i].setValue(i%3==0?.46f:i%3==1?.57f:.5f);
    auto* knob=new beekapoo::ParametricKnob;knob->module=&module;knob->paramId=i;knob->initParamQuantity();
    knob->setIdentity(names[i],"Fundamental/VCO",identity);knob->setDark(i%2);knob->step();
    auto* transform=new widget::TransformWidget;transform->box=Rect(Vec(i%5*140+25,i/5*140+13),Vec(90,90));
    transform->scale(Vec(90.f/24,90.f/24));transform->addChild(knob);sheet.addChild(transform);
    if(strokes) {
      auto* small=new beekapoo::ParametricKnob;small->module=&module;small->paramId=i;small->initParamQuantity();
      small->setIdentity(names[i],"Fundamental/VCO",identity);small->setDark(i%2);small->step();
      small->box.pos=Vec(i%5*140+108,i/5*140+84);sheet.addChild(small);
    }
    std::printf("New knob %d: %s (shape %d)\n",i+1,strokes?(i<5?"Beads":i<10?"Zigzag":"Coil"):marks[i],knob->style.shape);
  }
  capture(&sheet,output+(strokes?"/knob-strokes-15.png":"/new-knobs-15.png"),scale,false);
}

inline void renderBeekKnobRotation(const std::string& output, float scale) {
  engine::Module module;module.config(12,0,0,0);
  struct Sheet:widget::Widget {
    void draw(const DrawArgs& args) override {
      auto font=computerscare::type::font();
      for(int row=0;row<4;++row) {
        bool dark=row%2;
        nvgBeginPath(args.vg);nvgRect(args.vg,0,row*130,420,130);
        nvgFillColor(args.vg,dark?nvgRGB(37,37,37):nvgRGB(214,214,214));nvgFill(args.vg);
        if(font)for(int col=0;col<3;++col) {
          nvgFontFaceId(args.vg,font->handle);nvgFontSize(args.vg,13);
          nvgTextAlign(args.vg,NVG_ALIGN_CENTER|NVG_ALIGN_TOP);
          nvgFillColor(args.vg,dark?nvgRGB(235,235,235):nvgRGB(28,28,28));
          auto label=string::f("%d / %d%%",row+1,20+col*30);
          nvgText(args.vg,col*140+70,row*130+108,label.c_str(),nullptr);
        }
      }
      widget::Widget::draw(args);
    }
  } sheet;sheet.box.size=Vec(420,520);
  const int shapes[]={3,1,6,5};
  const char* pool[]={"Fundamental/LFO","Fundamental/VCF","Fundamental/Delay","Fundamental/8vert","Fundamental/ADSR"};
  for(int row=0;row<4;++row) {
    beekapoo::PatchIdentity identity;bool found=false;
    for(int seed=0;seed<10000;++seed) {
      // Module-set identity chooses the silhouette, wiring chooses its details.
      std::vector<std::string> modules={"Fundamental/VCO"};
      auto hash=beekapoo::mixIdentity(seed,row+1);
      for(int j=0;j<1+seed%9;++j){hash=beekapoo::mixIdentity(hash,j+1);modules.push_back(pool[hash%5]);}
      identity=beekapoo::patchIdentity(modules,{{0,seed%4,1,0}});
      auto style=beekapoo::controlStyle("Frequency","Fundamental/VCO",identity);
      if(style.shape==shapes[row]&&style.bevel>.85f){found=true;break;}
    }
    if(!found)throw std::runtime_error("Missing rotation sample shape");
    for(int col=0;col<3;++col) {
      int i=row*3+col;
      module.configParam(i,0,1,.2f+col*.3f,"Frequency");
      auto* knob=new beekapoo::ParametricKnob;knob->module=&module;knob->paramId=i;knob->initParamQuantity();
      knob->setIdentity("Frequency","Fundamental/VCO",identity);knob->setDark(row%2);knob->step();
      auto* transform=new widget::TransformWidget;
      transform->box=Rect(Vec(col*140+25,row*130+12),Vec(90,90));
      transform->scale(Vec(90.f/24,90.f/24));transform->addChild(knob);sheet.addChild(transform);
    }
  }
  capture(&sheet,output+"/knob-rotation.png",scale,false);
}

inline void renderBeekCircularKnobs(const std::string& output, float scale, bool normal = false) {
  const int count=normal?16:25, columns=normal?4:5;
  struct Sheet : widget::Widget {
    int count=25, columns=5;
    void draw(const DrawArgs& args) override {
      auto font=computerscare::type::font();
      for(int i=0;i<count;++i) {
        float x=(i%columns)*132,y=(i/columns)*132;bool dark=i%2;
        nvgBeginPath(args.vg);nvgRect(args.vg,x,y,132,132);
        nvgFillColor(args.vg,dark?nvgRGB(37,37,37):nvgRGB(214,214,214));nvgFill(args.vg);
        if(font) {
          nvgFontFaceId(args.vg,font->handle);nvgFontSize(args.vg,15);
          nvgTextAlign(args.vg,NVG_ALIGN_CENTER|NVG_ALIGN_MIDDLE);
          nvgFillColor(args.vg,dark?nvgRGB(230,230,230):nvgRGB(28,28,28));
          nvgText(args.vg,x+66,y+115,std::to_string(i+1).c_str(),nullptr);
        }
      }
      widget::Widget::draw(args);
    }
  } sheet;
  sheet.count=count;sheet.columns=columns;sheet.box.size=Vec(columns*132,columns*132);
  engine::Module module;module.config(count,0,0,0);
  const char* names[]={"Frequency","Cutoff","Resonance","Gain","Time"};
  const std::vector<std::string> pool={"Fundamental/LFO","Fundamental/VCF","Fundamental/Delay","Fundamental/8vert","Fundamental/ADSR","Fundamental/VCMixer","computerscare/SlolyPit","AudibleInstruments/Plaits"};
  for(int i=0;i<count;++i) {
    const std::string name=names[i%5],source="Fundamental/VCO";
    beekapoo::PatchIdentity identity;bool found=false;
    for(unsigned sample=0;sample<100000;++sample) {
      std::vector<std::string> modules={source};auto seed=beekapoo::mixIdentity(sample,i+301);
      for(unsigned j=0;j<2+sample%7;++j){seed=beekapoo::mixIdentity(seed,j+1);modules.push_back(pool[seed%pool.size()]);}
      identity=beekapoo::patchIdentity(modules,{{0,int(sample%4),1,int(sample%2)}});
      auto style=beekapoo::controlStyle(name,source,identity);
      auto mark=beekapoo::knobMarkStyle(beekapoo::controlHash(beekapoo::paramFamily(name)),beekapoo::controlHash(source),identity);
      // Select existing circular styles; never override production artwork.
      bool conventional=normal||i%5<3;
      if(style.shape==6&&style.border==i%4&&!mark.projects()&&
         (!normal||(style.indicator<2&&!style.tipDot))&&
         (conventional?mark.kind==beekapoo::KnobMark::Original:mark.kind!=beekapoo::KnobMark::Original)) {found=true;break;}
    }
    if(!found)throw std::runtime_error("Missing circular knob sample");
    module.configParam(i,0,1,float((i*7+4)%23)/22.f,name);
    auto* knob=new beekapoo::ParametricKnob;knob->module=&module;knob->paramId=i;knob->initParamQuantity();
    knob->setIdentity(name,source,identity);knob->setDark(i%2);knob->step();
    auto* transform=new widget::TransformWidget;transform->box=Rect(Vec(i%columns*132+25,i/columns*132+14),Vec(82,82));
    transform->scale(Vec(82.f/24,82.f/24));transform->addChild(knob);sheet.addChild(transform);
  }
  capture(&sheet,output+(normal?"/normal-knobs-16.png":"/circular-knobs-25.png"),scale,false);
}

inline void renderBeekKnobSpectrum(const std::string& output, float scale) {
  const char* mode=std::getenv("BEEKAPOO_KNOBS_ONLY");
  if(mode&&std::string(mode)=="normal") {renderBeekCircularKnobs(output,scale,true);return;}
  if(mode&&std::string(mode)=="circles") {renderBeekCircularKnobs(output,scale);return;}
  if(mode&&std::string(mode)=="strokes") {renderBeekNewKnobs(output,scale,true);return;}
  if(mode&&std::string(mode)=="rotation") {renderBeekKnobRotation(output,scale);return;}
  if(mode&&std::string(mode)=="new") {renderBeekNewKnobs(output,scale);return;}
  if(mode&&std::string(mode)=="numbers") {renderBeekKnobNumbers(output,scale);return;}
  if(mode&&std::string(mode)=="15") {renderBeekKnobSamples(output,scale);return;}
  engine::Module module;
  module.config(96,0,0,0);
  struct Sheet : widget::Widget {
    void draw(const DrawArgs& args) override {
      nvgBeginPath(args.vg);nvgRect(args.vg,0,0,box.size.x,box.size.y);
      nvgFillColor(args.vg,nvgRGB(214,214,214));nvgFill(args.vg);
      widget::Widget::draw(args);
    }
  } sheet;
  sheet.box.size=Vec(924,624);
  const char* names[]={"Frequency","Resonance","Cutoff frequency","Pulse width","Decay","Gain","Spread","Shape","Tempo","Drive","Fine","Level"};
  const std::vector<std::vector<std::string>> patches={
    {"Fundamental/VCO","Fundamental/LFO","Fundamental/VCF"},
    {"Fundamental/ADSR","Fundamental/VCMixer","Fundamental/Delay","Fundamental/VCO"},
    {"computerscare/VolyPector","Fundamental/VCO","Fundamental/VCO","AudibleInstruments/Plaits"},
    {"Fundamental/SEQ3","computerscare/SlolyPit","Fundamental/8vert"}
  };
  std::array<int,9> families{};
  for(int i=0;i<96;++i) {
    int row=i/12,col=i%12;
    bool discrete=row>=6;
    float maximum=discrete?float(3+col):1.f;
    auto* q=module.configParam(i,0,maximum,0,names[col]);
    q->snapEnabled=discrete;
    float value=maximum*float((i*7+3)%19)/18.f;
    module.params[i].setValue(discrete?std::round(value):value);
    auto* knob=new beekapoo::ParametricKnob;
    knob->module=&module;knob->paramId=i;knob->initParamQuantity();knob->snap=discrete;
    auto types=patches[row%patches.size()];
    if(row>=4)types.push_back(types.front());
    auto identity=beekapoo::patchIdentity(types,{{0,row%3,1,0},{1,1,2,col%4}});
    knob->setIdentity(names[col],types[col%types.size()],identity);
    knob->step();
    ++families[knob->style.shape];
    for(const auto& point:knob->profile)
      if(point.norm()+knob->style.bevel>11.51f)throw std::runtime_error("Knob silhouette exceeds its hitbox");
    if(std::abs(knob->style.ink-knob->style.color().r)<.2f)throw std::runtime_error("Knob indicator lacks contrast");
    float size=49+float((i*3)%5)*2;
    auto* transform=new widget::TransformWidget;
    transform->box=Rect(Vec(12+col*75+(60-size)/2,12+row*75+(60-size)/2),Vec(size,size));
    transform->scale(Vec(size/24,size/24));transform->addChild(knob);sheet.addChild(transform);
  }
  capture(&sheet,output+"/knobs-only.png",scale,false);
  std::fprintf(stderr,"Knob spectrum: %d circles, %d squares, %d skew squares, %d lopsided, %d polygons, %d lobed, %d notched, %d curved squares, %d split polygons\n",families[6],families[0],families[3],families[5],families[1],families[2],families[4],families[7],families[8]);
}

template<class Require>
void testBeekKnobRendering(const std::string& output,float scale,Require require) {
  {
    beekapoo::ParametricKnob a,b;
    auto single=beekapoo::patchIdentity({"Maker/VCO"},{});
    auto multiple=beekapoo::patchIdentity({"Maker/LFO","Maker/LFO","Maker/Filter"},{{0,1,2,3}});
    a.setIdentity("Channel 1 level","Maker/VCO",single);b.setIdentity("Channel 8 CV","Maker/Filter",multiple);
    require(a.numberCorner==b.numberCorner,"Number placement must depend only on the unique manufacturers, not counts, modules, cables or parameter names");
    std::set<unsigned> positions;
    for(int i=0;i<32;++i) {
      a.setIdentity("Steps","Sequencer",beekapoo::patchIdentity({"Maker "+std::to_string(i)+"/VCO"},{}));positions.insert(a.numberCorner);
      auto p=a.numberPosition();require(p.x>=3.5f&&p.x<=20.5f&&p.y>=3.5f&&p.y<=20.5f,"Number corner must fit in its existing layout cell");
    }
    require(positions.size()==4,"Different manufacturer sets must provide all four outside number positions");
  }
  int round=0,elongated=0,total=0;
  std::array<int,4> borders{};
  std::set<int> checkedEdges;
  for(int seed=0;seed<400;++seed) {
    auto patch=beekapoo::patchIdentity({"Maker/VCO","Maker/Filter "+std::to_string(seed)},{});
    for(const char* label:{"Frequency","Cutoff","Resonance","Gain","Attack","Decay","Level","Drive"}) {
      auto style=beekapoo::controlStyle(label,"Maker/VCO",patch);
      auto related=beekapoo::controlStyle(label,"Maker/LFO",patch);
      ++total;round+=style.shape==6;elongated+=std::min(style.aspectX,style.aspectY)<.88f;
      ++borders[style.border];
      if(style.shape==1||style.shape==7||style.shape==8) {
        int sides=style.shape==1?3+style.lobes%3:style.shape;
        if(checkedEdges.insert(sides).second) {
          beekapoo::ParametricKnob knob;knob.setIdentity(label,"Maker/VCO",patch);
          int corners=0;
          for(size_t i=0;i<knob.profile.size();++i) {
            auto a=knob.profile[i],b=knob.profile[(i+1)%knob.profile.size()],c=knob.profile[(i+2)%knob.profile.size()];
            auto u=b-a,v=c-b;
            corners+=std::abs(u.x*v.y-u.y*v.x)>.0001f;
            require(a.norm()+style.bevel<=11.51f,"Straight and hybrid knobs must fit at every rotation");
          }
          if(style.shape==1)require(corners==sides,"Polygons must keep exactly their original straight edges and corners");
          else if(style.shape==8)require(corners==6,"Triangle/hexagon hybrid must retain six straight edges");
          else require(corners>6&&corners<20,"Curved square must retain three straight sides and only one curved side");
        }
      }
      require(style.border==related.border&&style.ridges==related.ridges&&style.borderWidth==related.borderWidth,"Related parameters must share edge treatments across source modules");
      if(style.shape==6)require(style.aspectX==1&&style.aspectY==1,"Normal circles must never be stretched");
    }
    auto a=beekapoo::controlStyle("Channel 1 level","Maker/VCO",patch),b=beekapoo::controlStyle("Channel 4 level","Maker/VCO",patch);
    require(a.shape==b.shape&&a.border==b.border&&a.ridges==b.ridges,"Numbered families must share their shape and rim");
  }
  require(checkedEdges.size()==5,"All polygon and mixed-edge families must occur in the hash spectrum");
  require(round>total*.45&&round<total*.55,"Circles must account for about half the generated styles");
  require(elongated<total*.10,"Oblong controls must remain uncommon");
  for(int count:borders)require(count>total*.1,"All four edge treatments must remain available");
  std::fprintf(stderr,"Knob family checks: %d/%d circles, %d oblong; shared borders passed\n",round,total,elongated);
  engine::Module module;module.config(1,0,0,0);module.configParam(0,0,1,.25f,"Position");
  widget::Widget sheet;sheet.box.size=Vec(300,75);
  std::vector<beekapoo::ParametricKnob*> knobs;
  for(int i=0;i<4;++i) {
    auto* knob=new beekapoo::ParametricKnob;
    knob->module=&module;knob->paramId=0;knob->initParamQuantity();
    knob->setIdentity("Frequency modulation","Fundamental/VCO");
    knob->style.indicator=i;knob->mark.kind=beekapoo::KnobMark::Original;
    knobs.push_back(knob);
    auto* scaled=new widget::TransformWidget;scaled->box=Rect(Vec(12+i*74,12),Vec(50,50));scaled->scale(Vec(2,2));scaled->addChild(knob);sheet.addChild(scaled);
  }
  for(float value:{.12f,.39f,.76f}) {
    module.params[0].setValue(value);
    for(auto* knob:knobs) {
      knob->step();
      // Unlike capture(), this uses a top-level draw. Rack refuses a rotated
      // FramebufferWidget; rendering its children directly would hide that bug.
      APP->window->fbCount()=0;
      auto* vg=APP->window->vg;nvgBeginFrame(vg,100,100,1);
      widget::Widget::DrawArgs args;args.vg=vg;args.clipBox=Rect(Vec(),Vec(24,24));args.fb=nullptr;
      knob->draw(args);nvgEndFrame(vg);
      require(knob->faceBuffer->getImageHandle()>=0&&!knob->faceBuffer->dirty,"Rotated knob body must render through Rack's live framebuffer path");
      for(const auto& point:knob->profile)require(point.norm()+knob->style.bevel<=11.51f,"Whole rotating knob must stay inside its hitbox at every angle");
    }
    capture(&sheet,output+string::f("/knob-markers-%d.png",int(value*100)),scale,false);
  }
  std::array<int,15> marks{};
  for(unsigned seed=0;seed<2048;++seed) {
    auto identity=beekapoo::patchIdentity({"Fundamental/VCO","Maker/Filter "+std::to_string(seed)},{});
    beekapoo::ParametricKnob a,b;
    a.setIdentity("Channel 1 level","Fundamental/VCO",identity);
    b.setIdentity("Channel 2 level","Fundamental/VCO",identity);
    ++marks[int(a.mark.kind)];
    require(a.mark.kind==b.mark.kind&&a.mark.width==b.mark.width,"Numbered controls share new marker families");
    float radius=*std::max_element(a.pointerRadii.begin(),a.pointerRadii.end());
    float padding=a.mark.kind==beekapoo::KnobMark::Original?a.style.bevel:std::max(a.style.bevel,a.mark.width*1.2f);
    float extent=radius*(a.mark.projects()?1.23f:1.f)+padding;
    require(extent<=12.f,"New marker protrusions fit the full rotational envelope");
    auto original=a.profile;auto kind=a.mark.kind;
    a.box.size=Vec(12,12);a.step();a.box.size=Vec(72,72);a.step();
    require(a.profile==original&&a.mark.kind==kind,"Resizing retains new knob shape and marker identity");
  }
  require(marks[0]>1200&&marks[0]<1600,"Existing knob markers remain the majority");
  for(int count:marks)require(count>0,"Every old/new marker family remains reachable");
  for(int kind=1;kind<=14;++kind) {
    auto* knob=knobs.front();knob->mark.kind=beekapoo::KnobMark(kind);
    for(float value:{0.f,.5f,1.f}) {
      module.params[0].setValue(value);knob->step();knob->faceBuffer->setDirty();
      APP->window->fbCount()=0;auto* vg=APP->window->vg;nvgBeginFrame(vg,100,100,1);
      widget::Widget::DrawArgs args;args.vg=vg;args.clipBox=Rect(Vec(),Vec(24,24));args.fb=nullptr;
      knob->draw(args);nvgEndFrame(vg);
      require(knob->faceBuffer->getImageHandle()>=0&&!knob->faceBuffer->dirty,"Every new marker draws through the live framebuffer at min/mid/max");
    }
  }
  std::puts("Rotating knob bodies, live framebuffer rendering, bounded geometry and marker variants passed");
}
