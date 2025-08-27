#include "PluginEditor.h"
#include <cmath>

KeyDetectorAudioProcessorEditor::KeyDetectorAudioProcessorEditor (KeyDetectorAudioProcessor& p)
: AudioProcessorEditor (&p), audioProcessor (p) {
    setResizable(true, true);
    setSize (420, 220);

    title.setText("KeyDetector", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(juce::Font(22.0f, juce::Font::bold));
    addAndMakeVisible(title);

    keyLabel.setText("C Maj", juce::dontSendNotification);
    keyLabel.setJustificationType(juce::Justification::centred);
    keyLabel.setFont(juce::Font(36.0f, juce::Font::bold));
    addAndMakeVisible(keyLabel);

    levelLabel.setText("level: -inf dB", juce::dontSendNotification);
    levelLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(levelLabel);

    sens.setSliderStyle(juce::Slider::LinearHorizontal);
    sens.setTextValueSuffix(" Sensitivity");
    low.setSliderStyle(juce::Slider::LinearHorizontal);
    low.setTextValueSuffix(" LowCut Hz");
    high.setSliderStyle(juce::Slider::LinearHorizontal);
    high.setTextValueSuffix(" HighCut Hz");

    

    addAndMakeVisible(sens); addAndMakeVisible(low); addAndMakeVisible(high);

    sensA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "sens", sens);
    lowA  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "low",  low);
    highA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "high", high);

    startTimerHz(10);

    addAndMakeVisible(listenToggle);
    listenA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, "listen", listenToggle);

    addAndMakeVisible(resetBtn);
    resetBtn.onClick = [&]{
        if (auto* r = dynamic_cast<juce::AudioParameterBool*>(audioProcessor.apvts.getParameter("reset")))
            *r = true;
    };

    confLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(confLabel);
}

void KeyDetectorAudioProcessorEditor::paint (juce::Graphics& g) {
    g.fillAll (juce::Colours::black);
    g.setColour(juce::Colours::white);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(6.0f), 8.0f, 1.0f);
}

void KeyDetectorAudioProcessorEditor::resized() {
    auto r = getLocalBounds().reduced(12);
    title.setBounds(r.removeFromTop(28));
    keyLabel.setBounds(r.removeFromTop(64));
    levelLabel.setBounds(r.removeFromTop(20));
    r.removeFromTop(8);
    sens.setBounds(r.removeFromTop(24)); r.removeFromTop(6);
    low.setBounds(r.removeFromTop(24));  r.removeFromTop(6);
    high.setBounds(r.removeFromTop(24));
    auto row = r.removeFromTop(24); listenToggle.setBounds(row.removeFromLeft(r.getWidth()/2)); resetBtn.setBounds(row);
    r.removeFromTop(6);
    confLabel.setBounds(r.removeFromTop(20));

}

void KeyDetectorAudioProcessorEditor::timerCallback() {
    auto idx = audioProcessor.currentKeyIndex.load();
    keyLabel.setText(KeyDetectorEngine::keyNameFromIndex(idx), juce::dontSendNotification);

    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(audioProcessor.apvts.getParameter("key"))) {
        keyLabel.setText(p->getCurrentChoiceName(), juce::dontSendNotification);
    }
    
}