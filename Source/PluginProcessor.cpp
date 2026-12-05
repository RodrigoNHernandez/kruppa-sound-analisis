#include "PluginProcessor.h"
#include "PluginEditor.h"

KruppaProcessor::KruppaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool KruppaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void KruppaProcessor::prepareToPlay (double sampleRate, int)
{
    meterChannels = juce::jlimit (1, ksa::LoudnessMeter::MaxChannels, getTotalNumInputChannels());
    meter.prepare (sampleRate, meterChannels);
}

void KruppaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // El plugin es transparente: el audio pasa sin modificarse; solo se mide.
    if (buffer.getNumChannels() >= meterChannels)
        meter.process (buffer.getArrayOfReadPointers(), buffer.getNumSamples());
}

juce::AudioProcessorEditor* KruppaProcessor::createEditor()
{
    return new KruppaEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KruppaProcessor();
}
