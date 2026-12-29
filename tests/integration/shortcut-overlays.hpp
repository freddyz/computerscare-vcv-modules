#pragma once
// Render the real shared painter, with key events dispatched through each
// module's native handler. No physical keyboard state is required for captures.
struct ShortcutCapture : widget::Widget {
  app::ModuleWidget* target=nullptr;
  std::function<void(const DrawArgs&)> paint;
  void draw(const DrawArgs& args) override {
    nvgBeginPath(args.vg);nvgRect(args.vg,0,0,box.size.x,box.size.y);
    nvgFillColor(args.vg,settings::preferDarkPanels?nvgRGB(40,43,43):nvgRGB(205,208,207));nvgFill(args.vg);
    widget::Widget::draw(args);
  }
  void drawLayer(const DrawArgs& args,int layer) override {
    widget::Widget::drawLayer(args,layer);
    if(layer==1) {
      nvgSave(args.vg);nvgTranslate(args.vg,target->box.pos.x,target->box.pos.y);paint(args);nvgRestore(args.vg);
    }
  }
};
inline void captureShortcuts(app::ModuleWidget* target,const std::string& path,float scale,
                             std::function<void(const widget::Widget::DrawArgs&)> paint) {
  target->step();
  auto* parent=target->parent;auto position=target->box.pos;
  if(parent)parent->removeChild(target);
  ShortcutCapture frame;frame.target=target;frame.paint=paint;
  target->box.pos=Vec(18,48);frame.box.size=Vec(target->box.size.x+510,470);
  frame.addChild(target);capture(&frame,path,scale,false);frame.removeChild(target);
  target->box.pos=position;if(parent)parent->addChild(target);
}
inline void renderShortcutOverlays(plugin::Plugin& plugin,const std::string& output,float scale) {
  auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
  auto key=[&](app::ModuleWidget* w,int code,int mods=0,int action=GLFW_PRESS) {
    widget::EventContext context;widget::Widget::HoverKeyEvent e;
    e.context=&context;e.key=code;e.mods=mods;e.action=action;w->onHoverKey(e);
    require(e.isConsumed(),"Both help keys must be consumed by the module");
  };
  const bool dark=settings::preferDarkPanels;
  for(int i=0;i<3;++i) {
    settings::preferDarkPanels=i==1;
    auto* model=i==0?modelPhlooperPreview:i==1?modelBlunchPreview:modelVolyMultiPreview;
    model->plugin=&plugin;
    auto* m=model->createModule();APP->engine->addModule(m);
    auto w=std::unique_ptr<app::ModuleWidget>(model->createModuleWidget(m));
    w->step();
    std::vector<float> values;for(auto& p:m->params)values.push_back(p.getValue());
    for(int code:{GLFW_KEY_F2,GLFW_KEY_GRAVE_ACCENT}) {
      key(w.get(),code);key(w.get(),code,0,GLFW_REPEAT);key(w.get(),code,0,GLFW_RELEASE);
    }
    for(size_t p=0;p<values.size();++p)require(m->params[p].getValue()==values[p],"Showing shortcuts must not change parameters");
    if(i==0) {
      auto* owner=static_cast<ComputerscarePhlooperWidget*>(w.get());
      captureShortcuts(owner,output+"/shortcuts-phlooper.png",scale,[&](const widget::Widget::DrawArgs& args){owner->drawShortcuts(args,true);});
    } else if(i==1) {
      auto* owner=static_cast<ComputerscareBlunchWidget*>(w.get());
      auto* editor=owner->editor;APP->event->setSelectedWidget(editor);
      auto before=editor->text;
      widget::EventContext context;widget::Widget::SelectKeyEvent e;
      e.context=&context;e.key=GLFW_KEY_F2;e.mods=0;e.action=GLFW_PRESS;editor->onSelectKey(e);
      require(e.isConsumed()&&editor->text==before,"F2 must work in Blunch's editor without inserting text");
      APP->event->setSelectedWidget(nullptr);
      captureShortcuts(owner,output+"/shortcuts-blunch.png",scale,[&](const widget::Widget::DrawArgs& args){owner->drawShortcutPopup(args,true);});
    } else {
      auto* owner=static_cast<ComputerscareVolyPectorWidget*>(w.get());
      key(owner,GLFW_KEY_GRAVE_ACCENT);key(owner,GLFW_KEY_F2);
      key(owner,GLFW_KEY_GRAVE_ACCENT,0,GLFW_RELEASE);require(owner->showShortcutKeys,"F2 keeps Voly help active");
      key(owner,GLFW_KEY_F2,0,GLFW_RELEASE);require(!owner->showShortcutKeys,"Releasing both hides Voly help");
      captureShortcuts(owner,output+"/shortcuts-voly-pector.png",scale,[&](const widget::Widget::DrawArgs& args){owner->drawShortcuts(args,true);});
    }
  }
  settings::preferDarkPanels=dark;
  std::puts("Shared shortcut overlays: native F2/backtick handlers, release/repeat, unchanged params and Blunch text entry passed");
}
