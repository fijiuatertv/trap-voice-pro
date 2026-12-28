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
    return layout;
}
}
