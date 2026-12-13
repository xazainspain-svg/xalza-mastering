#include "xalza_core.h"

#include "dsp/LoudnessMeter.cpp"
#include "dsp/TruePeakMeter.cpp"
#include "dsp/LookaheadLimiter.cpp"
#include "dsp/Crossover.cpp"
#include "ui/XalzaLookAndFeel.cpp"
#include "visual/SignalAnalyzer.cpp"
#include "visual/PhosphorScreen.cpp"
#include "visual/VisualEngine.cpp"
#include "ui/VisualDeck.cpp"
#include "bridge/ClaudeBridge.cpp"
#include "plugin/PluginBase.cpp"
#include "licensing/License.cpp"

// last: Monocypher (CC0/BSD) defines short helper macros
#include "licensing/Ed25519.cpp"
#include "licensing/monocypher.c"
