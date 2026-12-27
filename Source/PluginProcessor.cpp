#include "PluginProcessor.h"
#include "PluginEditor.h"
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;

juce::AudioProcessorValueTreeState::ParameterLayout RevchopProcessor::layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    auto f = [&](const char* id, const char* n, float lo, float hi, float st, float def) {
        p.add(std::make_unique<APF>(juce::ParameterID { id, 1 }, n, juce::NormalisableRange<float>(lo, hi, st), def));
    };
    auto c = [&](const char* id, const char* n, juce::StringArray items, int def) {
        p.add(std::make_unique<APC>(juce::ParameterID { id, 1 }, n, items, def));
    };
    f("fade", "Fade (ms)", 0.5f, 100.0f, 0.1f, 5.0f);
    f("pitch", "Pitch (st)", -12, 12, 1, 0);
    f("mix", "Mix (%)", 0, 100, 1, 100);
    f("output", "Output (dB)", -24, 24, 0.1f, 0);
    f("bpm", "BPM", 40, 240, 0.1f, 120);
    c("length", "Chop length", { "1/4 Bar", "1/2 Bar", "1 Bar", "2 Bars", "4 Bars", "Transient" }, 2);
    c("revMode", "Reverse mode", { "Pattern", "All reversed", "Alternate", "Random" }, 0);
    c("pitchMode", "Pitch mode", { "Global", "Per chop" }, 0);
    c("stutter", "Stutter", { "1x", "2x", "3x", "4x", "8x" }, 0);
    c("speed", "Speed", { "Normal", "Half-time", "Double" }, 0);
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "os", 1 }, "2x oversampling", true));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return p;
}

RevchopProcessor::RevchopProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "params", layout()), presets(apvts, pattern) {
    presets.loadFactory(0);
    if (wrapperType == wrapperType_Standalone) loadDemo();
    startTimerHz(20);
}

bool RevchopProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == o;
}

void RevchopProcessor::prepareToPlay(double rate, int block) {
    sr = rate;
    const int n = juce::jmax(block, 16);
    work.setSize(2, n); dryDelayed.setSize(2, n); clean.setSize(2, n);
    capture.setSize(2, (int) (rate * 30));
    capState = 0;
    os = std::make_unique<juce::dsp::Oversampling<float>>(2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    os->initProcessing((size_t) n);
    const int latency = juce::roundToInt(os->getLatencyInSamples());
    juce::dsp::ProcessSpec spec { rate, (juce::uint32) n, 2 };
    for (auto* d : { &dryLine, &plainLine }) { d->prepare(spec); d->setDelay((float) latency); d->reset(); }
    setLatencySamples(latency);
    for (auto* s : { &mix, &gain, &bypassAmt, &osAmt }) s->reset(rate, 0.02);
    mix.setCurrentAndTargetValue(param("mix") / 100.0f);
    gain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(param("output")));
    bypassAmt.setCurrentAndTargetValue(param("bypass"));
    osAmt.setCurrentAndTargetValue(param("os"));
    decay = (float) std::exp(-1.0 / (0.002 * rate));
    latchedStep = -1; expectedPos = -1; internalPos = 0;
    last[0] = last[1] = offset[0] = offset[1] = 0;
}

rc::Settings RevchopProcessor::settings(double bpm) const {
    static constexpr double bars[] { 0.25, 0.5, 1, 2, 4, 1 };
    static constexpr int stutters[] { 1, 2, 3, 4, 8 };
    static constexpr double speeds[] { 1.0, 0.5, 2.0 };
    rc::Settings c;
    const int len = (int) param("length");
    c.fadeMs = param("fade");
    c.globalSemis = juce::roundToInt(param("pitch"));
    c.stutter = stutters[(int) param("stutter")];
    c.speed = speeds[(int) param("speed")];
    c.reverse = (rc::ReverseMode) (int) param("revMode");
    c.perChopPitch = param("pitchMode") > 0.5f;
    c.transient = len == 5;
    c.bpm = bpm;
    c.cycleSeconds = bars[len] * 4.0 * 60.0 / bpm;
    return c;
}

static float softClip(float x) {
    const float a = std::abs(x), knee = 0.89f, room = 0.109f;
    return a <= knee ? x : std::copysign(knee + room * std::tanh((a - knee) / room), x);
}

void RevchopProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), chans = juce::jmin(2, buffer.getNumChannels());
    if (chans == 0 || os == nullptr) return;

    // Transporte del DAW
    double bpm = param("bpm"), ppq = 0, qpb = 4;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature()) qpb = ts->numerator * 4.0 / ts->denominator;
            if (auto q = pos->getPpqPosition()) { ppq = *q; hostPlaying = pos->getIsPlaying(); }
        }
    currentBpm = bpm;
    beatsPerBar = qpb;
    auto now = settings(bpm);
    now.cycleSeconds *= qpb / 4.0;
    const double cycleLen = now.cycleSeconds * sr, stepLen = cycleLen / rc::numSteps;
    const bool playing = hostPlaying || internalPlay.load();
    double position = hostPlaying ? ppq * 60.0 / bpm * sr : internalPos;
    if (playing && (std::abs(position - expectedPos) > 4.0 || cycleLen != lastCycleLen)) { latchedStep = -1; jump = true; }
    if (! playing && expectedPos >= 0) jump = true;
    lastCycleLen = cycleLen;

    const juce::SpinLock::ScopedTryLockType lock(srcLock);
    const rc::Source* source = lock.isLocked() ? src.get() : nullptr;
    if (seenVersion != sourceVersion.load()) { seenVersion = sourceVersion.load(); jump = true; latchedStep = -1; }

    mix.setTargetValue(param("mix") / 100.0f);
    gain.setTargetValue(juce::Decibels::decibelsToGain(param("output")));
    bypassAmt.setTargetValue(param("bypass"));
    osAmt.setTargetValue(param("os"));

    // Los hosts pueden enviar bloques mayores que lo anunciado: se trocea.
    for (int start = 0; start < total; start += work.getNumSamples()) {
        const int n = juce::jmin(work.getNumSamples(), total - start);
        for (int i = 0; i < n; ++i, position += 1.0) {
            const float inL = buffer.getSample(0, start + i), inR = buffer.getSample(chans - 1, start + i);
            const auto cycle = (long long) std::floor(position / cycleLen);
            const double inCycle = position - (double) cycle * cycleLen;
            const int k = juce::jlimit(0, rc::numSteps - 1, (int) (inCycle / stepLen));

            int state = capState.load(std::memory_order_relaxed);
            if (state == 1 && (! hostPlaying || inCycle < 1.0 || (i == 0 && start == 0 && inCycle < total))) {
                capPos = 0; capLen = juce::jlimit(1, capture.getNumSamples(), (int) cycleLen); capState = state = 2;
            }
            if (state == 2) {
                capture.setSample(0, capPos, inL); capture.setSample(1, capPos, inR);
                if (++capPos >= capLen) capState = 3;
            }

            float w[2] { 0, 0 };
            if (source == nullptr) { if (lock.isLocked()) { w[0] = inL; w[1] = inR; } }
            else if (playing) {
                const long long id = cycle * rc::numSteps + k;
                if (id != latchedStep) { latchedStep = id; step = pattern.get(k); cfg = now; playStep = k; }
                rc::ChopEngine::render(*source, cfg, step, k, cycle, inCycle - k * stepLen, stepLen, sr, w[0], w[1]);
            }
            for (int ch = 0; ch < 2; ++ch) {
                if (jump) offset[ch] = last[ch] - w[ch];
                w[ch] += offset[ch];
                offset[ch] *= decay;
                last[ch] = w[ch];
            }
            jump = false;

            const float m = mix.getNextValue(), g = gain.getNextValue();
            const float in[2] { inL, inR };
            for (int ch = 0; ch < 2; ++ch) {
                const float v = (in[ch] + m * (w[ch] - in[ch])) * g;
                work.setSample(ch, i, v);
                plainLine.pushSample(ch, softClip(v));
                clean.setSample(ch, i, plainLine.popSample(ch));
                dryLine.pushSample(ch, in[ch]);
                dryDelayed.setSample(ch, i, dryLine.popSample(ch));
            }
        }
        // Limitador suave con sobremuestreo 2x
        auto block = juce::dsp::AudioBlock<float>(work).getSubBlock(0, (size_t) n);
        auto up = os->processSamplesUp(block);
        for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                up.getChannelPointer(ch)[i] = softClip(up.getChannelPointer(ch)[i]);
        os->processSamplesDown(block);

        for (int i = 0; i < n; ++i) {
            const float o = osAmt.getNextValue(), by = bypassAmt.getNextValue();
            float out[2];
            for (int ch = 0; ch < 2; ++ch) {
                const float c = clean.getSample(ch, i);
                const float processed = juce::jlimit(-1.0f, 1.0f, c + o * (work.getSample(ch, i) - c));
                out[ch] = processed + by * (dryDelayed.getSample(ch, i) - processed);
            }
            if (chans == 1) buffer.setSample(0, start + i, 0.5f * (out[0] + out[1]));
            else for (int ch = 0; ch < 2; ++ch) buffer.setSample(ch, start + i, out[ch]);
        }
    }
    if (playing) { expectedPos = position; internalPos = position; }
    else { expectedPos = -1; internalPos = 0; latchedStep = -1; playStep = -1; }
}

void RevchopProcessor::setSource(juce::AudioBuffer<float> audio, double rate, const juce::String& name) {
    if (audio.getNumSamples() < 64 || audio.getNumChannels() == 0 || rate <= 0) return;
    auto s = std::make_unique<rc::Source>();
    s->audio.setSize(2, audio.getNumSamples());
    for (int ch = 0; ch < 2; ++ch) s->audio.copyFrom(ch, 0, audio, juce::jmin(ch, audio.getNumChannels() - 1), 0, audio.getNumSamples());
    s->sampleRate = rate;
    s->name = name;
    rc::ChopEngine::findTransients(*s);
    { const juce::SpinLock::ScopedLockType l(srcLock); std::swap(src, s); }
    ++sourceVersion;   // la fuente anterior se libera aquí, fuera del hilo de audio
}

bool RevchopProcessor::loadFile(const juce::File& f) {
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(f));
    if (r == nullptr || r->lengthInSamples < 64) return false;
    const int n = (int) juce::jmin(r->lengthInSamples, (juce::int64) (r->sampleRate * 30));
    juce::AudioBuffer<float> b((int) juce::jmin(2u, r->numChannels), n);
    r->read(&b, 0, n, 0, true, true);
    setSource(std::move(b), r->sampleRate, f.getFileNameWithoutExtension());
    return true;
}

void RevchopProcessor::finishCapture() {
    juce::AudioBuffer<float> b(2, capLen);
    for (int ch = 0; ch < 2; ++ch) b.copyFrom(ch, 0, capture, ch, 0, capLen);
    capState = 0;
    setSource(std::move(b), sr, "Captura");
}

void RevchopProcessor::loadDemo() {
    const double rate = 44100;
    juce::AudioBuffer<float> b(2, (int) rate * 2);
    juce::Random r(7);
    const int step = b.getNumSamples() / 8;
    const float notes[] { 55, 55, 65.4f, 55, 82.4f, 55, 73.4f, 98 };
    for (int i = 0; i < b.getNumSamples(); ++i) {
        const int k = juce::jmin(7, i / step);
        const float t = (float) ((i - k * step) / rate), tau = juce::MathConstants<float>::twoPi;
        float v = 0.35f * std::sin(tau * notes[k] * 2 * t) * std::exp(-5 * t);
        if (k % 4 == 0) v += 0.6f * std::sin(tau * (45 * t + 3 * (1 - std::exp(-30 * t)))) * std::exp(-12 * t);
        if (k % 4 == 2) v += 0.35f * (r.nextFloat() * 2 - 1) * std::exp(-18 * t);
        v += 0.12f * (r.nextFloat() * 2 - 1) * std::exp(-60 * t);
        v *= juce::jmin(1.0f, t * 500);
        b.setSample(0, i, v); b.setSample(1, i, v);
    }
    setSource(std::move(b), rate, "Demo");
}

void RevchopProcessor::getStateInformation(juce::MemoryBlock& out) {
    auto t = presets.capture();
    t.setProperty("os", param("os"), nullptr);
    t.setProperty("bypass", param("bypass"), nullptr);
    if (src != nullptr) {   // el audio viaja dentro del proyecto del DAW (FLAC 24 bits)
        juce::MemoryBlock flac;
        std::unique_ptr<juce::OutputStream> os2 = std::make_unique<juce::MemoryOutputStream>(flac, false);
        if (auto* w = juce::FlacAudioFormat().createWriterFor(os2.get(), src->sampleRate, 2, 24, {}, 0)) {
            os2.release();
            std::unique_ptr<juce::AudioFormatWriter> writer(w);
            writer->writeFromAudioSampleBuffer(src->audio, 0, src->audio.getNumSamples());
        }
        t.setProperty("audio", flac.toBase64Encoding(), nullptr);
        t.setProperty("audioName", src->name, nullptr);
    }
    if (auto x = t.createXml()) copyXmlToBinary(*x, out);
}

void RevchopProcessor::setStateInformation(const void* data, int size) {
    auto x = getXmlFromBinary(data, size);
    if (x == nullptr) return;
    auto t = juce::ValueTree::fromXml(*x);
    presets.apply(t);
    for (auto* id : { "os", "bypass" }) if (t.hasProperty(id)) presets.setParam(id, (float) t[id]);
    juce::MemoryBlock flac;
    if (t.hasProperty("audio") && flac.fromBase64Encoding(t["audio"].toString())) {
        std::unique_ptr<juce::AudioFormatReader> r(juce::FlacAudioFormat().createReaderFor(new juce::MemoryInputStream(flac, false), true));
        if (r != nullptr && r->lengthInSamples > 0 && r->lengthInSamples < 10000000) {
            juce::AudioBuffer<float> b(2, (int) r->lengthInSamples);
            r->read(&b, 0, b.getNumSamples(), 0, true, true);
            setSource(std::move(b), r->sampleRate, t["audioName"].toString());
        }
    }
}

juce::AudioProcessorEditor* RevchopProcessor::createEditor() { return new RevchopEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RevchopProcessor(); }
