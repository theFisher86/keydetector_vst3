#include "PluginProcessor.h"
#include "PluginEditor.h"

KeyDetectorAudioProcessor::KeyDetectorAudioProcessor()
: AudioProcessor (BusesProperties().withInput  ("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
, apvts(*this, nullptr, "PARAMS", createParameterLayout()) {
    startTimerHz(10); // 100 ms updates
}

juce::AudioProcessorValueTreeState::ParameterLayout KeyDetectorAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray keyChoices;
    for (int i=0;i<24;++i) keyChoices.add(KeyDetectorEngine::keyNameFromIndex(i));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("key", "Key", keyChoices, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("sens", "Sensitivity", 0.0f, 1.0f, 0.6f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("low",  "LowCut", 20.0f, 500.0f, 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("high", "HighCut", 1000.0f, 20000.0f, 5000.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("listen", "Listening", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("reset",  "Reset",     false)); // momentary

    return { params.begin(), params.end() };
}

void KeyDetectorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) {
    engine.prepare(sampleRate, samplesPerBlock);
    inputLevel.reset(sampleRate, 0.05);
}

bool KeyDetectorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const {
    auto mainIn = layouts.getMainInputChannelSet();
    auto mainOut = layouts.getMainOutputChannelSet();
    return (mainIn == juce::AudioChannelSet::mono() || mainIn == juce::AudioChannelSet::stereo()) && mainOut == mainIn;
}

void KeyDetectorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int totalNumInputChannels = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();

    // Handle UI commands
    const bool listening = apvts.getRawParameterValue("listen")->load() > 0.5f;
    if (apvts.getRawParameterValue("reset")->load() > 0.5f) {
        engine.forceReset();
        // Clear the reset button (momentary)
        if (auto* r = dynamic_cast<juce::AudioParameterBool*>(apvts.getParameter("reset")))
            *r = false;
    }

    if (listening) {
        const float* inPtrs[2] = {
            buffer.getReadPointer(0),
            totalNumInputChannels > 1 ? buffer.getReadPointer(1) : buffer.getReadPointer(0)
        };
        if (engine.processBlock(inPtrs, totalNumInputChannels, numSamples))
            currentKeyIndex.store(engine.getCurrentKeyIndex());
    }

    // passthrough
}


void KeyDetectorAudioProcessor::timerCallback() {
    // Push current key + params (safe on message thread)
    auto keyIdx = currentKeyIndex.load();
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter("key"))) {
        if (p->getIndex() != keyIdx) p->operator=(keyIdx);
    }

    // Apply runtime parameter changes to engine
    engine.setSensitivity(*apvts.getRawParameterValue("sens"));
    engine.setBandLimits(*apvts.getRawParameterValue("low"), *apvts.getRawParameterValue("high"));
}

void KeyDetectorAudioProcessor::getStateInformation (juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void KeyDetectorAudioProcessor::setStateInformation (const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState.get() != nullptr) if (xmlState->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* KeyDetectorAudioProcessor::createEditor() {
    return new KeyDetectorAudioProcessorEditor (*this);
}

// Factory function JUCE’s plugin clients look for
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KeyDetectorAudioProcessor();
}