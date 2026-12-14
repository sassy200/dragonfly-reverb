#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <vector>

namespace DISTRHO {}
#include "DSP.hpp"
#include "DistrhoPluginInfo.h"
#include "DragonflyVersion.h"
using namespace DISTRHO;

class DragonflyProcessor : public juce::AudioProcessor
{
public:
    DragonflyProcessor()
        : AudioProcessor(BusesProperties()
              .withInput("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          dsp(44100.0)
    {
        for (int i = 0; i < (int) paramCount; ++i)
        {
            auto* p = new juce::AudioParameterFloat(
                juce::ParameterID{ PARAMS[i].symbol, 1 }, PARAMS[i].name,
                juce::NormalisableRange<float>(PARAMS[i].range_min, PARAMS[i].range_max),
                banks[DEFAULT_BANK].presets[DEFAULT_PRESET].params[i]);
            addParameter(p);
            params.push_back(p);
            last.push_back(std::nanf(""));
        }
        program = DEFAULT_BANK * PRESETS_PER_BANK + DEFAULT_PRESET;
    }

    const std::vector<juce::AudioParameterFloat*>& getParams() const { return params; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return NUM_BANKS * PRESETS_PER_BANK; }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName(int i) override
    {
        return banks[i / PRESETS_PER_BANK].presets[i % PRESETS_PER_BANK].name;
    }
    void changeProgramName(int, const juce::String&) override {}
    void setCurrentProgram(int i) override
    {
        if (i < 0 || i >= getNumPrograms()) return;
        program = i;
        auto& pr = banks[i / PRESETS_PER_BANK].presets[i % PRESETS_PER_BANK];
        for (int k = 0; k < (int) params.size(); ++k)
        {
#ifdef DF_HALL_UI
            // like the original UI, presets don't touch the four level faders
            if (k == (int) paramDry || k == (int) paramEarly
                || k == (int) paramEarlySend || k == (int) paramLate) continue;
#endif
            params[(size_t) k]->setValueNotifyingHost(
                params[(size_t) k]->convertTo0to1(pr.params[k]));
        }
    }

    void prepareToPlay(double sr, int block) override
    {
        dsp.sampleRateChanged(sr);
        inBuf.setSize(2, juce::jmax(block, 512));
        for (auto& v : last) v = std::nanf("");
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        if (buf.getNumChannels() < 2) return;

        for (int k = 0; k < (int) params.size(); ++k)
        {
            float v = params[(size_t) k]->get();
            if (v != last[(size_t) k]) { dsp.setParameterValue((uint32_t) k, v); last[(size_t) k] = v; }
        }

        if (inBuf.getNumSamples() < n) inBuf.setSize(2, n, false, false, true);
        inBuf.copyFrom(0, 0, buf, 0, 0, n);
        inBuf.copyFrom(1, 0, buf, 1, 0, n);

        const float* in[2]  = { inBuf.getReadPointer(0), inBuf.getReadPointer(1) };
        float* out[2]       = { buf.getWritePointer(0), buf.getWritePointer(1) };
        dsp.run(in, out, (uint32_t) n);
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation(juce::MemoryBlock& dest) override
    {
        juce::XmlElement xml("DF");
        xml.setAttribute("program", program);
        for (int k = 0; k < (int) params.size(); ++k)
            xml.setAttribute(PARAMS[k].symbol, (double) params[(size_t) k]->get());
        copyXmlToBinary(xml, dest);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary(data, size))
        {
            program = xml->getIntAttribute("program", 0);
            for (int k = 0; k < (int) params.size(); ++k)
                if (xml->hasAttribute(PARAMS[k].symbol))
                    *params[(size_t) k] = (float) xml->getDoubleAttribute(PARAMS[k].symbol);
        }
    }

private:
    DragonflyReverbDSP dsp;
    std::vector<juce::AudioParameterFloat*> params;
    std::vector<float> last;
    juce::AudioBuffer<float> inBuf { 2, 512 };
    int program = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DragonflyProcessor)
};

#ifdef DF_HALL_UI
#include "Editor.h"
#endif

juce::AudioProcessorEditor* DragonflyProcessor::createEditor()
{
#ifdef DF_HALL_UI
    return new DFUI::Editor(*this);
#else
    return new juce::GenericAudioProcessorEditor(*this);
#endif
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DragonflyProcessor();
}
