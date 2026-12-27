/*
  ==============================================================================

  Resampler

  Runs a model at its own sample rate, whatever the host's is. Both conversions
  take exactly what they are given and keep it, so that nothing is lost, and
  the output waits in a queue that is long enough for blocks of every size.

  This replaces chowdsp::ResampledProcess, which dropped blocks at 88.2 kHz
  and more. The converter is the same, libsamplerate.

  ==============================================================================
*/

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"
#include <samplerate.h>

class Resampler
{
public:
    void prepareWithTargetSampleRate (const juce::dsp::ProcessSpec& spec, double targetSampleRate)
    {
        const auto ratio = targetSampleRate / spec.sampleRate;
        toModel.prepare (ratio, (int) spec.numChannels);
        fromModel.prepare (1.0 / ratio, (int) spec.numChannels);
        modelBuffer.setSize ((int) spec.numChannels, (int) std::ceil (spec.maximumBlockSize * ratio) + 64);

        // The filters look ahead, and give now one sample more, now one less: the most that is ever missing is the latency
        latency = 0;
        for (int numIn = 1, numOut = 0; numIn <= 8192; ++numIn)
        {
            const float silence = 0.0f;
            float out[64];
            const auto numModel = toModel.convert (0, &silence, 1, modelBuffer.getWritePointer (0), modelBuffer.getNumSamples());
            numOut += fromModel.convert (0, modelBuffer.getReadPointer (0), numModel, out, 64);
            latency = juce::jmax (latency, numIn - numOut);
        }
        ++latency; // rounding, after hours

        queue.setSize ((int) spec.numChannels, latency + (int) spec.maximumBlockSize + 64);
        dry.setSize ((int) spec.numChannels, latency);
        dryOutput.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);
        reset();
    }

    /** In the host's samples */
    int getLatencySamples() const noexcept { return latency; }

    void reset() noexcept
    {
        toModel.reset();
        fromModel.reset();
        queue.clear();
        numQueued = latency;
        dry.clear();
        dryPosition = 0;
        wasBypassed = false;
    }

    /** Before everything else: this is what bypass() gives, as late as the processed signal. */
    void keepInput (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        const auto numSamples = (int) block.getNumSamples();
        auto position = dryPosition;
        for (int ch = 0; ch < (int) block.getNumChannels(); ++ch)
        {
            const auto* in = block.getChannelPointer ((size_t) ch);
            auto* out = dryOutput.getWritePointer (ch);
            auto* delay = dry.getWritePointer (ch);
            position = dryPosition;
            for (int i = 0; i < numSamples; ++i)
            {
                out[i] = std::exchange (delay[position], in[i]);
                position = position + 1 == latency ? 0 : position + 1;
            }
        }
        dryPosition = position;
    }

    void bypass (juce::dsp::AudioBlock<float>& block) noexcept
    {
        wasBypassed = true;
        for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            juce::FloatVectorOperations::copy (block.getChannelPointer (ch), dryOutput.getReadPointer ((int) ch), (int) block.getNumSamples());
    }

    /** Returns the samples at the model's rate, for processOut(). Their number changes from block to block, and may be 0. */
    juce::dsp::AudioBlock<float> processIn (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        if (std::exchange (wasBypassed, false))
        {
            // What is left from before the bypass is not to be heard
            toModel.reset();
            fromModel.reset();
            queue.clear();
            numQueued = latency;
        }

        int numModel = 0;
        for (int ch = 0; ch < (int) block.getNumChannels(); ++ch)
            numModel = toModel.convert (ch, block.getChannelPointer ((size_t) ch), (int) block.getNumSamples(), modelBuffer.getWritePointer (ch), modelBuffer.getNumSamples());
        return juce::dsp::AudioBlock<float> (modelBuffer).getSubsetChannelBlock (0, block.getNumChannels()).getSubBlock (0, (size_t) numModel);
    }

    void processOut (const juce::dsp::AudioBlock<float>& modelBlock, juce::dsp::AudioBlock<float>& block) noexcept
    {
        const auto numSamples = (int) block.getNumSamples();
        auto numLeft = numQueued;
        for (int ch = 0; ch < (int) block.getNumChannels(); ++ch)
        {
            auto* samples = queue.getWritePointer (ch);
            const auto numNow = numQueued + fromModel.convert (ch, modelBlock.getChannelPointer ((size_t) ch), (int) modelBlock.getNumSamples(), samples + numQueued, queue.getNumSamples() - numQueued);
            const auto numMissing = juce::jmax (0, numSamples - numNow); // never, see prepareWithTargetSampleRate()
            auto* out = block.getChannelPointer ((size_t) ch);
            juce::FloatVectorOperations::clear (out, numMissing);
            juce::FloatVectorOperations::copy (out + numMissing, samples, numSamples - numMissing);

            numLeft = numNow - (numSamples - numMissing);
            std::memmove (samples, samples + numNow - numLeft, sizeof (float) * (size_t) numLeft);
        }
        numQueued = numLeft;
    }

private:
    struct Converter
    {
        void prepare (double newRatio, int numChannels)
        {
            ratio = newRatio;
            states.clear();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                int error = 0;
                states.emplace_back (src_new (SRC_SINC_FASTEST, 1, &error), &src_delete);
            }
            reset();
        }

        void reset() noexcept
        {
            for (auto& state : states)
            {
                src_reset (state.get());
                src_set_ratio (state.get(), ratio);
            }
        }

        /** Takes the whole input and returns how much came out. */
        int convert (int channel, const float* in, int numIn, float* out, int maxOut) noexcept
        {
            int numOut = 0;
            while (numIn > 0)
            {
                SRC_DATA data {};
                data.data_in = in;
                data.data_out = out + numOut;
                data.input_frames = numIn;
                data.output_frames = maxOut - numOut;
                data.src_ratio = ratio;
                if (src_process (states[(size_t) channel].get(), &data) != 0 || (data.input_frames_used == 0 && data.output_frames_gen == 0))
                    break;
                in += data.input_frames_used;
                numIn -= (int) data.input_frames_used;
                numOut += (int) data.output_frames_gen;
            }
            return numOut;
        }

        double ratio = 1.0;
        std::vector<std::unique_ptr<SRC_STATE, decltype (&src_delete)>> states;
    };

    Converter toModel, fromModel;
    juce::AudioBuffer<float> modelBuffer, queue, dry, dryOutput;
    int latency = 1, numQueued = 0, dryPosition = 0;
    bool wasBypassed = false;
};
