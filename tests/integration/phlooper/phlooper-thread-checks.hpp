#pragma once
inline void checkPhlooperStoragePlayback(rack::plugin::Model* model) {
  using P = ComputerscarePhlooper;
  auto require=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
  auto m=std::unique_ptr<P>(static_cast<P*>(model->createModule()));
  m->params[P::COUNT].setValue(1);
  m->params[P::OFFSET].setValue(0);
  m->params[P::MIX].setValue(1);
  m->loop.size=4096; m->createdLoops=1;
  for(int v=0;v<16;++v)std::fill(m->loop.audio[v].get(),m->loop.audio[v].get()+8192,5.f);
  m->outputs[P::OUT_L].channels=1;
  rack::engine::Module::ProcessArgs args;
  args.sampleRate=48000; args.sampleTime=1.f/48000; args.frame=0;
  for(int i=0;i<512;++i)m->process(args);
  double before=m->loop.head[0];
  auto* context=APP;
  bool continuous=true;
  {
    std::lock_guard<std::mutex> storage(m->storage);
    std::thread audio([&]{
      rack::contextSet(context);
      for(int i=0;i<96;++i){m->process(args);continuous &= m->outputs[P::OUT_L].getVoltage()>1.f;}
      rack::contextSet(nullptr);
    });
    audio.join();
  }
  require(continuous && std::fabs(m->loop.head[0]-before-96.)<.001,
          "Storage contention must not mute or pause Phlooper playback");
  // Production saves read published metadata and atomic samples while audio
  // continues. Preserve references across an import and verify independent RAM.
  m->updateStorageSnapshot();m->storageAttached=true;
  auto snapshot=m->readStorageSnapshot();
  std::atomic<bool> done{false};
  std::thread audio([&]{rack::contextSet(context);while(!done.load())m->process(args);rack::contextSet(nullptr);});
  m->id=991338; m->onSave({});
  done=true;audio.join();m->storageAttached=false;
  require(snapshot.audio[0][0]==5.f,"Saved buffer references remain readable during playback");
  const auto dir=m->createPatchStorageDirectory();
  const auto wav=dir+"/import-test.wav";
  phlooper::saveWav(wav,m->loop.audio[0].get(),4096,false);
  m->load(wav);
  require(m->createdLoops==1,"One-voice import must initialize only one voice");
  m->params[P::EXPANSION].setValue(0);m->expandLoops(3);
  require(m->createdLoops==3 && m->loop.audio[1][0]==5.f,
          "Additional imported voices are prepared on demand");
  m->loop.audio[1][0]=2.f;
  require(m->loop.audio[0][0]==5.f,"Expanded voices retain independent audio");
  rack::system::removeRecursively(dir);
  std::puts("Phlooper uninterrupted storage playback, concurrent save and lazy import expansion checks passed.");
}
