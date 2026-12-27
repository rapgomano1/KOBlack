#include "PluginEditor.h"
using namespace rc;
static constexpr int W = 1200, H = 780;

RevLook::RevLook() {
    setColour(juce::TextButton::textColourOffId, ink);
    setColour(juce::TextButton::textColourOnId, juce::Colour(0xff140c07));
    setColour(juce::ComboBox::backgroundColourId, panel);
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff3a3431));
    setColour(juce::ComboBox::textColourId, ink);
    setColour(juce::PopupMenu::backgroundColourId, panel);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, orange);
    setColour(juce::Slider::textBoxTextColourId, ink);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff3a3431));
}
void RevLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) {
    const auto area = juce::Rectangle<int>(x, y, w, h).toFloat();
    const float r = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f - 4, cx = area.getCentreX(), cy = area.getCentreY();
    const float a = a0 + pos * (a1 - a0);
    juce::Path arc;
    arc.addCentredArc(cx, cy, r, r, 0, a0, a, true);
    g.setColour(orange.withAlpha(0.22f)); g.strokePath(arc, juce::PathStrokeType(9));
    g.setColour(orange);                  g.strokePath(arc, juce::PathStrokeType(3));
    g.setColour(juce::Colours::black);    g.fillEllipse(cx - r + 6, cy - r + 6, (r - 6) * 2, (r - 6) * 2);
    const float in = r - 16;
    g.setGradientFill({ juce::Colour(0xff4a4d4e), cx - in, cy - in, juce::Colour(0xff17191a), cx + in, cy + in, false });
    g.fillEllipse(cx - in, cy - in, in * 2, in * 2);
    g.setColour(ink);
    g.drawLine({ { cx + std::sin(a) * in * 0.55f, cy - std::cos(a) * in * 0.55f }, { cx + std::sin(a) * in * 0.9f, cy - std::cos(a) * in * 0.9f } }, 3);
}
void RevLook::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) {
    const float cy = y + h * 0.5f;
    g.setColour(juce::Colour(0xff2b2826)); g.fillRoundedRectangle((float) x, cy - 3, (float) w, 6, 3);
    g.setColour(orange);                   g.fillRoundedRectangle((float) x, cy - 3, pos - x, 6, 3);
    g.setColour(ink);                      g.fillEllipse(pos - 10, cy - 10, 20, 20);
}
void RevLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool) {
    const auto r = b.getLocalBounds().toFloat().reduced(1);
    g.setColour(b.getToggleState() ? orange : (over ? juce::Colour(0xff2a2624) : panel));
    g.fillRoundedRectangle(r, 7);
    g.setColour(b.getToggleState() || b.getName() == "GENERATE" ? orange : juce::Colour(0xff38332f));
    g.drawRoundedRectangle(r, 7, 1);
    if (b.hasKeyboardFocus(false)) { g.setColour(amber); g.drawRoundedRectangle(r.reduced(3), 5, 1); }
}

static void waveIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool arrow) {
    const float h[] { 0.35f, 0.65f, 1.0f, 0.45f, 0.8f, 0.55f };
    const float bw = r.getWidth() / 9.0f;
    g.setColour(c);
    for (int i = 0; i < 6; ++i) g.fillRoundedRectangle(r.getX() + i * bw, r.getCentreY() - h[i] * r.getHeight() * 0.5f, bw * 0.55f, h[i] * r.getHeight(), 2);
    if (arrow) {
        juce::Path p;
        p.addTriangle(r.getX() + 6 * bw, r.getCentreY(), r.getRight(), r.getCentreY() - r.getHeight() * 0.35f, r.getRight(), r.getCentreY() + r.getHeight() * 0.35f);
        g.fillPath(p);
    }
}
void DragTile::paintButton(juce::Graphics& g, bool over, bool) {
    const auto r = getLocalBounds().toFloat().reduced(1);
    g.setColour(over ? juce::Colour(0xff2a2220) : panel); g.fillRoundedRectangle(r, 6);
    g.setColour(whole ? orange : juce::Colour(0xff4a3a30)); g.drawRoundedRectangle(r, 6, 1.5f);
    waveIcon(g, r.reduced(30, 16), whole ? orange : dim, whole);
}
void DragTile::mouseDrag(const juce::MouseEvent& e) {
    if (dragging || e.getDistanceFromDragStart() < 8 || ! files) return;
    const auto f = files();
    if (f.isEmpty()) return;
    dragging = true;
    juce::Component::SafePointer<DragTile> self(this);
    juce::DragAndDropContainer::performExternalDragDropOfFiles(f, false, this, [self] { if (self) self->dragging = false; });
}

juce::StringArray Canvas::exportFiles(bool whole, juce::File dir) {
    juce::StringArray out;
    const auto* s = p.source();
    if (s == nullptr) return out;
    const auto c = p.uiSettings();
    const double rate = p.getSampleRate() > 0 ? p.getSampleRate() : s->sampleRate;
    const auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S") + "_" + juce::String(juce::Time::getMillisecondCounter() % 1000);
    auto write = [&](const juce::String& n, const juce::AudioBuffer<float>& b) {
        const auto f = dir.getChildFile("REVCHOP_" + stamp + n + ".wav");
        if (ExportManager::writeWav(f, b, rate)) out.add(f.getFullPathName());
    };
    if (whole) write("_pattern", ExportManager::renderPattern(*s, c, p.pattern, rate));
    else for (int i = 0; i < numSteps; ++i)
        if (p.pattern.get(i).active) write("_chop" + juce::String(i + 1), ExportManager::renderStep(*s, c, p.pattern.get(i), i, rate));
    return out;
}

Canvas::Canvas(RevchopProcessor& pr) : p(pr) {
    setLookAndFeel(&look);
    auto& a = p.apvts;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &grid, &fade, &pitch, &mix, &output, &bpm, &revMode, &pitchMode, &stutter, &speed,
             &chopsTab, &fxTab, &play, &presetList, &prev, &next, &heart, &presetName, &generate, &undo, &redo, &gear, &os, &bypass, &newSource, &dragPattern, &dragChops })
        addAndMakeVisible(c);
    auto slider = [&](juce::Slider& s, const char* id, bool rotary, const char* title) {
        s.setTitle(title);
        s.setSliderStyle(rotary ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        sa.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(a, id, s));
        s.onValueChange = [this] { repaint(); };
    };
    slider(fade, "fade", true, "Fade"); slider(mix, "mix", true, "Mix"); slider(pitch, "pitch", false, "Pitch");
    slider(output, "output", false, "Output"); slider(bpm, "bpm", false, "BPM");
    for (auto [box, id] : std::initializer_list<std::pair<juce::ComboBox*, const char*>> { { &revMode, "revMode" }, { &pitchMode, "pitchMode" }, { &stutter, "stutter" }, { &speed, "speed" } }) {
        box->addItemList(static_cast<juce::AudioParameterChoice*>(a.getParameter(id))->choices, 1);
        ca.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(a, id, *box));
    }
    for (auto [b, id] : std::initializer_list<std::pair<juce::TextButton*, const char*>> { { &os, "os" }, { &bypass, "bypass" } }) {
        b->setClickingTogglesState(true);
        ba.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(a, id, *b));
    }
    static const char* names[] { "1/4 Bar", "1/2 Bar", "1 Bar", "2 Bars", "4 Bars", "Transient" };
    for (int i = 0; i < 6; ++i) {
        lengths[i].setButtonText(names[i]);
        lengths[i].onClick = [this, i] { p.presets.setParam("length", (float) i); timerCallback(); };
        addAndMakeVisible(lengths[i]);
    }
    generate.setName("GENERATE");
    chopsTab.onClick = [this] { showTab(false); };
    fxTab.onClick = [this] { showTab(true); };
    play.onClick = [this] { p.internalPlay = ! p.internalPlay.load(); timerCallback(); };
    prev.onClick = [this] { p.presets.loadFactory(p.presets.current - 1); timerCallback(); };
    next.onClick = [this] { p.presets.loadFactory(p.presets.current + 1); timerCallback(); };
    heart.onClick = [this] { p.presets.toggleFavourite(); timerCallback(); };
    presetList.onClick = presetName.onClick = [this] { presetMenu(); };
    generate.onClick = [this] { p.pattern.generate(juce::Random::getSystemRandom()); repaint(); };
    undo.onClick = [this] { p.presets.undo(); repaint(); };
    redo.onClick = [this] { p.presets.redo(); repaint(); };
    gear.onClick = [this] { settingsMenu(); };
    newSource.onClick = [this] { sourceMenu(); };
    const auto dir = juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("REVCHOP Exports");
    for (auto* t : { &dragPattern, &dragChops }) {
        t->files = [this, t, dir] { return exportFiles(t->whole, dir); };
        t->onClick = [this, t, dir] {
            if (t->dragging) return;
            const auto f = exportFiles(t->whole, dir);
            if (! f.isEmpty()) juce::File(f[0]).revealToUser();
        };
    }
    dragPattern.setTooltip("Patron completo (WAV)");
    showTab(false);
    setSize(W, H);
    startTimerHz(30);
}
void Canvas::showTab(bool fx) {
    fxVisible = fx;
    grid.setVisible(! fx);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &revMode, &pitchMode, &stutter, &speed, &bpm }) c->setVisible(fx);
    chopsTab.setToggleState(! fx, juce::dontSendNotification);
    fxTab.setToggleState(fx, juce::dontSendNotification);
    repaint();
}
void Canvas::timerCallback() {
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) p.presets.track();
    presetName.setButtonText(p.presets.name);
    heart.setButtonText(juce::String::fromUTF8(p.presets.isFavourite() ? "♥" : "♡"));
    const int len = (int) p.apvts.getRawParameterValue("length")->load();
    for (int i = 0; i < 6; ++i) lengths[i].setToggleState(i == len, juce::dontSendNotification);
    play.setToggleState(p.internalPlay, juce::dontSendNotification);
    play.setButtonText(p.internalPlay ? "STOP" : "PLAY");
    newSource.setButtonText(p.capturing() ? "GRABANDO..." : "NEW SOURCE");
    repaint();
}
void Canvas::resized() {
    presetList.setBounds(420, 28, 48, 44); presetName.setBounds(468, 28, 180, 44); heart.setBounds(648, 28, 34, 44);
    prev.setBounds(684, 28, 32, 44); next.setBounds(718, 28, 32, 44);
    generate.setBounds(766, 28, 116, 44); undo.setBounds(896, 28, 36, 44); redo.setBounds(934, 28, 36, 44);
    gear.setBounds(984, 28, 44, 44); os.setBounds(1038, 32, 68, 36); bypass.setBounds(1112, 32, 68, 36);
    chopsTab.setBounds(40, 126, 112, 40); fxTab.setBounds(154, 126, 90, 40); play.setBounds(40, 178, 112, 34);
    for (int i = 0; i < 6; ++i) lengths[i].setBounds(360 + i * 82, 134, 80, 38);
    grid.setBounds(292, 214, 616, 408);
    revMode.setBounds(520, 240, 260, 36); pitchMode.setBounds(520, 300, 260, 36); stutter.setBounds(520, 360, 260, 36);
    speed.setBounds(520, 420, 260, 36); bpm.setBounds(520, 480, 260, 36);
    fade.setBounds(62, 270, 156, 156); mix.setBounds(532, 612, 136, 136);
    pitch.setBounds(60, 696, 340, 30); output.setBounds(800, 696, 340, 30);
    dragPattern.setBounds(1032, 270, 130, 80); dragChops.setBounds(1032, 358, 130, 80);
    newSource.setBounds(1030, 524, 134, 34);
}
void Canvas::paint(juce::Graphics& g) {
    if (background.isNull()) {   // fondo marmolado y anillos, generado una vez
        background = juce::Image(juce::Image::RGB, W, H, true);
        juce::Graphics b(background);
        b.fillAll(juce::Colour(0xff100e0d));
        juce::Random r(42);
        for (int v = 0; v < 26; ++v) {
            juce::Path vein;
            float x = r.nextFloat() * W, y = 100 + r.nextFloat() * 540;
            vein.startNewSubPath(x, y);
            for (int i = 0; i < 24; ++i) vein.lineTo(x += r.nextFloat() * 22 - 6, y += r.nextFloat() * 24 - 12);
            b.setColour(juce::Colours::white.withAlpha(0.02f + r.nextFloat() * 0.035f));
            b.strokePath(vein, juce::PathStrokeType(0.6f + r.nextFloat()));
        }
        b.setColour(juce::Colour(0xff141110)); b.fillEllipse(240, 10, 720, 720);
        for (int i = 0; i < 4; ++i) {
            b.setColour(orange.withAlpha(0.28f - i * 0.055f));
            b.drawEllipse(240 + i * 18.0f, 10 + i * 18.0f, 720 - i * 36.0f, 720 - i * 36.0f, 1.2f);
        }
        for (float x : { 240.0f, 960.0f }) {
            b.setGradientFill({ orange.withAlpha(0.6f), x, 370, orange.withAlpha(0.0f), x + 45, 370, true });
            b.fillEllipse(x - 45, 300, 90, 140);
        }
        b.setColour(juce::Colour(0xff0c0a0a)); b.fillRect(0, 0, W, 104); b.fillRect(0, 644, W, H - 644);
        b.setColour(juce::Colour(0xff332e2b)); b.drawHorizontalLine(104, 0, W); b.drawHorizontalLine(644, 0, W);
    }
    g.drawImageAt(background, 0, 0);
    auto text = [&](const juce::String& s, int x, int y, int w, juce::Colour c, float size, bool bold = false) {
        g.setColour(c);
        g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
        g.drawText(s, x, y, w, 24, juce::Justification::centred);
    };
    waveIcon(g, { 24, 26, 84, 50 }, orange, true);
    g.setFont(juce::Font(juce::FontOptions(46.0f, juce::Font::bold)));
    g.setColour(ink);    g.drawText("REV", 120, 24, 100, 54, juce::Justification::centredLeft);
    g.setColour(orange); g.drawText("CHOP", 204, 24, 170, 54, juce::Justification::centredLeft);
    text("CHOP MODE / LENGTH", 360, 107, 492, dim, 15);
    if (! fxVisible) {
        text("FORWARD", 500, 184, 200, dim, 14, true);
        text("REVERSED", 500, 394, 200, orange, 14, true);
        text(juce::String::fromUTF8("Arriba adelante · abajo al revés · arrastra para mover"), 292, 424, 616, dim, 13);
    } else {
        const char* labels[] { "Reverse global", "Modo de pitch", "Stutter", "Velocidad", "BPM (sin DAW)" };
        for (int i = 0; i < 5; ++i) text(labels[i], 370, 246 + i * 60, 140, ink, 15);
        text(juce::String(bpm.getValue(), 1), 785, 486, 60, orange, 15);
    }
    text("FADE", 62, 432, 156, ink, 18, true);
    text(juce::String(fade.getValue(), 1) + " ms", 62, 458, 156, ink, 15);
    text("DRAG TO EXPORT", 1020, 444, 154, ink, 14, true);
    if (auto* s = p.source()) text(s->name, 1020, 564, 154, dim, 13);
    text("PITCH", 56, 666, 70, ink, 17, true);
    text((pitch.getValue() > 0 ? "+" : "") + juce::String((int) pitch.getValue()) + " st", 330, 666, 80, ink, 15);
    text("OUTPUT", 800, 666, 80, ink, 17, true);
    text(juce::String(output.getValue(), 1) + " dB", 1060, 666, 90, ink, 15);
    const char* pt[] { "-12", "-6", "0", "+6", "+12 st" };
    const char* ot[] { "-24", "-12", "0", "+12", "+24 dB" };
    for (int i = 0; i < 5; ++i) { text(pt[i], 40 + i * 80, 730, 60, dim, 12); text(ot[i], 780 + i * 80, 730, 60, dim, 12); }
    text("DRY", 460, 668, 60, dim, 15);
    text("WET", 682, 668, 60, orange, 15, true);
    text("MIX " + juce::String((int) mix.getValue()) + "%", 532, 750, 136, ink, 15, true);
}
void Canvas::chooseSource() {
    chooser = std::make_unique<juce::FileChooser>("Cargar audio", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& c) { if (c.getResult().existsAsFile()) p.loadFile(c.getResult()); });
}
void Canvas::sourceMenu() {
    juce::PopupMenu m;
    m.addItem("Cargar archivo...", [this] { chooseSource(); });
    m.addItem("Capturar la entrada (un bucle)", [this] { p.startCapture(); });
    m.addItem("Usar loop de demostracion", [this] { p.loadDemo(); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&newSource));
}
void Canvas::settingsMenu() {
    juce::PopupMenu m;
    auto save = [this](bool whole) {
        chooser = std::make_unique<juce::FileChooser>("Carpeta de destino", juce::File::getSpecialLocation(juce::File::userMusicDirectory));
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                             [this, whole](const juce::FileChooser& c) { if (c.getResult().isDirectory()) exportFiles(whole, c.getResult()); });
    };
    m.addItem("Exportar patron WAV...", [save] { save(true); });
    m.addItem("Exportar chops WAV...", [save] { save(false); });
    m.addItem("Restablecer patron", [this] { p.pattern.reset(); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&gear));
}
void Canvas::presetMenu() {
    juce::PopupMenu m;
    const auto names = PresetManager::factoryNames();
    for (int i = 0; i < names.size(); ++i) m.addItem(names[i], [this, i] { p.presets.loadFactory(i); });
    m.addSeparator();
    auto dir = PresetManager::settingsDir();
    m.addItem("Guardar preset...", [this, dir] {
        chooser = std::make_unique<juce::FileChooser>("Guardar preset", dir, "*.revchop");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this](const juce::FileChooser& c) { if (c.getResult() != juce::File()) p.presets.save(c.getResult().withFileExtension("revchop")); });
    });
    for (auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.revchop"))
        m.addItem(f.getFileNameWithoutExtension(), [this, f] { p.presets.load(f); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetName));
}

RevchopEditor::RevchopEditor(RevchopProcessor& pr) : AudioProcessorEditor(pr), canvas(pr) {
    addAndMakeVisible(canvas);
    setResizable(true, true);
    setResizeLimits(W / 2, H / 2, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio((double) W / H);
    setSize(W, H);
}
void RevchopEditor::resized() { canvas.setTransform(juce::AffineTransform::scale((float) getWidth() / W)); }
