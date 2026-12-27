#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
namespace rc {
// Pitch shift granular (dos granos Hann solapados al 50 %): cambia el tono sin cambiar la duración.
struct PitchEngine {
    static float interp(const float* d, int a, int len, double pos) {
        pos = std::fmod(pos, (double) len);
        if (pos < 0) pos += len;
        const int i = (int) pos;
        const float f = (float) (pos - i);
        const float x0 = d[a + i], x1 = d[a + juce::jmin(i + 1, len - 1)];
        return x0 + f * (x1 - x0);
    }
    static float read(const float* d, int a, int len, double x, double ratio, double grain) {
        if (std::abs(ratio - 1.0) < 1.0e-6) return interp(d, a, len, juce::jlimit(0.0, len - 1.0, x));
        const double hop = grain * 0.5;
        const auto k = (long long) std::floor(x / hop);
        float out = 0.0f;
        for (long long g = k - 1; g <= k; ++g) {
            const double start = (double) g * hop, local = x - start;
            const float w = 0.5f - 0.5f * (float) std::cos(juce::MathConstants<double>::twoPi * local / grain);
            out += w * interp(d, a, len, start + local * ratio);
        }
        return out;
    }
};
}
