void checkWatcher(Context& context, const std::string& output, float scale) {
  auto toolbarCount = [&]() {
    int count=0;
    for(auto* child:context.scene->children)
      for(auto* control:child->children)
        if(auto* button=dynamic_cast<ui::Button*>(control))
          if(button->text=="Save version")++count;
    return count;
  };
  for(int i=0;i<40 && !toolbarCount();++i) {
    glfwPollEvents();
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  if(toolbarCount()!=1)throw std::runtime_error("Watcher toolbar must attach before any computerscare module/browser panel exists");
  installDevWatcherToolbar();installDevWatcherToolbar();
  glfwPollEvents();
  if(toolbarCount()!=1)throw std::runtime_error("Deferred and panel retries must not create duplicate toolbars");
  // Exercise the real compact button against the isolated watcher only.
  auto findButton = [&](const std::string& name) -> ui::Button* {
    for (auto* child : context.scene->children)
      for (auto* control : child->children)
        if (auto* button = dynamic_cast<ui::Button*>(control))
          if (button->text == name) return button;
    return nullptr;
  };
  auto* rebuild = findButton("Rebuild");
  if (!rebuild) throw std::runtime_error("Missing Rebuild button");
  auto* toolbar = rebuild->parent;
  auto* minimize = findButton("Minimize toolbar");
  if (minimize) minimize->onAction(event::Action{});
  if (!rebuild->visible || !findButton("Expand toolbar"))
    throw std::runtime_error("Minimized toolbar must retain Rebuild");
  auto checkIdentity = [&]() {
    toolbar->onEnter(widget::Widget::EnterEvent{});
    const std::string expected = std::string("Worktree: ") + std::getenv("VCVMON_WORKTREE") + "\nBranch: master";
    int matches = 0;
    for (auto* child : context.scene->children)
      if (auto* tip = dynamic_cast<ui::Tooltip*>(child))
        if (tip->text == expected && !tip->requestedDelete) ++matches;
    toolbar->onLeave(widget::Widget::LeaveEvent{});
    if (matches != 1) throw std::runtime_error("Missing worktree and branch tooltip");
  };
  checkIdentity();
  const auto control = asset::user("isolated-watcher");
  std::ofstream(control + ".status") << "running " << std::time(nullptr);
  std::ofstream(control + ".command").close();
  toolbar->step();
  rebuild->onAction(event::Action{});
  std::string command;
  std::ifstream(control + ".command") >> command;
  if (command != "rebuild") throw std::runtime_error("Compact Rebuild failed");
  context.scene->removeChild(toolbar);
  toolbar->box.pos = Vec();
  capture(toolbar, output + "/toolbar-minimal.png", scale, false);
  context.scene->addChild(toolbar);
  auto* expand = findButton("Expand toolbar");
  expand->onAction(event::Action{});
  if (!findButton("Minimize toolbar"))
    throw std::runtime_error("Toolbar failed to expand");
  context.scene->removeChild(toolbar);
  toolbar->box.pos = Vec();
  capture(toolbar, output + "/toolbar-expanded.png", scale, false);
  context.scene->addChild(toolbar);
  checkIdentity();
  std::puts("Watcher toolbar attaches without module panels after deferred UI startup, exactly once");
  auto require = [](bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
  };
  require(toolbar, "Watcher toolbar attaches to the Rack scene");
  auto pollState = [&](const char* state) {
    { std::ofstream status(control + ".status"); status << state << " " << std::time(nullptr); }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    toolbar->step();
  };
  auto click = [&](const char* name, const char* expected) {
    std::remove((control + ".command").c_str());
    bool found = false;
    for (auto* child : toolbar->children) {
      auto* button = dynamic_cast<ui::Button*>(child);
      if (!button || button->text != name) continue;
      widget::Widget::ActionEvent event;
      button->onAction(event);
      found = true;
    }
    require(found, "Watcher toolbar button has the correct state label");
    std::ifstream command(control + ".command");
    std::string value; command >> value;
    require(value == expected, "Watcher toolbar sends the requested command");
  };
  auto renderToolbar = [&](const char* name) {
    Vec position = toolbar->box.pos;
    APP->scene->removeChild(toolbar);
    toolbar->box.pos = Vec();
    capture(toolbar, output + "/" + name, scale, false);
    toolbar->box.pos = position;
    APP->scene->addChild(toolbar);
  };
  pollState("watching"); renderToolbar("02-watcher-watching.png"); click("Pause", "pause");
  pollState("queued"); renderToolbar("03-watcher-paused.png"); click("Resume", "resume");
  pollState("watching"); click("Rebuild", "rebuild");
  pollState("building"); click("Rebuild", "");
  pollState("failed"); click("Rebuild", "rebuild");
  pollState("watching");
  checkPatchSaves(toolbar,[&](widget::Widget* widget,const char* name){if(widget==toolbar)renderToolbar(name);else capture(widget,output+"/"+name,scale,false);});
  click("Minimize toolbar", "");
  require(toolbar->box.size.x<=120,"Minimal toolbar must be tiny");
  int visible=0;for(auto* child:toolbar->children)if(child->visible){++visible;require(child->box.getRight()<=toolbar->box.size.x,"Mini controls fit");}
  require(visible==4,"Mini toolbar has only pause, rebuild, save version and expand");
  pollState("watching");renderToolbar("06-toolbar-mini-watching.png");click("Pause","pause");
  pollState("queued");renderToolbar("07-toolbar-mini-paused.png");click("Resume","resume");
  std::string previousPath=APP->patch->path;APP->patch->path=asset::user("mini.vcv");
  click("Save version", "");require(APP->patch->path!=asset::user("mini.vcv")&&system::exists(APP->patch->path),"Mini save icon writes a new version");APP->patch->path=previousPath;
  APP->scene->removeChild(toolbar);delete toolbar;toolbar=nullptr;installDevWatcherToolbar();
  for(auto* child:APP->scene->children)for(auto* nested:child->children)if(auto* b=dynamic_cast<ui::Button*>(nested))if(b->text=="Save version")toolbar=child;
  require(toolbar&&toolbar->box.size.x<=120,"Minimal preference survives toolbar recreation");
  click("Expand toolbar", "");require(toolbar->box.size.x>600,"Expand restores full toolbar");
  pollState("watching");renderToolbar("08-toolbar-expanded.png");
  std::puts("Watcher toolbar state and command checks passed");
}
