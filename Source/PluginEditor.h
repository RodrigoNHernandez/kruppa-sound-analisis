#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class KruppaEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit KruppaEditor (KruppaProcessor&);
    ~KruppaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    KruppaProcessor& processor;
    juce::TextButton resetButton { "Reset" };
    ksa::LoudnessValues values;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KruppaEditor)
};
