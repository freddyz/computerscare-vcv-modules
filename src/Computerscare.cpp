#include "Computerscare.hpp"

#include "CvControlGroup.hpp"
#include "DevWatcherToolbar.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
  pluginInstance = p;
  installDevWatcherToolbar();
  installBeekapooRackHooks();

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
  p->addModel(modelComputerscareHorseADoodleDoo);

  p->addModel(modelComputerscareTolyPoolsV2);
  p->addModel(modelComputerscarePortaloof);

  p->addModel(modelComputerscareCompolyLane);
  p->addModel(modelComputerscareComplexGenerator);
  p->addModel(modelComputerscareComplexTransformer);
  p->addModel(modelComputerscareNudiebug);
}
