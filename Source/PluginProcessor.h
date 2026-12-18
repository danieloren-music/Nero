#pragma once
#include <JuceHeader.h>

// Nero: audio passes through untouched; a copy of the signal feeds the visualizer.
class NeroProcessor : public juce::AudioProcessor
{
public:
    NeroProcessor();
    ~NeroProcessor() override = default;

    void prepareToPlay (double sampleRate, int) override { currentSampleRate = sampleRate; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Nero"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Copies the most recent n samples (n <= fifoSize) of left/right audio.
    void copyLatest (float* left, float* right, int n) const;
    double getSampleRateHz() const { return currentSampleRate.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int fifoSize = 1 << 14;
    static constexpr int fifoMask = fifoSize - 1;
    std::array<float, fifoSize> bufL {}, bufR {};
    std::atomic<int> writePos { 0 };
    std::atomic<double> currentSampleRate { 44100.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeroProcessor)
};
