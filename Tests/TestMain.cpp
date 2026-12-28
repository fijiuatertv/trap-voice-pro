#include "PluginProcessor.h"
#include <cstdio>
#include <cstdlib>
#include <new>

// Contador de reservas de memoria para vigilar el hilo de audio.
// thread_local: solo cuenta el hilo que procesa audio, no los hilos internos de JUCE.
static thread_local bool countAllocations = false;
static std::atomic<int> allocations { 0 };

void* operator new (std::size_t size)
{
    if (countAllocations) ++allocations;
    if (auto* p = std::malloc (size > 0 ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int failures = 0;
static void check (bool ok, const char* name)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FALLO", name);
    if (! ok) ++failures;
}

static void setParam (TrapVoiceProAudioProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static void fillSine (juce::AudioBuffer<float>& b, float amplitude)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / 48000.0));
}

// Prepara un procesador nuevo, procesa una senoidal y devuelve el resultado.
static juce::AudioBuffer<float> run (TrapVoiceProAudioProcessor& p, float amplitude, int numSamples = 512)
{
    juce::AudioBuffer<float> b (2, numSamples);
    juce::MidiBuffer midi;
    fillSine (b, amplitude);
    p.prepareToPlay (48000.0, 512);
    p.processBlock (b, midi);
    return b;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioBuffer<float> ref (2, 512);
    fillSine (ref, 0.5f);

    const auto maxError = [&ref] (const juce::AudioBuffer<float>& b, float scale)
    {
        float e = 0.0f;
        for (int i = 0; i < 512; ++i)
            e = juce::jmax (e, std::abs (b.getSample (0, i) - scale * ref.getSample (0, i)));
        return e;
    };

    {
        TrapVoiceProAudioProcessor p;
        check (maxError (run (p, 0.5f), 1.0f) < 1.0e-6f, "Ajustes por defecto: audio transparente");
        check (p.getLatencySamples() == 0, "Latencia 0 muestras");
    }
    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::inputGain, -6.0f);
        check (maxError (run (p, 0.5f), juce::Decibels::decibelsToGain (-6.0f)) < 1.0e-4f, "Entrada -6 dB");
    }
    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::outputGain, 24.0f);
        const auto b = run (p, 1.0f);
        check (b.getMagnitude (0, 512) <= tvp::SafetyClipper::ceiling + 1.0e-6f, "Protector: no supera -0,1 dBFS");
        setParam (p, tvp::params::protect, 0.0f);
        check (run (p, 1.0f).getMagnitude (0, 512) > 1.0f, "Protector apagado: no limita");
    }
    {
        TrapVoiceProAudioProcessor p;
        setParam (p, tvp::params::outputGain, -12.0f);
        setParam (p, tvp::params::bypass, 1.0f);
        check (maxError (run (p, 0.5f), 1.0f) < 1.0e-6f, "Bypass devuelve la señal original");
    }
    {
        // Cambio brusco de parámetros sobre una señal continua: no debe haber saltos.
        TrapVoiceProAudioProcessor p;
        p.prepareToPlay (48000.0, 2048);
        juce::AudioBuffer<float> b (2, 2048);
        juce::MidiBuffer midi;
        const auto dc = [&b] { for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill (b.getWritePointer (ch), 0.5f, 2048); };
        dc(); p.processBlock (b, midi);
        float previous = b.getSample (0, 2047), jump = 0.0f;
        for (const bool bypass : { false, true, false })
        {
            setParam (p, tvp::params::outputGain, -24.0f);
            setParam (p, tvp::params::bypass, bypass ? 1.0f : 0.0f);
            dc(); p.processBlock (b, midi);
            for (int i = 0; i < 2048; ++i)
            {
                jump = juce::jmax (jump, std::abs (b.getSample (0, i) - previous));
                previous = b.getSample (0, i);
            }
        }
        check (jump < 0.002f, "Sin clicks al cambiar ganancia y bypass");
    }
    {
        TrapVoiceProAudioProcessor p;
        juce::AudioBuffer<float> b (2, 5000);
        juce::MidiBuffer midi;
        p.prepareToPlay (44100.0, 256);
        fillSine (b, 0.5f);
        b.setSample (0, 10, std::numeric_limits<float>::quiet_NaN());
        b.setSample (1, 20, std::numeric_limits<float>::infinity());

        countAllocations = true;
        p.processBlock (b, midi);
        countAllocations = false;

        check (std::isfinite (b.getMagnitude (0, 5000)) && std::abs (b.getSample (0, 10)) < 1.0e-9f, "NaN/infinito eliminados");
        check (allocations == 0, "Cero reservas de memoria en processBlock (bloque mayor de lo previsto)");
    }
    {
        TrapVoiceProAudioProcessor a, b;
        setParam (a, tvp::params::inputGain, 7.5f);
        setParam (a, tvp::params::protect, 0.0f);
        juce::MemoryBlock state;
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (b.apvts.getRawParameterValue (tvp::params::inputGain)->load() - 7.5f) < 0.01f
               && b.apvts.getRawParameterValue (tvp::params::protect)->load() < 0.5f, "Guardar y recuperar estado");
    }

    // Opcional: captura de la interfaz (variable de entorno TVP_SNAPSHOT=archivo.png)
    if (const char* path = std::getenv ("TVP_SNAPSHOT"))
    {
        TrapVoiceProAudioProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File file (juce::String::fromUTF8 (path));
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
    }

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODO CORRECTO" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
