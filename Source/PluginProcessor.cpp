/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#if ! TSM1N3_HEADLESS // the plugin without its editor
 #include "PluginEditor.h"
#endif
#include <iostream>
#include <fstream>

//==============================================================================
TSM1N3AudioProcessor::TSM1N3AudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", AudioChannelSet::stereo(), true)
#endif
    ),    
    treeState(*this, nullptr, "PARAMETER", { std::make_unique<AudioParameterFloat>(GAIN_ID, GAIN_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f),
                        std::make_unique<AudioParameterFloat>(TONE_ID, TONE_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f),
                        std::make_unique<AudioParameterFloat>(MASTER_ID, MASTER_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5) })

#endif
{
    driveParam = treeState.getRawParameterValue (GAIN_ID);
    masterParam = treeState.getRawParameterValue (MASTER_ID);
    toneParam = treeState.getRawParameterValue (TONE_ID);
}


TSM1N3AudioProcessor::~TSM1N3AudioProcessor()
{
}

//==============================================================================
const String TSM1N3AudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool TSM1N3AudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool TSM1N3AudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool TSM1N3AudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double TSM1N3AudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int TSM1N3AudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int TSM1N3AudioProcessor::getCurrentProgram()
{
    return 0;
}

void TSM1N3AudioProcessor::setCurrentProgram (int index)
{
}

const String TSM1N3AudioProcessor::getProgramName (int index)
{
    return {};
}

void TSM1N3AudioProcessor::changeProgramName (int index, const String& newName)
{
}

//==============================================================================
void TSM1N3AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
    LSTM.reset();
    LSTM2.reset();

    // prepare resampler for target sample rate: 48 kHz
    constexpr double targetSampleRate = 48000.0;
    resampler.prepareWithTargetSampleRate ({ sampleRate, (uint32) samplesPerBlock, 2 }, targetSampleRate);

    // load 48 kHz sample rate model
    MemoryInputStream jsonInputStream(BinaryData::model_ts9_48k_cond2_json, BinaryData::model_ts9_48k_cond2_jsonSize, false);
    nlohmann::json weights_json = nlohmann::json::parse(jsonInputStream.readEntireStreamAsString().toStdString());

    LSTM.load_json3(weights_json);
    LSTM2.load_json3(weights_json);

    // set up DC blocker
    //dcBlocker.coefficients = dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 35.0f);
    //dsp::ProcessSpec spec{ sampleRate, static_cast<uint32> (samplesPerBlock), 2 };
    //dcBlocker.prepare(spec);

    reset();
    setLatencySamples(resampler.getLatencySamples());
}

void TSM1N3AudioProcessor::reset()
{
    // Not at once: a model may be on its way in from the message thread
    needsReset = true;
}

void TSM1N3AudioProcessor::clearAll()
{
    LSTM.reset();
    LSTM2.reset();
    resampler.reset();
}

void TSM1N3AudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool TSM1N3AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif


void TSM1N3AudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    ScopedNoDenormals noDenormals;

    if (needsReset.exchange(false))
        clearAll();

    // Setup Audio Data
    const int numSamples = buffer.getNumSamples();

    // What is no number becomes 0, and more than +40 dBFS is no signal either: it would ring for seconds
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* input = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
            input[i] = std::isfinite(input[i]) ? jlimit(-100.0f, 100.0f, input[i]) : 0.0f;
    }

    auto driveValue = static_cast<float> (driveParam->load());
    auto toneValue = static_cast<float> (toneParam->load());
    auto masterValue = static_cast<float> (masterParam->load());

    dsp::AudioBlock<float> block(buffer);
    resampler.keepInput(block);

    // Amp =============================================================================
    if (fw_state == 1) {
		//Apply default gain
        buffer.applyGain(3.0);
		
        // resample to target sample rate
        //auto block = dsp::AudioBlock<float>(buffer.getArrayOfWritePointers(), 1, numSamples);
        auto block48k = resampler.processIn(block);

        // Apply LSTM model
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            // Apply LSTM model
            if (ch == 0) {
                LSTM.process(block48k.getChannelPointer(0), driveValue, toneValue, block48k.getChannelPointer(0), (int) block48k.getNumSamples());
            }
            else if (ch == 1) {
                LSTM2.process(block48k.getChannelPointer(1), driveValue, toneValue, block48k.getChannelPointer(1), (int) block48k.getNumSamples());
            }
        }

        // resample back to original sample rate
        resampler.processOut(block48k, block);

        // Master Volume 
        // Apply ramped changes for gain smoothing
        if (masterValue == previousMasterValue)
        {
            buffer.applyGain(masterValue);
        }
        else {
            buffer.applyGainRamp(0, (int) buffer.getNumSamples(), previousMasterValue, masterValue);
            previousMasterValue = masterValue;
        }
    }
    else {
        resampler.bypass(block);
    }

    // An output that is no number would stay in the filters and networks for good
    float sum = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < numSamples; ++i)
            sum += std::abs(buffer.getSample(ch, i));
    if (! std::isfinite(sum)) {
        buffer.clear();
        clearAll();
    }
}

//==============================================================================
bool TSM1N3AudioProcessor::hasEditor() const
{
   #if TSM1N3_HEADLESS
    return false;
   #else
    return true; // (change this to false if you choose to not supply an editor)
   #endif
}

AudioProcessorEditor* TSM1N3AudioProcessor::createEditor()
{
   #if TSM1N3_HEADLESS
    return nullptr;
   #else
    return new TSM1N3AudioProcessorEditor (*this);
   #endif
}

//==============================================================================
void TSM1N3AudioProcessor::getStateInformation (MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.

    auto state = treeState.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    xml->setAttribute ("fw_state", fw_state);
    copyXmlToBinary (*xml, destData);
}

void TSM1N3AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.

    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));

    if (xmlState.get() != nullptr)
    {
        if (xmlState->hasTagName (treeState.state.getType()))
        {
            // A value that is no number would stay in the filters: such a parameter gets its default
            for (auto* parameter = xmlState->getFirstChildElement(); parameter != nullptr;)
            {
                auto* next = parameter->getNextElement();
                if (! std::isfinite ((float) parameter->getDoubleAttribute ("value")))
                    xmlState->removeChildElement (parameter, true);
                parameter = next;
            }
            treeState.replaceState (juce::ValueTree::fromXml (*xmlState));
            fw_state = xmlState->getBoolAttribute ("fw_state");
           #if ! TSM1N3_HEADLESS
            if (auto* editor = dynamic_cast<TSM1N3AudioProcessorEditor*> (getActiveEditor()))
                editor->resetImages();
           #endif
        }
    }
}


//==============================================================================
// This creates new instances of the plugin..
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TSM1N3AudioProcessor();
}
