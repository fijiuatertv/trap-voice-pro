#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace tvp::params
{
// Los ID no deben cambiar nunca: FL Studio los usa en proyectos y automatizaciones.
inline constexpr const char* inputGain  = "inputGain";
inline constexpr const char* outputGain = "outputGain";
inline constexpr const char* protect    = "clipProtect";
inline constexpr const char* bypass     = "bypass";
inline constexpr const char* mix        = "mix";
inline constexpr const char* tuneOn     = "tuneOn";
inline constexpr const char* key        = "key";
inline constexpr const char* scale      = "scale";
inline constexpr const char* range      = "voiceRange";
inline constexpr const char* speed      = "retuneSpeed";
inline constexpr const char* transition = "transition";
inline constexpr const char* humanize   = "humanize";
inline constexpr const char* flex       = "flex";
inline constexpr const char* vibrato    = "vibrato";
inline constexpr const char* naturalVibrato = "naturalVibrato";
inline constexpr const char* intensity    = "intensity";
inline constexpr const char* hardTune     = "hardTune";
inline constexpr const char* tracking     = "tracking";
inline constexpr const char* reference    = "referenceHz";
inline constexpr const char* transpose    = "transpose";
inline constexpr const char* formant      = "formantCorrection";
inline constexpr const char* formantShift = "formantShift";
inline constexpr const char* notes[] { "noteC", "noteCs", "noteD", "noteDs", "noteE", "noteF",
                                       "noteFs", "noteG", "noteGs", "noteA", "noteAs", "noteB" };
inline const juce::StringArray noteNames { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
