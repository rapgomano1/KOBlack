#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PatternEngine.h"
namespace rc {
// Presets, favoritos e historial de deshacer/rehacer. Solo hilo de mensajes.
class PresetManager {
public:
    PresetManager(juce::AudioProcessorValueTreeState& s, PatternEngine& p) : apvts(s), pattern(p) {}
    static juce::StringArray factoryNames() {
        return { "Reverse Every Other", "Random Chop", "Glitch Pattern", "Stutter", "Half-Time", "Reverse Chaos", "Rhythmic Slices" };
    }
    void loadFactory(int i) {
        i = (i + 7) % 7;
        for (auto* id : { "fade", "pitch", "length", "revMode", "pitchMode", "stutter", "speed" }) {
            auto* p = apvts.getParameter(id);
            p->setValueNotifyingHost(p->getDefaultValue());
        }
        pattern.reset();
        auto edit = [this](int k, auto fn) { auto s = pattern.get(k); fn(s); pattern.set(k, s); };
        juce::Random r(1234 + i);
        switch (i) {
            case 0: for (int k = 1; k < 8; k += 2) edit(k, [](Step& s) { s.reversed = true; }); break;
            case 1: pattern.generate(r); break;
            case 2: pattern.generate(r); setParam("stutter", 2); setParam("pitchMode", 1);
                    edit(2, [](Step& s) { s.semis = 7; }); edit(5, [](Step& s) { s.semis = -12; }); break;
            case 3: setParam("stutter", 3); for (int k = 0; k < 8; ++k) edit(k, [k](Step& s) { s.slice = k / 2 * 2; }); break;
            case 4: setParam("speed", 1); setParam("fade", 12); break;
            case 5: pattern.generate(r); setParam("revMode", 3); break;
            default: for (int k = 0; k < 8; ++k) edit(k, [k](Step& s) { s.active = (k != 2 && k != 5); s.slice = k % 4; }); break;
        }
        current = i;
        name = factoryNames()[i];
    }
    void setParam(const char* id, float value) {
        auto* p = apvts.getParameter(id);
        p->setValueNotifyingHost(p->convertTo0to1(value));
    }
    juce::ValueTree capture() const {
        juce::ValueTree t("REVCHOP");
        t.setProperty("pattern", pattern.toString(), nullptr);
        t.setProperty("preset", name, nullptr);
        for (auto* id : ids) t.setProperty(id, apvts.getRawParameterValue(id)->load(), nullptr);
        return t;
    }
    void apply(const juce::ValueTree& t) {
        if (! t.hasType("REVCHOP")) return;
        pattern.fromString(t["pattern"].toString());
        name = t.getProperty("preset", name).toString();
        for (auto* id : ids) if (t.hasProperty(id)) setParam(id, (float) t[id]);
    }
    bool save(const juce::File& f) { name = f.getFileNameWithoutExtension(); return capture().createXml()->writeTo(f); }
    bool load(const juce::File& f) {
        auto x = juce::parseXML(f);
        if (x == nullptr || ! x->hasTagName("REVCHOP")) return false;
        apply(juce::ValueTree::fromXml(*x));
        return true;
    }
    // Llamar periódicamente cuando no haya un gesto del ratón en curso.
    void track() {
        auto now = capture();
        if (history.isEmpty()) { history.add(now); pos = 0; return; }
        if (now.isEquivalentTo(history[pos])) return;
        history.removeRange(pos + 1, history.size());
        history.add(now);
        if (history.size() > 100) history.remove(0);
        pos = history.size() - 1;
    }
    void undo() { track(); if (pos > 0) apply(history[--pos]); }
    void redo() { if (pos + 1 < history.size()) apply(history[++pos]); }

    static juce::File settingsDir() {
        auto d = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("REVCHOP");
        d.createDirectory();
        return d;
    }
    bool isFavourite() const { return favourites().contains(name); }
    void toggleFavourite() {
        auto f = favourites();
        if (f.contains(name)) f.removeString(name); else f.add(name);
        settingsDir().getChildFile("favourites.txt").replaceWithText(f.joinIntoString("\n"));
    }
    juce::String name { "Reverse Every Other" };
    int current = 0;
private:
    static juce::StringArray favourites() {
        juce::StringArray a;
        a.addLines(settingsDir().getChildFile("favourites.txt").loadFileAsString());
        return a;
    }
    static constexpr const char* ids[] { "fade", "pitch", "mix", "output", "bpm", "length", "revMode", "pitchMode", "stutter", "speed" };
    juce::AudioProcessorValueTreeState& apvts;
    PatternEngine& pattern;
    juce::Array<juce::ValueTree> history;
    int pos = 0;
};
}
