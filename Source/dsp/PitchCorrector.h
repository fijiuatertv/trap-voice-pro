#pragma once
#include "Scales.h"
#include <algorithm>

namespace tvp
{
struct TuneSettings
{
    Scale scale = Scale::chromatic;
    int key = 0, customMask = 0xfff;
    float speedMs = 20.0f;       // velocidad de corrección (0 = instantánea)
    float transitionMs = 20.0f;  // deslizamiento entre notas
    float humanize = 0.0f;       // 0..1: relaja la corrección en notas largas
    float flex = 0.0f;           // 0..1: deja libres las notas lejanas (bends)
    float vibrato = 0.0f;        // 0..1: cuánto vibrato se elimina
    float naturalVibrato = 0.0f; // -1..1: reduce o exagera el vibrato que ya tiene la voz
    float intensity = 1.0f;      // 0..1: cantidad total de corrección
};

/** Decide cuántos semitonos hay que desplazar la voz en cada análisis. */
class PitchCorrector
{
public:
    void reset() noexcept { active = false; correction = 0.0f; target = 0.0f; }

    /** midi: tono detectado; dt: segundos desde el análisis anterior. */
    float process (float midi, float dt, const TuneSettings& s) noexcept
    {
        // Las notas desactivadas se excluyen en cualquier escala.
        const int mask = scaleMask (s.scale, s.key, s.customMask) & s.customMask;
        const float candidate = nearestNote (midi, mask);
        const bool currentAllowed = active && ((mask >> (((int) target % 12 + 12) % 12)) & 1);

        // Histéresis: evita saltar entre dos notas cuando la voz está justo en medio.
        if (! currentAllowed || std::abs (midi - candidate) + 0.15f < std::abs (midi - target))
        {
            if (! active) { glide = candidate; centre = midi; correction = 0.0f; }
            target = candidate;
            held = 0.0f;
            active = true;
        }

        held += dt;
        glide += (target - glide) * smoothing (s.transitionMs, dt);
        if (std::abs (midi - centre) > 1.0f) centre = midi;          // cambio de nota real
        centre += (midi - centre) * smoothing (200.0f, dt);          // tono sin vibrato

        float amount = 1.0f;
        if (s.flex > 0.0f)
        {
            const float range = 1.0f - 0.85f * s.flex;               // en semitonos
            amount = std::clamp ((range + 0.25f - std::abs (centre - target)) / 0.25f, 0.0f, 1.0f);
        }

        const float relax = std::clamp ((held - 0.15f) / 0.3f, 0.0f, 1.0f);
        const float speed = s.speedMs + s.humanize * relax * 300.0f;

        const float deviation = midi - centre;
        const float base = (glide - centre) * amount;
        correction += (base - correction) * smoothing (speed, dt);

        // Con velocidad 0 la corrección sigue al tono exacto (efecto "hard tune").
        const float vibratoChange = deviation * (s.naturalVibrato - s.vibrato * amount);
        return s.intensity * std::clamp (correction + vibratoChange, -12.0f, 12.0f);
    }

    float getTarget() const noexcept { return target; }

private:
    static float smoothing (float ms, float dt) noexcept
    {
        return ms <= 0.0f ? 1.0f : 1.0f - std::exp (-dt / (ms * 0.001f));
    }

    bool active = false;
    float target = 0.0f, glide = 0.0f, centre = 0.0f, correction = 0.0f, held = 0.0f;
};
}
