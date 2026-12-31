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
    const char* knobIds[]   { id::speed, id::transition, id::humanize, id::flex, id::vibrato, id::naturalVibrato,
                              id::intensity, id::tracking, id::formantShift, id::transpose, id::reference,
                              id::inputGain, id::mix, id::outputGain };
    const char* knobNames[] { "VELOCIDAD", "TRANSICION", "HUMANIZAR", "FLEX", "QUITAR VIBRATO", "VIBRATO NATURAL",
                              "INTENSIDAD", "TRACKING", "FORMANTE", "TRANSPONER", "LA (REF.)",
                              "ENTRADA", "DRY/WET", "SALIDA" };
    const char* suffixes[]  { " ms", " ms", " %", " %", " %", " %", " %", " %", " st", " st", " Hz", " dB", " %", " dB" };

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

    const char* toggleIds[]   { id::tuneOn, id::protect, id::bypass, id::hardTune, id::formant };
    const char* toggleNames[] { "Autotune activado", "Protector de clipping", "Bypass", "Modo Hard Tune", "Conservar formantes" };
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

    for (size_t i = 0; i < tvp::presets.size(); ++i)
        presetBox.addItem (tvp::presets[i].name, (int) i + 1);
    presetBox.setTextWhenNothingSelected ("Elegir preset...");
    presetBox.onChange = [this] { processor.applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    history.fill ({ -1.0f, -1.0f });

    useKeyButton.onClick  = [this]
    {
        const int key = processor.chain.autoTune.detectedKey.load();
        if (key < 0)
            return;
        processor.setParameter (id::key, (float) key);
        processor.setParameter (id::scale, processor.chain.autoTune.detectedMinor.load() ? 2.0f : 1.0f);
    };

    useKeyButton.setColour (juce::TextButton::buttonColourId, violet.darker (0.5f));
    addAndMakeVisible (useKeyButton);

    setSize (900, 760);
    startTimerHz (30);
}

void TrapVoiceProAudioProcessorEditor::timerCallback()
{
    inputLevel  = juce::jmax (processor.chain.inputMeter.pop(),  inputLevel  * 0.85f);
    outputLevel = juce::jmax (processor.chain.outputMeter.pop(), outputLevel * 0.85f);

    useKeyButton.setEnabled (processor.chain.autoTune.detectedKey.load() >= 0);
    // En modo Hard estos controles no actúan.
    const bool hard = toggles[3].button.getToggleState();
    for (size_t i = 0; i < 6; ++i)
        knobs[i].slider.setEnabled (! hard);

    history[historyPosition] = { processor.chain.autoTune.detectedMidi.load(), processor.chain.autoTune.outputMidi.load() };
    historyPosition = (historyPosition + 1) % history.size();
    repaint();
}

void TrapVoiceProAudioProcessorEditor::drawHistory (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setColour (juce::Colour (0xff101014));
    g.fillRoundedRectangle (area, 6.0f);

    float centre = -1.0f;
    for (size_t i = 0; i < history.size() && centre < 0.0f; ++i)
        centre = history[(historyPosition + history.size() - 1 - i) % history.size()].second;
    if (centre < 0.0f)
        return;
    centre = std::round (centre);

    const auto toY = [&] (float midi) { return area.getCentreY() - (midi - centre) * area.getHeight() / 10.0f; };
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    for (int n = -4; n <= 4; ++n)
    {
        g.setColour (juce::Colour (0xff24242c));
        g.fillRect (area.getX(), toY (centre + (float) n), area.getWidth(), 1.0f);
        g.setColour (juce::Colours::grey);
        g.drawText (noteName (centre + (float) n), juce::Rectangle<float> (area.getX() + 4.0f, toY (centre + (float) n) - 7.0f, 40.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    for (int line = 0; line < 2; ++line)   // gris: voz original; azul: afinada
    {
        juce::Path path;
        bool drawing = false;
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto& point = history[(historyPosition + i) % history.size()];
            const float midi = line == 0 ? point.first : point.second;
            if (midi < 0.0f || std::abs (midi - centre) > 5.0f) { drawing = false; continue; }
            const float x = area.getX() + 46.0f + (area.getWidth() - 50.0f) * (float) i / (float) (history.size() - 1);
            if (drawing) path.lineTo (x, toY (midi)); else path.startNewSubPath (x, toY (midi));
            drawing = true;
        }
        g.setColour (line == 0 ? juce::Colours::grey : blue);
        g.strokePath (path, juce::PathStrokeType (line == 0 ? 1.0f : 2.0f));
    }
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
    g.fillRoundedRectangle (16.0f, 54.0f, 868.0f, 530.0f, 10.0f);
    g.fillRoundedRectangle (16.0f, 596.0f, 868.0f, 150.0f, 10.0f);

    g.setColour (violet);
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.drawText ("TRAP VOICE PRO", 24, 10, 400, 36, juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.setColour (juce::Colours::grey);
    g.drawText ("v" JucePlugin_VersionString "   |   " + juce::String (processor.hostBpm.load(), 1) + " BPM",
                580, 10, 300, 36, juce::Justification::centredRight);

    // Indicador de afinación: nota cantada, nota objetivo y desviación.
    const float detected = processor.chain.autoTune.detectedMidi.load();
    const float target = processor.chain.autoTune.targetMidi.load();
    juce::String text = "Canta para ver la afinacion";
    if (detected >= 0.0f)
        text = noteName (detected) + "  ->  " + noteName (target);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.drawText (text, 32, 64, 360, 34, juce::Justification::centredLeft);

    const juce::Rectangle<float> bar (470.0f, 76.0f, 394.0f, 10.0f);
    g.setColour (juce::Colour (0xff2c2c36));
    g.fillRoundedRectangle (bar, 5.0f);
    g.setColour (juce::Colours::grey);
    g.fillRect (bar.getCentreX() - 1.0f, bar.getY() - 6.0f, 2.0f, 22.0f);
    if (detected >= 0.0f)
    {
        const float offset = juce::jlimit (-1.0f, 1.0f, processor.chain.autoTune.outputMidi.load() - target);   // +-100 cents
        g.setColour (std::abs (offset) < 0.1f ? juce::Colours::limegreen : blue);
        g.fillEllipse (bar.getCentreX() + offset * bar.getWidth() * 0.5f - 8.0f, bar.getCentreY() - 8.0f, 16.0f, 16.0f);
    }

    const int key = processor.chain.autoTune.detectedKey.load();
    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.drawText (key < 0 ? juce::String ("Tonalidad detectada: escuchando...")
                        : "Tonalidad detectada: " + id::noteNames[key]
                              + (processor.chain.autoTune.detectedMinor.load() ? " menor" : " mayor"),
                32, 420, 300, 28, juce::Justification::centredLeft);

    drawHistory (g, { 32.0f, 456.0f, 836.0f, 116.0f });
    drawMeter (g, { 810, 606, 22, 132 }, inputLevel, "IN");
    drawMeter (g, { 846, 606, 22, 132 }, outputLevel, "OUT");
}

void TrapVoiceProAudioProcessorEditor::resized()
{
    for (size_t i = 0; i < choices.size(); ++i)
    {
        const int x = 32 + (int) i * 140;
        choices[i].label.setBounds (x, 108, 130, 20);
        choices[i].box.setBounds (x, 130, 130, 28);
    }
    presetBox.setBounds (452, 130, 200, 28);
    toggles[0].button.setBounds (670, 108, 200, 24);
    toggles[3].button.setBounds (670, 134, 200, 24);
    toggles[4].button.setBounds (670, 160, 200, 24);

    for (size_t i = 0; i < 11; ++i)   // fila de 6 y fila de 5
    {
        const int x = 32 + (int) (i % 6) * 140;
        const int y = i < 6 ? 184 : 284;
        knobs[i].label.setBounds (x, y, 136, 18);
        knobs[i].slider.setBounds (x, y + 18, 136, 80);
    }

    for (size_t i = 0; i < noteToggles.size(); ++i)
        noteToggles[i].button.setBounds (32 + (int) i * 70, 388, 68, 26);

    useKeyButton.setBounds (340, 420, 220, 28);

    for (size_t i = 11; i < 14; ++i)
    {
        const int x = 32 + (int) (i - 11) * 140;
        knobs[i].label.setBounds (x, 604, 120, 20);
        knobs[i].slider.setBounds (x, 624, 120, 114);
    }
    toggles[1].button.setBounds (480, 640, 220, 28);
    toggles[2].button.setBounds (480, 680, 120, 28);
}
