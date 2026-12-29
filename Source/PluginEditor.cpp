#include "PluginEditor.h"

namespace
{
const juce::Colour background { 0xff101014 }, panel { 0xff1a1a22 }, violet { 0xff8b5cf6 }, blue { 0xff2f9bff };
namespace id = tvp::params;

juce::String noteName (float midi)
{
    const int note = juce::roundToInt (midi);
    return id::noteNames[((note % 12) + 12) % 12] + juce::String (note / 12 - 1);
}
}

TrapVoiceProAudioProcessorEditor::TrapVoiceProAudioProcessorEditor (TrapVoiceProAudioProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    const char* knobIds[]   { id::speed, id::transition, id::humanize, id::flex, id::vibrato, id::inputGain, id::mix, id::outputGain };
    const char* knobNames[] { "VELOCIDAD", "TRANSICION", "HUMANIZAR", "FLEX", "VIBRATO", "ENTRADA", "DRY/WET", "SALIDA" };
    const char* suffixes[]  { " ms", " ms", " %", " %", " %", " dB", " %", " dB" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, violet);
        k.slider.setColour (juce::Slider::thumbColourId, blue);
        k.attachment = std::make_unique<APVTS::SliderAttachment> (p.apvts, knobIds[i], k.slider);
        k.slider.setTextValueSuffix (suffixes[i]);
        k.slider.updateText();
        k.label.setText (knobNames[i], juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
    }

    const char* toggleIds[]   { id::tuneOn, id::protect, id::bypass };
    const char* toggleNames[] { "Autotune activado", "Protector de clipping", "Bypass" };
    for (size_t i = 0; i < toggles.size(); ++i)
    {
        toggles[i].button.setButtonText (toggleNames[i]);
        toggles[i].attachment = std::make_unique<APVTS::ButtonAttachment> (p.apvts, toggleIds[i], toggles[i].button);
        addAndMakeVisible (toggles[i].button);
    }

    for (size_t i = 0; i < noteToggles.size(); ++i)
    {
        noteToggles[i].button.setButtonText (id::noteNames[(int) i]);
        noteToggles[i].attachment = std::make_unique<APVTS::ButtonAttachment> (p.apvts, id::notes[i], noteToggles[i].button);
        addAndMakeVisible (noteToggles[i].button);
    }

    const char* choiceIds[]   { id::key, id::scale, id::range };
    const char* choiceNames[] { "Tonalidad", "Escala", "Tipo de voz" };
    for (size_t i = 0; i < choices.size(); ++i)
    {
        auto& c = choices[i];
        if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (choiceIds[i])))
            c.box.addItemList (param->choices, 1);
        c.attachment = std::make_unique<APVTS::ComboBoxAttachment> (p.apvts, choiceIds[i], c.box);
        c.label.setText (choiceNames[i], juce::dontSendNotification);
        addAndMakeVisible (c.box);
        addAndMakeVisible (c.label);
    }

    naturalButton.onClick = [this] { applyStyle (false); };
    hardButton.onClick    = [this] { applyStyle (true); };
    useKeyButton.onClick  = [this]
    {
        const int key = processor.chain.autoTune.detectedKey.load();
        if (key < 0)
            return;
        processor.setParameter (id::key, (float) key);
        processor.setParameter (id::scale, processor.chain.autoTune.detectedMinor.load() ? 2.0f : 1.0f);
    };

    for (auto* b : { &naturalButton, &hardButton, &useKeyButton })
    {
        b->setColour (juce::TextButton::buttonColourId, violet.darker (0.5f));
        addAndMakeVisible (b);
    }

    setSize (820, 600);
    startTimerHz (30);
}

void TrapVoiceProAudioProcessorEditor::applyStyle (bool hard)
{
    processor.setParameter (id::tuneOn, 1.0f);
    processor.setParameter (id::speed,      hard ? 0.0f : 60.0f);
    processor.setParameter (id::transition, hard ? 0.0f : 80.0f);
    processor.setParameter (id::humanize,   hard ? 0.0f : 50.0f);
    processor.setParameter (id::flex,       hard ? 0.0f : 30.0f);
    processor.setParameter (id::vibrato,    hard ? 100.0f : 0.0f);
}

void TrapVoiceProAudioProcessorEditor::timerCallback()
{
    inputLevel  = juce::jmax (processor.chain.inputMeter.pop(),  inputLevel  * 0.85f);
    outputLevel = juce::jmax (processor.chain.outputMeter.pop(), outputLevel * 0.85f);

    // Las notas sueltas solo se pueden elegir con la escala "Personalizada".
    const bool custom = choices[1].box.getSelectedItemIndex() == 3;
    for (auto& n : noteToggles)
        n.button.setEnabled (custom);

    useKeyButton.setEnabled (processor.chain.autoTune.detectedKey.load() >= 0);
    repaint();
}

void TrapVoiceProAudioProcessorEditor::drawMeter (juce::Graphics& g, juce::Rectangle<int> area,
                                                  float level, const juce::String& name) const
{
    g.setColour (juce::Colours::grey);
    g.drawText (name, area.removeFromBottom (18).expanded (7, 0), juce::Justification::centred);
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
    g.setColour (panel);
    g.fillRoundedRectangle (16.0f, 54.0f, 788.0f, 370.0f, 10.0f);
    g.fillRoundedRectangle (16.0f, 436.0f, 788.0f, 150.0f, 10.0f);

    g.setColour (violet);
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.drawText ("TRAP VOICE PRO", 24, 10, 400, 36, juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.setColour (juce::Colours::grey);
    g.drawText ("v" JucePlugin_VersionString "   |   " + juce::String (processor.hostBpm.load(), 1) + " BPM",
                500, 10, 300, 36, juce::Justification::centredRight);

    // Indicador de afinación: nota cantada, nota objetivo y desviación.
    const float detected = processor.chain.autoTune.detectedMidi.load();
    const float target = processor.chain.autoTune.targetMidi.load();
    juce::String text = "Canta para ver la afinacion";
    if (detected >= 0.0f)
        text = noteName (detected) + "  ->  " + noteName (target);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.drawText (text, 32, 64, 360, 34, juce::Justification::centredLeft);

    const juce::Rectangle<float> bar (420.0f, 76.0f, 364.0f, 10.0f);
    g.setColour (juce::Colour (0xff2c2c36));
    g.fillRoundedRectangle (bar, 5.0f);
    g.setColour (juce::Colours::grey);
    g.fillRect (bar.getCentreX() - 1.0f, bar.getY() - 6.0f, 2.0f, 22.0f);
    if (detected >= 0.0f)
    {
        const float offset = juce::jlimit (-1.0f, 1.0f, detected - target);   // +-100 cents
        g.setColour (std::abs (offset) < 0.1f ? juce::Colours::limegreen : blue);
        g.fillEllipse (bar.getCentreX() + offset * bar.getWidth() * 0.5f - 8.0f, bar.getCentreY() - 8.0f, 16.0f, 16.0f);
    }

    const int key = processor.chain.autoTune.detectedKey.load();
    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.drawText (key < 0 ? juce::String ("Tonalidad detectada: escuchando...")
                        : "Tonalidad detectada: " + id::noteNames[key]
                              + (processor.chain.autoTune.detectedMinor.load() ? " menor" : " mayor"),
                32, 384, 300, 28, juce::Justification::centredLeft);

    drawMeter (g, { 730, 446, 22, 132 }, inputLevel, "IN");
    drawMeter (g, { 766, 446, 22, 132 }, outputLevel, "OUT");
}

void TrapVoiceProAudioProcessorEditor::resized()
{
    for (size_t i = 0; i < choices.size(); ++i)
    {
        const int x = 32 + (int) i * 170;
        choices[i].label.setBounds (x, 108, 150, 20);
        choices[i].box.setBounds (x, 130, 150, 28);
    }
    naturalButton.setBounds (560, 130, 100, 28);
    hardButton.setBounds (672, 130, 112, 28);
    toggles[0].button.setBounds (560, 104, 200, 24);

    for (size_t i = 0; i < 5; ++i)
    {
        const int x = 32 + (int) i * 152;
        knobs[i].label.setBounds (x, 178, 140, 20);
        knobs[i].slider.setBounds (x, 200, 140, 118);
    }

    for (size_t i = 0; i < noteToggles.size(); ++i)
        noteToggles[i].button.setBounds (32 + (int) i * 63, 340, 62, 26);

    useKeyButton.setBounds (340, 384, 220, 28);

    for (size_t i = 5; i < 8; ++i)
    {
        const int x = 32 + (int) (i - 5) * 140;
        knobs[i].label.setBounds (x, 444, 120, 20);
        knobs[i].slider.setBounds (x, 464, 120, 114);
    }
    toggles[1].button.setBounds (480, 480, 220, 28);
    toggles[2].button.setBounds (480, 520, 120, 28);
}
