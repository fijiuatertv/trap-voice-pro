#include "PluginEditor.h"

namespace
{
const juce::Colour background { 0xff101014 }, violet { 0xff8b5cf6 }, blue { 0xff2f9bff };
}

TrapVoiceProAudioProcessorEditor::TrapVoiceProAudioProcessorEditor (TrapVoiceProAudioProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      inputAttachment   (p.apvts, tvp::params::inputGain,  inputSlider),
      outputAttachment  (p.apvts, tvp::params::outputGain, outputSlider),
      protectAttachment (p.apvts, tvp::params::protect,    protectButton),
      bypassAttachment  (p.apvts, tvp::params::bypass,     bypassButton)
{
    const auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
        s.setTextValueSuffix (" dB");
        s.setDoubleClickReturnValue (true, 0.0);
        s.setColour (juce::Slider::rotarySliderFillColourId, violet);
        s.setColour (juce::Slider::thumbColourId, blue);
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (s);
        addAndMakeVisible (l);
    };

    setupKnob (inputSlider, inputLabel, "ENTRADA");
    setupKnob (outputSlider, outputLabel, "SALIDA");
    addAndMakeVisible (protectButton);
    addAndMakeVisible (bypassButton);

    setSize (520, 300);
    startTimerHz (30);
}

void TrapVoiceProAudioProcessorEditor::timerCallback()
{
    // Subida inmediata y caída suave.
    inputLevel  = juce::jmax (processor.chain.inputMeter.pop(),  inputLevel  * 0.85f);
    outputLevel = juce::jmax (processor.chain.outputMeter.pop(), outputLevel * 0.85f);
    repaint();
}

void TrapVoiceProAudioProcessorEditor::drawMeter (juce::Graphics& g, juce::Rectangle<int> area,
                                                  float level, const juce::String& name) const
{
    g.setColour (juce::Colours::grey);
    g.drawText (name, area.removeFromBottom (18), juce::Justification::centred);

    g.setColour (juce::Colour (0xff24242c));
    g.fillRect (area);

    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const float proportion = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    g.setColour (level >= 1.0f ? juce::Colours::red : blue);
    g.fillRect (area.removeFromBottom (juce::roundToInt (proportion * (float) area.getHeight())));
}

void TrapVoiceProAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    g.setColour (violet);
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.drawText ("TRAP VOICE PRO", getLocalBounds().removeFromTop (56), juce::Justification::centred);

    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    drawMeter (g, { 24, 70, 28, 205 }, inputLevel, "IN");
    drawMeter (g, { getWidth() - 52, 70, 28, 205 }, outputLevel, "OUT");
}

void TrapVoiceProAudioProcessorEditor::resized()
{
    inputLabel.setBounds (100, 65, 140, 20);
    inputSlider.setBounds (100, 88, 140, 140);
    outputLabel.setBounds (280, 65, 140, 20);
    outputSlider.setBounds (280, 88, 140, 140);
    protectButton.setBounds (100, 250, 190, 26);
    bypassButton.setBounds (320, 250, 100, 26);
}
