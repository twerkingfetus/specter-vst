#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
/** Dark atmospheric LookAndFeel for SPECTER */
class SpecterLookAndFeel  : public juce::LookAndFeel_V4
{
public:
    SpecterLookAndFeel();

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                           float sliderPos, float rotaryStart, float rotaryEnd,
                           juce::Slider&) override;

    void drawGroupComponentOutline (juce::Graphics&, int, int,
                                    const juce::String&, const juce::Justification&,
                                    juce::GroupComponent&) override;

    static juce::Colour accent()   { return juce::Colour (0xff00e5ff); }   // cyan
    static juce::Colour accent2()  { return juce::Colour (0xff9d00ff); }   // purple
    static juce::Colour bgDark()   { return juce::Colour (0xff0d0d14); }   // near-black
    static juce::Colour bgMid()    { return juce::Colour (0xff1a1a2a); }   // dark panel
    static juce::Colour textCol()  { return juce::Colour (0xffccccdd); }
};

//==============================================================================
/** Drop zone + waveform display for the loaded sample */
class SampleDropZone  : public juce::Component,
                        public juce::FileDragAndDropTarget
{
public:
    explicit SampleDropZone (SpecterProcessor& p);

    void paint     (juce::Graphics&) override;
    void resized   () override;
    void mouseUp   (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    SpecterProcessor& proc;
    juce::AudioThumbnailCache thumbCache { 4 };
    juce::AudioThumbnail      thumb;
    bool dragOver = false;

    void loadFile (const juce::File&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleDropZone)
};

//==============================================================================
/** One labelled knob widget */
class KnobWidget  : public juce::Component
{
public:
    KnobWidget (const juce::String& label,
                SpecterProcessor&  proc,
                const juce::String& paramId,
                juce::LookAndFeel* laf);

    void resized() override;

    juce::Slider slider;

private:
    juce::Label        labelComp;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobWidget)
};

//==============================================================================
class SpecterEditor  : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit SpecterEditor (SpecterProcessor&);
    ~SpecterEditor() override;

    void paint  (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void buildSection (const juce::String& title,
                       std::vector<std::unique_ptr<KnobWidget>>& knobs,
                       juce::Rectangle<int> bounds);

    SpecterProcessor&    proc;
    SpecterLookAndFeel   laf;
    SampleDropZone       dropZone;

    // ── Parameter knob groups ─────────────────────────────────────────────────
    std::vector<std::unique_ptr<KnobWidget>> grainKnobs;
    std::vector<std::unique_ptr<KnobWidget>> shimmerKnobs;
    std::vector<std::unique_ptr<KnobWidget>> tapeKnobs;
    std::vector<std::unique_ptr<KnobWidget>> spaceKnobs;
    std::vector<std::unique_ptr<KnobWidget>> masterKnobs;

    // VU bars
    float vuLDisplay = 0.f, vuRDisplay = 0.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpecterEditor)
};
