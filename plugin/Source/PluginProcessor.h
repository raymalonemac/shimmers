#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

#include "shimmers_api.h"

class ShimmersProcessor : public juce::AudioProcessor
{
public:
    ShimmersProcessor();
    ~ShimmersProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Shimmers"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Editor -> audio thread requests and audio -> editor feedback.
    std::atomic<bool> strumRequest { false }, knobPitchRequest { false };
    std::atomic<bool> noteMode { false };
    std::atomic<float> lfoValue { 0.0f }, lastNote { 60.0f };
    std::atomic<int> strumFlash { 0 };
    bool hasAudioInput() const { return getTotalNumInputChannels() > 0; }

private:
    void renderEngine (const float* in, float* outL, float* outR, int n);
    void applyParameters (int numSamples);

    shimmers::Handle* engine = nullptr;
    double hostRate = 48000.0;
    float lfoPhase = 0.0f, bend = 0.0f;

    // Resampling between the host rate and the engine's fixed 48 kHz.
    std::vector<float> inFifo, outL48, outR48;
    double inReadPos = 0.0, outReadPos = 0.0;
    int outCount = 0;
    std::vector<float> scratchIn, scratchL, scratchR, monoIn;
    juce::AudioBuffer<float> outBuf;

    std::atomic<float>* p[20] {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShimmersProcessor)
};
