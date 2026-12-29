#include "PluginProcessor.h"
#include "PluginEditor.h"

TrapVoiceProAudioProcessor::TrapVoiceProAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TVP_STATE", tvp::params::createLayout())
{
    inputDb   = apvts.getRawParameterValue (tvp::params::inputGain);
    outputDb  = apvts.getRawParameterValue (tvp::params::outputGain);
    protectOn = apvts.getRawParameterValue (tvp::params::protect);
    bypassOn  = apvts.getRawParameterValue (tvp::params::bypass);
    mixPercent = apvts.getRawParameterValue (tvp::params::mix);

    namespace id = tvp::params;
    tuneOn     = apvts.getRawParameterValue (id::tuneOn);
    key        = apvts.getRawParameterValue (id::key);
    scale      = apvts.getRawParameterValue (id::scale);
    range      = apvts.getRawParameterValue (id::range);
    speed      = apvts.getRawParameterValue (id::speed);
    transition = apvts.getRawParameterValue (id::transition);
    humanize   = apvts.getRawParameterValue (id::humanize);
    flex       = apvts.getRawParameterValue (id::flex);
    vibrato    = apvts.getRawParameterValue (id::vibrato);
    for (size_t i = 0; i < notes.size(); ++i)
        notes[i] = apvts.getRawParameterValue (id::notes[i]);

    // El cambio de latencia se comunica a FL desde el hilo de mensajes.
    startTimerHz (10);
}

bool TrapVoiceProAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();

    // Mono->mono, mono->estéreo y estéreo->estéreo.
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void TrapVoiceProAudioProcessor::updateSettings() noexcept
{
    tvp::VocalChain::Settings s;
    s.inputDb  = inputDb->load();
    s.outputDb = outputDb->load();
    s.mix      = mixPercent->load() * 0.01f;
    s.protect  = protectOn->load() > 0.5f;
    s.bypass   = bypassOn->load() > 0.5f;
    s.tuneOn   = tuneOn->load() > 0.5f;
    s.range    = (tvp::AutoTune::Range) juce::roundToInt (range->load());

    s.tune.scale        = (tvp::Scale) juce::roundToInt (scale->load());
    s.tune.key          = juce::roundToInt (key->load());
    s.tune.speedMs      = speed->load();
    s.tune.transitionMs = transition->load();
    s.tune.humanize     = humanize->load() * 0.01f;
    s.tune.flex         = flex->load() * 0.01f;
    s.tune.vibrato      = vibrato->load() * 0.01f;
    s.tune.customMask   = 0;
    for (int i = 0; i < 12; ++i)
        if (notes[(size_t) i]->load() > 0.5f)
            s.tune.customMask |= 1 << i;

    chain.setSettings (s);
    chainLatency.store (chain.getLatencySamples());
}

void TrapVoiceProAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedBlockSize = juce::jmax (1, samplesPerBlock);
    updateSettings();
    chain.prepare (sampleRate, preparedBlockSize, getTotalNumOutputChannels());
    chainLatency.store (chain.getLatencySamples());
    setLatencySamples (chainLatency.load());
}

void TrapVoiceProAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    if (preparedBlockSize == 0 || numSamples == 0)
        return;

    // Entrada mono y salida estéreo: copiar la voz a los dos canales.
    if (getTotalNumInputChannels() == 1 && getTotalNumOutputChannels() == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    updateSettings();

    if (auto* host = getPlayHead())
        if (const auto pos = host->getPosition())
            if (const auto bpm = pos->getBpm())
                hostBpm.store (*bpm);

    // FL Studio puede enviar bloques de tamaño variable: se trocean si exceden lo preparado.
    for (int start = 0; start < numSamples; start += preparedBlockSize)
    {
        juce::AudioBuffer<float> slice (buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                        start, juce::jmin (preparedBlockSize, numSamples - start));
        chain.process (slice);
    }
}

void TrapVoiceProAudioProcessor::timerCallback()
{
    if (preparedBlockSize > 0 && chainLatency.load() != getLatencySamples())
        setLatencySamples (chainLatency.load());
}

void TrapVoiceProAudioProcessor::setParameter (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

juce::AudioProcessorParameter* TrapVoiceProAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter (tvp::params::bypass);
}

void TrapVoiceProAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void TrapVoiceProAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TrapVoiceProAudioProcessor::createEditor()
{
    return new TrapVoiceProAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TrapVoiceProAudioProcessor();
}
