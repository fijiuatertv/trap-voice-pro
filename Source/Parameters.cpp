#include "Parameters.h"

namespace tvp::params
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const auto gain = [] (const char* id, const char* name)
    {
        return std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name,
            NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withLabel ("dB"));
    };

    layout.add (gain (inputGain,  "Volumen de entrada"),
                gain (outputGain, "Volumen de salida"),
                std::make_unique<AudioParameterBool> (ParameterID { protect, 1 }, "Protector de clipping", true),
                std::make_unique<AudioParameterBool> (ParameterID { bypass, 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { mix, 2 }, "Dry/Wet",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                    AudioParameterFloatAttributes().withLabel ("%")));
    const auto percent = [] (const char* id, const char* name, float initial)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name,
            NormalisableRange<float> (0.0f, 100.0f, 1.0f), initial, AudioParameterFloatAttributes().withLabel ("%"));
    };
    const auto millis = [] (const char* id, const char* name, float initial)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name,
            NormalisableRange<float> (0.0f, 400.0f, 1.0f, 0.5f), initial, AudioParameterFloatAttributes().withLabel ("ms"));
    };

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { tuneOn, 2 }, "Autotune", true),
                std::make_unique<AudioParameterChoice> (ParameterID { key, 2 }, "Tonalidad", noteNames, 0),
                std::make_unique<AudioParameterChoice> (ParameterID { scale, 2 }, "Escala",
                    StringArray { "Cromatica", "Mayor", "Menor", "Personalizada" }, 0),
                std::make_unique<AudioParameterChoice> (ParameterID { range, 2 }, "Tipo de voz",
                    StringArray { "Grave", "Alto/Tenor", "Soprano", "Instrumento" }, 1),
                millis (speed, "Velocidad de autotune", 20.0f),
                millis (transition, "Transicion", 20.0f),
                percent (humanize, "Humanizar", 0.0f),
                percent (flex, "Flex", 0.0f),
                percent (vibrato, "Corregir vibrato", 0.0f));

    const auto number = [] (const char* id, const char* name, float lowest, float highest, float step,
                            float initial, const char* unit)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 3 }, name,
            NormalisableRange<float> (lowest, highest, step), initial, AudioParameterFloatAttributes().withLabel (unit));
    };
    layout.add (number (naturalVibrato, "Vibrato natural", -100.0f, 100.0f, 1.0f, 0.0f, "%"),
                number (intensity, "Intensidad", 0.0f, 100.0f, 1.0f, 100.0f, "%"),
                number (tracking, "Tracking", 0.0f, 100.0f, 1.0f, 50.0f, "%"),
                number (reference, "Afinacion de referencia", 415.0f, 466.0f, 0.1f, 440.0f, "Hz"),
                std::make_unique<AudioParameterInt> (ParameterID { transpose, 3 }, "Transponer", -12, 12, 0),
                number (formantShift, "Formante", -6.0f, 6.0f, 0.1f, 0.0f, "st"),
                std::make_unique<AudioParameterBool> (ParameterID { formant, 3 }, "Correccion de formantes", true),
                std::make_unique<AudioParameterBool> (ParameterID { hardTune, 3 }, "Modo Hard Tune", false));

    for (int i = 0; i < 12; ++i)
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { notes[i], 2 }, "Nota " + noteNames[i], true));

    return layout;
}
}
