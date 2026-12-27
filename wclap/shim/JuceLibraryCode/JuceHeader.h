// Instead of the Projucer's header, which includes modules a page doesn't have.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// What the plugin uses of the module chowdsp_dsp
#include <samplerate.h>

#include <chowdsp_dsp/Resampling/chowdsp_BaseResampler.h>
#include <chowdsp_dsp/Resampling/chowdsp_ResamplingProcessor.h>
#include <chowdsp_dsp/Resampling/chowdsp_ResampledProcess.h>
#include <chowdsp_dsp/Resampling/chowdsp_SRCResampler.h>

#include "BinaryData.h"

using namespace juce;
