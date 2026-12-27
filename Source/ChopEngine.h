#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "PatternEngine.h"
#include "PitchEngine.h"
#include "ReverseEngine.h"
namespace rc {
struct Source {
    juce::AudioBuffer<float> audio;          // siempre 2 canales
    double sampleRate = 44100.0;
    juce::String name;
    std::array<int, numSteps + 1> transients {};
};
struct Settings {
    double fadeMs = 5, speed = 1, bpm = 120, cycleSeconds = 2;
    int globalSemis = 0, stutter = 1;
    bool perChopPitch = false, transient = false;
    ReverseMode reverse = ReverseMode::pattern;
};
struct ChopEngine {
    // 8 cortes: iguales sobre la región del bucle, o en los ataques detectados.
    static std::pair<int, int> bounds(const Source& s, int slice, const Settings& c) {
        if (c.transient) return { s.transients[(size_t) slice], s.transients[(size_t) slice + 1] };
        const int region = juce::jlimit(numSteps * 2, s.audio.getNumSamples(), (int) (c.cycleSeconds * s.sampleRate));
        return { (int) ((long long) region * slice / numSteps), (int) ((long long) region * (slice + 1) / numSteps) };
    }
    static void findTransients(Source& s) {
        const int n = s.audio.getNumSamples(), hop = 512, frames = n / hop;
        std::vector<std::pair<float, int>> peaks;
        float prev = 0;
        for (int f = 0; f < frames; ++f) {
            const float e = s.audio.getRMSLevel(0, f * hop, hop);
            if (e - prev > 0.02f) peaks.push_back({ e - prev, f * hop });
            prev = e;
        }
        std::sort(peaks.rbegin(), peaks.rend());
        std::vector<int> marks { 0 };
        for (auto& p : peaks) {
            if ((int) marks.size() == numSteps) break;
            bool far = p.second < n - n / 32;
            for (int m : marks) far = far && std::abs(m - p.second) > n / 32;
            if (far) marks.push_back(p.second);
        }
        // Si faltan ataques, se divide el tramo más largo.
        while ((int) marks.size() < numSteps) {
            std::sort(marks.begin(), marks.end());
            int best = 0, at = 0;
            for (size_t i = 0; i < marks.size(); ++i) {
                const int len = (i + 1 < marks.size() ? marks[i + 1] : n) - marks[i];
                if (len > best) { best = len; at = marks[i] + len / 2; }
            }
            marks.push_back(at);
        }
        std::sort(marks.begin(), marks.end());
        for (int i = 0; i < numSteps; ++i) s.transients[(size_t) i] = marks[(size_t) i];
        s.transients[numSteps] = n;
    }
    // Muestra estéreo en el instante t (muestras de salida) dentro de un paso.
    static void render(const Source& s, const Settings& c, Step st, int index, long long cycle,
                       double t, double stepLen, double outRate, float& l, float& r) {
        l = r = 0;
        if (! st.active || s.audio.getNumSamples() < numSteps * 2) return;
        const auto [a, b] = bounds(s, st.slice, c);
        const int len = b - a;
        if (len < 2) return;
        const double toSource = s.sampleRate / outRate;
        const double repLen = stepLen / c.stutter;
        const double u = std::fmod(t, repLen);
        const double playLen = juce::jmin(repLen, len / toSource / c.speed);
        if (u >= playLen) return;
        const bool rev = ReverseEngine::resolve(c.reverse, st.reversed, index, cycle);
        const double x = (rev ? juce::jmax(0.0, playLen - 1.0 - u) : u) * c.speed * toSource;
        const int semis = juce::jlimit(-24, 24, c.globalSemis + (c.perChopPitch ? st.semis : 0));
        const double ratio = std::pow(2.0, semis / 12.0), grain = 0.05 * s.sampleRate;
        const double fade = juce::jmax(1.0, juce::jmin(c.fadeMs * 0.001 * outRate, playLen * 0.5));
        const double edge = juce::jlimit(0.0, 1.0, juce::jmin(u, playLen - 1.0 - u) / fade);
        const float g = (float) (0.5 - 0.5 * std::cos(juce::MathConstants<double>::pi * edge));
        l = g * PitchEngine::read(s.audio.getReadPointer(0), a, len, x, ratio, grain);
        r = g * PitchEngine::read(s.audio.getReadPointer(1), a, len, x, ratio, grain);
    }
};
}
