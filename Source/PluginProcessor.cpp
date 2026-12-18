#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

juce::AudioProcessorValueTreeState::ParameterLayout NeroProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "theme", 1 }, "Theme",
                StringArray { "Nebula", "Inferno", "Ocean", "Matrix", "Neon City", "Aurora" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, "Wave Shape",
                StringArray { "Wave Line", "Spectrum Bars", "Radial Burst", "Ribbons",
                              "Spiral Galaxy", "Lissajous", "Tunnel", "Fusion" }, 2));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "colorMode", 1 }, "Colour Mode",
                StringArray { "Theme", "Single", "Dual", "Triple", "Rainbow" }, 0));

    auto unit = NormalisableRange<float> (0.0f, 1.0f, 0.001f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "hue1", 1 }, "Colour 1", unit, 0.78f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "hue2", 1 }, "Colour 2", unit, 0.52f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "hue3", 1 }, "Colour 3", unit, 0.10f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "saturation", 1 }, "Saturation", unit, 0.90f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity",
                NormalisableRange<float> (0.1f, 4.0f, 0.01f, 0.6f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, "Speed",
                NormalisableRange<float> (0.1f, 3.0f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "glow", 1 }, "Glow", unit, 0.75f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "smoothing", 1 }, "Smoothing",
                NormalisableRange<float> (0.0f, 0.95f, 0.001f), 0.6f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "background", 1 }, "Background", unit, 0.85f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "particles", 1 }, "Particles", true));
    return layout;
}

NeroProcessor::NeroProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NERO_STATE", createLayout())
{
}

bool NeroProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void NeroProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 1) return;

    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : l;

    const int w = writePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const int idx = (w + i) & fifoMask;
        bufL[(size_t) idx] = l[i];
        bufR[(size_t) idx] = r[i];
    }
    writePos.store ((w + n) & fifoMask, std::memory_order_release);
    // audio is left untouched: Nero is a pure visual effect
}

void NeroProcessor::copyLatest (float* left, float* right, int n) const
{
    const int w = writePos.load (std::memory_order_acquire);
    const int start = (w - n + fifoSize) & fifoMask;
    for (int i = 0; i < n; ++i)
    {
        const int idx = (start + i) & fifoMask;
        left[i]  = bufL[(size_t) idx];
        right[i] = bufR[(size_t) idx];
    }
}

AudioProcessorEditor* NeroProcessor::createEditor() { return new NeroEditor (*this); }

void NeroProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void NeroProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NeroProcessor(); }
