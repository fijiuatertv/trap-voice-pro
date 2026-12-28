#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace tvp
{
/** Contrato común de todos los módulos DSP (autotune, EQ, reverb...).
    Reglas para process(): sin reservar memoria, sin bloqueos, sin acceso a disco. */
class AudioModule
{
public:
    virtual ~AudioModule() = default;

    /** Se llama antes de reproducir; aquí SÍ se puede reservar memoria. */
    virtual void prepare (double sampleRate, int maxBlockSize, int numChannels) = 0;

    /** Borra el estado interno (colas, filtros...). */
    virtual void reset() = 0;

    /** Procesa en el hilo de audio. */
    virtual void process (juce::AudioBuffer<float>& buffer) noexcept = 0;

    /** Retardo que introduce el módulo, en muestras. */
    virtual int getLatencySamples() const noexcept { return 0; }
};
}
