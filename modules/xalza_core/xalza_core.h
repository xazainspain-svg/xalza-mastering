/*
BEGIN_JUCE_MODULE_DECLARATION
 ID:               xalza_core
 vendor:           xalza
 version:          0.1.0
 name:             Xalza core
 description:      Shared DSP and UI for the Xalza mastering collection
 license:          Proprietary
 dependencies:     juce_dsp, juce_audio_processors, juce_gui_basics, juce_opengl
END_JUCE_MODULE_DECLARATION
*/
#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_opengl/juce_opengl.h>
#include <complex>

#include "dsp/LinearOversampler.h"
#include "dsp/HostBypass.h"
#include "dsp/Adaa.h"
#include "dsp/LoudnessMeter.h"
#include "dsp/TruePeakMeter.h"
#include "dsp/LookaheadLimiter.h"
#include "dsp/SoftClipper.h"
#include "dsp/MidSide.h"
#include "dsp/Crossover.h"
#include "dsp/Biquad.h"
#include "dsp/Dynamics.h"
#include "dsp/MixDsp.h"
#include "dsp/MixComp.h"
#include "dsp/SpectralShaper.h"
#include "dsp/EqEngine.h"
#include "ui/XalzaLookAndFeel.h"
#include "ui/LevelBar.h"
#include "ui/GpuRenderer.h"
#include "ui/EditorScaler.h"
#include "visual/AudioTap.h"
#include "visual/SignalAnalyzer.h"
#include "visual/PhosphorScreen.h"
#include "visual/VisualEngine.h"
#include "ui/VisualDeck.h"
#include "bridge/ClaudeBridge.h"
#include "plugin/PluginBase.h"
#include "plugin/BandPanel.h"
#include "plugin/SpectralPluginBase.h"
