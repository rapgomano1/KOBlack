#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "ChopEngine.h"
#include "PresetManager.h"

class RevchopProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    RevchopProcessor();
    ~RevchopProcessor() override { stopTimer(); }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "REVCHOP"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter("bypass"); }

    bool loadFile(const juce::File&);
    void setSource(juce::AudioBuffer<float>, double rate, const juce::String& name);
    void loadDemo();
    void startCapture() { capState = 1; }
    bool capturing() const { return capState != 0; }
    void finishCapture();
    // La fuente solo se modifica en el hilo de mensajes; ese hilo puede leerla sin bloqueo.
    const rc::Source* source() const { return src.get(); }
    rc::Settings settings(double bpm) const;
    rc::Settings uiSettings() const { auto c = settings(currentBpm.load()); c.cycleSeconds *= beatsPerBar.load() / 4.0; return c; }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    juce::AudioProcessorValueTreeState apvts;
    rc::PatternEngine pattern;
    rc::PresetManager presets;
    std::atomic<int> playStep { -1 };
    std::atomic<bool> internalPlay { false };
    std::atomic<double> currentBpm { 120.0 }, beatsPerBar { 4.0 };
    std::atomic<int> sourceVersion { 0 };
private:
    void timerCallback() override { if (capState == 3) finishCapture(); }
    float param(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

    std::unique_ptr<rc::Source> src;
    juce::SpinLock srcLock;
    juce::AudioBuffer<float> work, capture, dryDelayed, clean;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryLine { 8192 }, plainLine { 8192 };
    juce::SmoothedValue<float> mix, gain, bypassAmt, osAmt;
    std::atomic<int> capState { 0 };
    int capPos = 0, capLen = 0;
    double sr = 44100, internalPos = 0, expectedPos = -1, lastCycleLen = 0;
    long long latchedStep = -1;
    rc::Step step;
    rc::Settings cfg;
    float last[2] {}, offset[2] {}, decay = 0.99f;
    bool jump = false;
    int seenVersion = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RevchopProcessor)
};
