#pragma once
#include "PluginProcessor.h"
#include "ExportManager.h"
#include "WaveformDisplay.h"

struct RevLook : juce::LookAndFeel_V4 {
    RevLook();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

// Botón que además permite arrastrar los WAV exportados al DAW.
struct DragTile : juce::Button {
    DragTile(bool big) : juce::Button(big ? "pattern" : "chops"), whole(big) {}
    void paintButton(juce::Graphics&, bool, bool) override;
    void mouseDrag(const juce::MouseEvent&) override;
    std::function<juce::StringArray()> files;
    bool whole, dragging = false;
};

struct Canvas : juce::Component, private juce::Timer {
    explicit Canvas(RevchopProcessor&);
    ~Canvas() override { stopTimer(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    juce::StringArray exportFiles(bool whole, juce::File dir);
    void chooseSource();
    void sourceMenu();
    void settingsMenu();
    void presetMenu();
    void showTab(bool fx);

    RevchopProcessor& p;
    RevLook look;
    rc::WaveformDisplay grid { p };
    juce::Image background;
    juce::Slider fade, pitch, mix, output, bpm;
    juce::ComboBox revMode, pitchMode, stutter, speed;
    juce::TextButton chopsTab { "CHOPS" }, fxTab { "FX" }, play { "PLAY" }, presetList { "v" }, prev { "<" }, next { ">" },
        heart { juce::String::fromUTF8("♡") }, presetName, generate { "GENERATE" }, undo { juce::String::fromUTF8("↶") },
        redo { juce::String::fromUTF8("↷") }, gear { juce::String::fromUTF8("⚙") }, os { "2x OS" }, bypass { "BYPASS" }, newSource { "NEW SOURCE" };
    juce::TextButton lengths[6];
    DragTile dragPattern { true }, dragChops { false };
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sa;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> ca;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> ba;
    std::unique_ptr<juce::FileChooser> chooser;
    bool fxVisible = false;
};

class RevchopEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget {
public:
    explicit RevchopEditor(RevchopProcessor&);
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray& f) override { return juce::File(f[0]).hasFileExtension("wav;aif;aiff;flac;ogg;mp3"); }
    void filesDropped(const juce::StringArray& f, int, int) override { canvas.p.loadFile(juce::File(f[0])); }
    Canvas canvas;
};
