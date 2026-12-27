#include "../Source/PluginEditor.h"
#include <cstdio>
#include <cstdlib>
#include <new>
static std::atomic<bool> counting { false };
static std::atomic<int> allocs { 0 };
void* operator new(std::size_t n) { if (counting) ++allocs; if (auto* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

static int failures = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "OK  " : "FAIL", what); failures += ! ok; }

struct Run { juce::AudioBuffer<float> out; float peak = 0, jump = 0; bool finite = true; };
static float prevSample = 0;
static Run run(RevchopProcessor& p, int total, float amp, int block = 256) {
    Run r; r.out.setSize(2, total);
    juce::MidiBuffer midi;
    float& prev = prevSample;
    for (int s = 0; s < total; s += block) {
        const int n = juce::jmin(block, total - s);
        juce::AudioBuffer<float> b(2, n);
        for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) b.setSample(c, i, amp * std::sin(0.02f * (float) (s + i)));
        counting = true; p.processBlock(b, midi); counting = false;
        for (int c = 0; c < 2; ++c) r.out.copyFrom(c, s, b, c, 0, n);
        for (int i = 0; i < n; ++i) {
            const float v = b.getSample(0, i);
            r.finite = r.finite && std::isfinite(v);
            r.peak = juce::jmax(r.peak, std::abs(v));
            r.jump = juce::jmax(r.jump, std::abs(v - prev)); prev = v;
        }
    }
    return r;
}
static juce::AudioBuffer<float> sine(double freq, float amp = 0.5f) {
    juce::AudioBuffer<float> b(2, 96000);
    for (int i = 0; i < 96000; ++i) for (int c = 0; c < 2; ++c) b.setSample(c, i, amp * (float) std::sin(juce::MathConstants<double>::twoPi * freq * i / 48000));
    return b;
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    RevchopProcessor p;
    p.prepareToPlay(48000, 256);
    p.setSource(sine(220), 48000, "sine");
    p.internalPlay = true;

    auto r = run(p, 192000, 0);
    check(r.finite && r.peak > 0.3f && r.peak <= 1.0f, "reproduce el patron");
    check(r.jump < 0.05f, "sin clics en los cortes");
    check(allocs == 0, "sin reservas de memoria en processBlock");

    for (int i = 0; i < rc::PresetManager::factoryNames().size(); ++i) {
        p.presets.loadFactory(i);
        r = run(p, 96000, 0, 1000);
        check(r.finite && r.peak > 0.1f && r.peak <= 1.0f && r.jump < 0.2f, rc::PresetManager::factoryNames()[i].toRawUTF8());
    }
    p.presets.loadFactory(0);

    // Ediciones en plena reproduccion
    float worst = 0;
    juce::Random rnd(3);
    for (int i = 0; i < 100; ++i) {
        p.pattern.generate(rnd);
        p.presets.setParam("length", (float) rnd.nextInt(6));
        worst = juce::jmax(worst, run(p, 1024, 0).jump);
    }
    std::printf("      salto maximo al editar: %.3f\n", worst);
    check(worst < 0.2f, "sin clics al editar mientras suena");

    p.presets.loadFactory(0);
    p.presets.setParam("mix", 0); p.presets.setParam("os", 0);
    p.prepareToPlay(48000, 256);
    r = run(p, 4096, 0.5f);
    const int lat = p.getLatencySamples();
    float err = 0;
    for (int i = lat; i < 4096; ++i) err = juce::jmax(err, std::abs(r.out.getSample(0, i) - 0.5f * std::sin(0.02f * (float) (i - lat))));
    check(err < 1.0e-4f, "mix 0 % = original (latencia compensada)");

    p.presets.setParam("mix", 100); p.presets.setParam("output", 24); p.presets.setParam("os", 1);
    p.prepareToPlay(48000, 256);
    check(run(p, 96000, 0).peak <= 1.0f, "+24 dB no supera 0 dBFS");
    p.presets.setParam("output", 0);

    // Inversion exacta y pitch
    juce::AudioBuffer<float> ramp(2, 96000);
    for (int i = 0; i < 96000; ++i) for (int c = 0; c < 2; ++c) ramp.setSample(c, i, (float) i / 96000.0f);
    p.setSource(ramp, 48000, "ramp");
    auto c = p.settings(120);
    rc::Step fwd { 0, false, true, 0 }, rev { 0, true, true, 0 };
    auto f = rc::ExportManager::renderStep(*p.source(), c, fwd, 0, 48000);
    auto b = rc::ExportManager::renderStep(*p.source(), c, rev, 0, 48000);
    const int n = f.getNumSamples();
    err = 0;
    for (int i = 0; i < n; ++i) err = juce::jmax(err, std::abs(f.getSample(0, i) - b.getSample(0, n - 1 - i)));
    check(n == 12000 && err < 1.0e-5f, "reverse exacto");

    p.setSource(sine(200), 48000, "sine");
    c.globalSemis = 12;
    auto up = rc::ExportManager::renderStep(*p.source(), c, fwd, 0, 48000);
    int cross = 0;
    for (int i = 1001; i < 11000; ++i) cross += up.getSample(0, i - 1) < 0 && up.getSample(0, i) >= 0;
    const double hz = cross * 48000.0 / 10000.0;
    std::printf("      pitch +12 st sobre 200 Hz: %.0f Hz\n", hz);
    check(hz > 370 && hz < 430, "pitch +1 octava sin cambiar duracion");

    const auto wav = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("revchop_test.wav");
    auto full = rc::ExportManager::renderPattern(*p.source(), p.settings(120), p.pattern, 48000);
    check(rc::ExportManager::writeWav(wav, full, 48000) && wav.getSize() > 96000 * 6 && full.getNumSamples() == 96000, "exportacion WAV 24 bits");

    p.pattern.move(0, 7);
    p.presets.setParam("pitch", 5);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    RevchopProcessor q;
    q.setStateInformation(state.getData(), (int) state.getSize());
    check(q.pattern.toString() == p.pattern.toString() && q.apvts.getRawParameterValue("pitch")->load() == 5.0f
          && q.source() != nullptr && q.source()->audio.getNumSamples() == 96000, "estado del proyecto (parametros, patron y audio)");

    p.presets.track(); const auto before = p.pattern.toString();
    p.pattern.generate(rnd); p.presets.track(); p.presets.undo();
    check(p.pattern.toString() == before, "deshacer");

    p.startCapture(); p.presets.setParam("length", 2);
    run(p, 100000, 0.4f); p.finishCapture();
    check(p.source()->name == "Captura" && p.source()->audio.getNumSamples() == 96000, "captura de la entrada");

    if (argc > 1) {
        p.loadDemo(); p.presets.loadFactory(0);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        auto& canvas = static_cast<RevchopEditor*>(ed.get())->canvas;
        for (bool fx : { false, true }) {
            canvas.showTab(fx); canvas.timerCallback();
            juce::File out(juce::String(argv[1]) + (fx ? "_fx.png" : "_chops.png"));
            out.deleteFile();
            juce::FileOutputStream os(out);
            juce::PNGImageFormat().writeImageToStream(ed->createComponentSnapshot(ed->getLocalBounds()), os);
        }
    }
    std::printf("%d fallos\n", failures);
    return failures;
}
