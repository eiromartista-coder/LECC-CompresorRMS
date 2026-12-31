#pragma once
#include <JuceHeader.h>
#include "VocalLeveler.h"

class LeccProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    LeccProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                           .withOutput ("Out", juce::AudioChannelSet::stereo())),
          apvts (*this, nullptr, "STATE", layout()) {}
    ~LeccProcessor() override { cancelPendingUpdate(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using F = juce::AudioParameterFloat; using B = juce::AudioParameterBool; using ID = juce::ParameterID;
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (std::make_unique<F> (ID { "target", 1 }, "RMS Objetivo", juce::NormalisableRange<float> (-30.0f, -6.0f, 0.1f), -15.0f));
        l.add (std::make_unique<F> (ID { "speed", 1 }, "Velocidad", juce::NormalisableRange<float> (0.25f, 4.0f, 0.01f, 0.5f), 1.0f));
        l.add (std::make_unique<F> (ID { "sens", 1 }, "Sensibilidad", juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f));
        l.add (std::make_unique<B> (ID { "bypass", 1 }, "Bypass", false));
        l.add (std::make_unique<B> (ID { "learn", 1 }, "Aprender 1a vocal", true));
        return l;
    }

    void prepareToPlay (double sr, int) override
    {
        engine.prepare (sr);
        setLatencySamples (engine.latency());
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override
    {
        const auto out = b.getMainOutputChannelSet();
        return out == b.getMainInputChannelSet()
            && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        const bool waiting = pending.load();
        engine.target = waiting ? learnedDb.load() : value ("target");
        engine.learn  = ! waiting && value ("learn") > 0.5f;
        engine.speed  = value ("speed");
        engine.sens   = value ("sens");
        engine.bypass = value ("bypass") > 0.5f;
        engine.captured = false;
        engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());

        if (engine.captured) { learnedDb = engine.target; pending = true; triggerAsyncUpdate(); }
        inDb = engine.inDb; outDb = engine.outDb; gainDb = engine.bypass ? 0.0f : engine.gainDb;
    }

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "LECC Vocal Leveler"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.13; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& d) override
    {
        if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inDb { -60.0f }, outDb { -60.0f }, gainDb { 0.0f };

private:
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void set (const char* id, float v)
    {
        auto* p = apvts.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
    void handleAsyncUpdate() override { set ("target", learnedDb.load()); set ("learn", 0.0f); pending = false; }

    VocalLeveler engine;
    std::atomic<float> learnedDb { -15.0f };
    std::atomic<bool> pending { false };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LeccProcessor)
};
