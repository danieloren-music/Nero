#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// The visual engine: analyses the audio (FFT, bass/mid/high, beat detection)
// and paints themed, audio-reactive graphics at 60 fps.
class Visualizer : public juce::Component, private juce::Timer
{
public:
    explicit Visualizer (NeroProcessor&);
    ~Visualizer() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int numBands = 64;

    struct Particle { juce::Point<float> p, v; float life, maxLife, size, t; };

    void timerCallback() override;
    void readParams();
    void analyse();
    void updateParticles (float dt);
    void spawn (int n, bool burst);
    juce::Colour colourAt (float t) const;

    void glowLine (juce::Graphics&, const std::vector<juce::Point<float>>&, bool closed,
                   float width, float alpha = 1.0f, bool pingPong = false,
                   const juce::Colour* flat = nullptr) const;

    void drawBackground (juce::Graphics&, float w, float h);
    void drawWave       (juce::Graphics&, float w, float h);
    void drawBars       (juce::Graphics&, float w, float h);
    void drawRadial     (juce::Graphics&, float w, float h);
    void drawRibbons    (juce::Graphics&, float w, float h);
    void drawSpiral     (juce::Graphics&, float w, float h);
    void drawLissajous  (juce::Graphics&, float w, float h);
    void drawTunnel     (juce::Graphics&, float w, float h);
    void drawParticles  (juce::Graphics&);

    NeroProcessor& proc;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };

    std::array<float, fftSize * 2> fftData {};
    std::array<float, fftSize> wl {}, wr {};
    std::array<float, numBands> bands {}, peaks {};
    std::vector<Particle> particles;
    std::vector<juce::Point<float>> stars;
    std::vector<float> starSpeed;
    juce::Random rng;

    juce::Colour pal[3];
    int mode = 0, theme = 0, shape = 2;
    float sat = 0.9f, sens = 1.0f, speed = 1.0f, glow = 0.75f, smooth = 0.6f, bgAmt = 0.85f;
    bool partsOn = true;

    float bass = 0, mid = 0, high = 0, level = 0, bassAvg = 0;
    float beat = 0, beatCooldown = 0, spawnAcc = 0;
    float time = 0, phase = 0, tunnelZ = 0, fallT = 0, gridT = 0, hueShift = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Visualizer)
};
