#pragma once
#include <array>
#include <cmath>

namespace tvp
{
enum class Scale { chromatic = 0, major, minor, custom };

/** Máscara de 12 bits: el bit 0 es DO, el 1 DO#, ... el 11 SI. */
inline int scaleMask (Scale scale, int key, int customMask) noexcept
{
    constexpr int major = 0b101010110101;   // 0 2 4 5 7 9 11
    constexpr int minor = 0b010110101101;   // 0 2 3 5 7 8 10
    if (scale == Scale::chromatic) return 0xfff;
    if (scale == Scale::custom)    return customMask & 0xfff;
    const int base = scale == Scale::major ? major : minor;
    return ((base << key) | (base >> (12 - key))) & 0xfff;
}

/** Nota MIDI permitida más cercana. Si no hay ninguna, devuelve la entrada. */
inline float nearestNote (float midi, int mask) noexcept
{
    float best = midi, distance = 100.0f;
    const int centre = (int) std::lround (midi);
    for (int note = centre - 12; note <= centre + 12; ++note)
        if ((mask >> (((note % 12) + 12) % 12)) & 1)
            if (std::abs ((float) note - midi) < distance)
            {
                distance = std::abs ((float) note - midi);
                best = (float) note;
            }
    return best;
}

/** Estima la tonalidad comparando las notas cantadas con los perfiles de Krumhansl-Kessler.
    Necesita varios segundos de melodía; puede confundir una tonalidad con su relativa. */
class KeyDetector
{
public:
    void reset() noexcept { histogram.fill (0.0f); total = 0.0f; key = -1; minorMode = false; }

    void add (float midi, float seconds) noexcept
    {
        // Olvido lento (unos 30 s) para seguir un cambio de canción.
        const float keep = std::exp (-seconds / 30.0f);
        for (auto& h : histogram) h *= keep;
        total = total * keep + seconds;
        histogram[(size_t) ((((int) std::lround (midi)) % 12 + 12) % 12)] += seconds;
    }

    void analyse() noexcept
    {
        if (total < 3.0f) { key = -1; return; }

        static constexpr float majorProfile[12] { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
        static constexpr float minorProfile[12] { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

        float best = -2.0f;
        for (int mode = 0; mode < 2; ++mode)
            for (int tonic = 0; tonic < 12; ++tonic)
            {
                const float r = correlate (mode == 0 ? majorProfile : minorProfile, tonic);
                if (r > best) { best = r; key = tonic; minorMode = mode == 1; }
            }
    }

    int getKey() const noexcept     { return key; }        // -1 = aún sin datos
    bool isMinor() const noexcept   { return minorMode; }

private:
    float correlate (const float* profile, int tonic) const noexcept
    {
        float meanH = 0.0f, meanP = 0.0f;
        for (int i = 0; i < 12; ++i) { meanH += histogram[(size_t) i] / 12.0f; meanP += profile[i] / 12.0f; }

        float hp = 0.0f, hh = 0.0f, pp = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float h = histogram[(size_t) ((i + tonic) % 12)] - meanH, p = profile[i] - meanP;
            hp += h * p; hh += h * h; pp += p * p;
        }
        return hh > 0.0f ? hp / std::sqrt (hh * pp) : -1.0f;
    }

    std::array<float, 12> histogram {};
    float total = 0.0f;
    int key = -1;
    bool minorMode = false;
};
}
