#include "Computerscare.hpp"

#include "DevWatcherToolbar.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
  pluginInstance = p;
  installDevWatcherToolbar();
  installBeekapooRackHooks();
  registerComputerscareModels(p);
}

void registerComputerscareModels(Plugin* p) {
  p->addModel(modelComputerscareBeekapoo);
  p->addModel(modelComputerscarePhlooper);
  p->addModel(modelComputerscareDebug);
  p->addModel(modelComputerscarePatchSequencer);
  p->addModel(modelComputerscareLaundrySoup);
  p->addModel(modelComputerscareILoveCookies);
  p->addModel(modelComputerscareOhPeas);

  p->addModel(modelComputerscareKnolyPobs);
  p->addModel(modelComputerscareVolyPector);
  p->addModel(modelComputerscareBolyPuttons);
  p->addModel(modelComputerscareRolyPouter);
  p->addModel(modelComputerscareTolyPools);
  p->addModel(modelComputerscareSolyPequencer);

  p->addModel(modelComputerscareFolyPace);
  p->addModel(modelComputerscareBlank);
  p->addModel(modelComputerscareBlankExpander);
  p->addModel(modelComputerscareStolyFickPigure);

  p->addModel(modelComputerscareGolyPenerator);
  p->addModel(modelComputerscareMolyPatrix);
  p->addModel(modelComputerscareMelyPorge);
  p->addModel(modelComputerscareSlolyPit);
  p->addModel(modelComputerscareBlunch);
  p->addModel(modelComputerscareMegaHorse);
  p->addModel(modelComputerscareHorseADoodleDoo);

  p->addModel(modelComputerscareTolyPoolsV2);
  p->addModel(modelComputerscarePortaloof);
}
