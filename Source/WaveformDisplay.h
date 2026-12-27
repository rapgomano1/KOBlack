#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
namespace rc {
const juce::Colour orange { 0xffe8762c }, amber { 0xfff5a742 }, ink { 0xffe9e6e2 }, dim { 0xff8a8581 }, panel { 0xff191716 };

// Rejilla: columna = paso; fila superior = adelante, inferior = invertido.
class WaveformDisplay : public juce::Component {
public:
    explicit WaveformDisplay(RevchopProcessor& pr) : p(pr) {}
    static juce::Rectangle<float> cell(int col, int row) { return { col * 78.0f, row == 0 ? 0.0f : 236.0f, 70.0f, 172.0f }; }
    void paint(juce::Graphics& g) override {
        const auto* s = p.source();
        const auto c = p.uiSettings();
        g.setFont(14.0f);
        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < numSteps; ++col) {
                const auto st = p.pattern.get(col);
                const bool reversed = ReverseEngine::resolve(c.reverse, st.reversed, col, 0);
                const bool selected = st.active && reversed == (row == 1), playing = p.playStep.load() == col;
                const auto r = cell(col, row);
                g.setColour(selected ? juce::Colour(0xff2a2220) : panel);
                g.fillRoundedRectangle(r, 6);
                g.setColour(selected && playing ? amber : juce::Colour(selected ? 0xff5a4a40 : 0xff34302e));
                g.drawRoundedRectangle(r.reduced(0.5f), 6, selected && playing ? 2.5f : 1.0f);
                g.setColour(selected ? ink : dim);
                g.drawText(juce::String(col + 1), r.withHeight(32), juce::Justification::centred);
                if (p.apvts.getRawParameterValue("pitchMode")->load() > 0.5f && st.semis != 0) {
                    g.setColour(amber);
                    g.drawText((st.semis > 0 ? "+" : "") + juce::String(st.semis) + " st", r.withTrimmedTop(148), juce::Justification::centred);
                }
                if (s == nullptr) continue;
                const auto [a, b] = ChopEngine::bounds(*s, st.slice, c);
                const int w = 58, len = b - a;
                g.setColour((row == 0 ? juce::Colour(0xffb4b0ad) : orange).withAlpha(selected ? 1.0f : 0.3f));
                juce::Path path;
                std::array<float, w> peak {};
                for (int x = 0; x < w; ++x) {
                    const int i = row == 0 ? x : w - 1 - x;
                    const int from = a + (int) ((long long) len * i / w), n = juce::jmax(1, len / w);
                    peak[(size_t) x] = juce::jmin(1.0f, s->audio.getMagnitude(0, from, juce::jmin(n, s->audio.getNumSamples() - from))) * 58.0f + 1.0f;
                }
                const float mid = r.getCentreY() + 8;
                path.startNewSubPath(r.getX() + 6, mid);
                for (int x = 0; x < w; ++x) path.lineTo(r.getX() + 6 + x, mid - peak[(size_t) x]);
                for (int x = w - 1; x >= 0; --x) path.lineTo(r.getX() + 6 + x, mid + peak[(size_t) x]);
                path.closeSubPath();
                g.fillPath(path);
            }
        if (s == nullptr) {
            g.setColour(ink);
            g.drawText("Arrastra un audio aqu" + juce::String::fromUTF8("í o pulsa New source"), getLocalBounds(), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        from = column(e.position.x);
        if (e.mods.isPopupMenu() && from >= 0) menu(from);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        const int to = column(e.position.x);
        if (from < 0 || e.mods.isPopupMenu()) return;
        if (e.getDistanceFromDragStart() > 12) p.pattern.move(from, juce::jlimit(0, 7, (int) (e.position.x / 78.0f)));
        else if (to >= 0) {
            const int row = e.position.y < 205 ? 0 : 1;
            auto st = p.pattern.get(to);
            if (st.active && st.reversed == (row == 1)) st.active = false;   // segundo clic: silenciar
            else { st.active = true; st.reversed = row == 1; }
            p.pattern.set(to, st);
        }
        from = -1;
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        const int col = column(e.position.x);
        if (col < 0 || w.deltaY == 0) return;
        auto st = p.pattern.get(col);
        st.semis = juce::jlimit(-12, 12, st.semis + (w.deltaY > 0 ? 1 : -1));
        p.pattern.set(col, st);
        p.presets.setParam("pitchMode", 1);
        repaint();
    }
private:
    static int column(float x) { const int c = (int) (x / 78.0f); return x >= 0 && c < numSteps ? c : -1; }
    void menu(int col) {
        juce::PopupMenu m, pitch;
        const auto st = p.pattern.get(col);
        for (int s = 12; s >= -12; --s) pitch.addItem(100 + s, juce::String(s) + " st", true, s == st.semis);
        m.addItem(1, "Activo", true, st.active);
        m.addItem(2, "Invertido", true, st.reversed);
        m.addSubMenu("Pitch del chop", pitch);
        juce::Component::SafePointer<WaveformDisplay> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, col](int r) {
            if (self == nullptr || r == 0) return;
            auto s = self->p.pattern.get(col);
            if (r == 1) s.active = ! s.active;
            else if (r == 2) s.reversed = ! s.reversed;
            else { s.semis = r - 100; self->p.presets.setParam("pitchMode", 1); }
            self->p.pattern.set(col, s);
            self->repaint();
        });
    }
    RevchopProcessor& p;
    int from = -1;
};
}
