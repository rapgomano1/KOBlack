#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "ChopEngine.h"
namespace rc {
struct ExportManager {
    static juce::AudioBuffer<float> renderStep(const Source& s, const Settings& c, Step st, int index, double rate) {
        const double stepLen = c.cycleSeconds * rate / numSteps;
        juce::AudioBuffer<float> out(2, juce::jmax(1, (int) std::llround(stepLen)));
        for (int i = 0; i < out.getNumSamples(); ++i)
            ChopEngine::render(s, c, st, index, 0, i, stepLen, rate, out.getWritePointer(0)[i], out.getWritePointer(1)[i]);
        return out;
    }
    static juce::AudioBuffer<float> renderPattern(const Source& s, const Settings& c, const PatternEngine& p, double rate) {
        const double stepLen = c.cycleSeconds * rate / numSteps;
        juce::AudioBuffer<float> out(2, (int) std::llround(stepLen * numSteps));
        for (int i = 0; i < out.getNumSamples(); ++i) {
            const int k = juce::jmin(numSteps - 1, (int) (i / stepLen));
            ChopEngine::render(s, c, p.get(k), k, 0, i - k * stepLen, stepLen, rate, out.getWritePointer(0)[i], out.getWritePointer(1)[i]);
        }
        return out;
    }
    static bool writeWav(const juce::File& f, const juce::AudioBuffer<float>& b, double rate) {
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        std::unique_ptr<juce::FileOutputStream> os(f.createOutputStream());
        if (os == nullptr) return false;
        std::unique_ptr<juce::AudioFormatWriter> w(juce::WavAudioFormat().createWriterFor(os.get(), rate, 2, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();
        return w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
};
}
