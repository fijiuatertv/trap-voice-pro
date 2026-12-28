#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace tvp::params
{
// Los ID no deben cambiar nunca: FL Studio los usa en proyectos y automatizaciones.
inline constexpr const char* inputGain  = "inputGain";
inline constexpr const char* outputGain = "outputGain";
inline constexpr const char* protect    = "clipProtect";
inline constexpr const char* bypass     = "bypass";

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
