#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <array>
namespace rc {
constexpr int numSteps = 8;
struct Step { int slice = 0; bool reversed = false, active = true; int semis = 0; };

// Cada paso se empaqueta en un int atómico: lectura segura desde el hilo de audio.
class PatternEngine {
public:
    PatternEngine() { reset(); }
    static int pack(Step s) { return s.slice | (s.reversed << 3) | (s.active << 4) | ((s.semis + 12) << 5); }
    static Step unpack(int v) { return { v & 7, (v & 8) != 0, (v & 16) != 0, (v >> 5) - 12 }; }
    Step get(int i) const { return unpack(steps[(size_t) i].load()); }
    void set(int i, Step s) { steps[(size_t) i].store(pack(s)); }
    void reset() { for (int i = 0; i < numSteps; ++i) set(i, { i, false, true, 0 }); }
    void move(int from, int to) {
        if (from == to) return;
        const Step moved = get(from);
        const int dir = to > from ? 1 : -1;
        for (int i = from; i != to; i += dir) set(i, get(i + dir));
        set(to, moved);
    }
    void generate(juce::Random& r) {
        std::array<int, numSteps> order { 0, 1, 2, 3, 4, 5, 6, 7 };
        for (int i = numSteps - 1; i > 0; --i) std::swap(order[(size_t) i], order[(size_t) r.nextInt(i + 1)]);
        for (int i = 0; i < numSteps; ++i)
            set(i, { order[(size_t) i], r.nextBool(), i == 0 || r.nextFloat() > 0.12f, 0 });
    }
    juce::String toString() const {
        juce::StringArray a;
        for (auto& s : steps) a.add(juce::String(s.load()));
        return a.joinIntoString(",");
    }
    void fromString(const juce::String& text) {
        auto a = juce::StringArray::fromTokens(text, ",", "");
        if (a.size() != numSteps) return;
        for (int i = 0; i < numSteps; ++i) {
            auto s = unpack(a[i].getIntValue());
            s.slice = juce::jlimit(0, 7, s.slice);
            s.semis = juce::jlimit(-12, 12, s.semis);
            set(i, s);
        }
    }
private:
    std::array<std::atomic<int>, numSteps> steps;
};
}
