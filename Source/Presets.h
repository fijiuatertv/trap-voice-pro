#pragma once
#include <array>

namespace tvp
{
struct Preset
{
    const char* name;
    float speed, transition;            // ms
    float humanize, flex, vibrato;      // %
    float naturalVibrato, intensity;    // %
    bool hard, formants;
    float formantShift;                 // semitonos
};

// Puntos de partida: conviene ajustarlos de oído con cada voz.
inline constexpr std::array<Preset, 10> presets {{
    //  nombre                  vel    trans  hum  flex  vib  natV  int   hard   form  shift
    { "Natural Vocal",          60.0f, 80.0f, 50,  30,   0,   0,    100,  false, true,  0.0f },
    { "Modern Trap",             5.0f, 10.0f,  0,   0,  60,   0,    100,  false, true,  0.0f },
    { "Hard Autotune",           0.0f,  0.0f,  0,   0, 100,   0,    100,  true,  true,  0.0f },
    { "Reggaeton",              10.0f, 25.0f, 10,   0,  30,   0,    100,  false, true,  0.0f },
    { "Melodic Rap",            18.0f, 40.0f, 25,  10,  20,   0,    100,  false, true,  0.0f },
    { "Pop Vocal",              35.0f, 50.0f, 35,  20,  10,   0,     90,  false, true,  0.0f },
    { "R&B",                    70.0f, 90.0f, 60,  45,   0,  15,     85,  false, true,  0.0f },
    { "Robotic Voice",           0.0f,  0.0f,  0,   0, 100,   0,    100,  true,  false, 2.0f },
    { "Fast Retune",             2.0f, 15.0f,  0,   0,   0,   0,    100,  false, true,  0.0f },
    { "Transparent Correction", 120.0f,120.0f, 70,  50,   0,   0,     70,  false, true,  0.0f },
}};
}
