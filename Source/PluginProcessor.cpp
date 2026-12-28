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
    chain.setSettings ({ inputDb->load(), outputDb->load(),
                         protectOn->load() > 0.5f, bypassOn->load() > 0.5f });
}

void TrapVoiceProAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedBlockSize = juce::jmax (1, samplesPerBlock);
    updateSettings();
    chain.prepare (sampleRate, preparedBlockSize, getTotalNumOutputChannels());
    setLatencySamples (chain.getLatencySamples());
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

    // FL Studio puede enviar bloques de tamaño variable: se trocean si exceden lo preparado.
    for (int start = 0; start < numSamples; start += preparedBlockSize)
    {
        juce::AudioBuffer<float> slice (buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                        start, juce::jmin (preparedBlockSize, numSamples - start));
        chain.process (slice);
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
