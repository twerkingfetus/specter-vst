#include "PluginEditor.h"
#include "PluginProcessor.h"

//==============================================================================
// SpecterLookAndFeel
//==============================================================================
SpecterLookAndFeel::SpecterLookAndFeel()
{
    setColour (juce::Slider::rotarySliderFillColourId,    accent());
    setColour (juce::Slider::rotarySliderOutlineColourId, bgMid().brighter (0.2f));
    setColour (juce::Slider::thumbColourId,               accent());
    setColour (juce::Label::textColourId,                 textCol());
    setColour (juce::ResizableWindow::backgroundColourId, bgDark());
}

void SpecterLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                           int x, int y, int w, int h,
                                           float pos,
                                           float startAngle, float endAngle,
                                           juce::Slider&)
{
    const float cx = x + w * 0.5f, cy = y + h * 0.5f;
    const float r  = juce::jmin (w, h) * 0.38f;

    // Background ring
    juce::Path bgArc;
    bgArc.addCentredArc (cx, cy, r, r, 0.f, startAngle, endAngle, true);
    g.setColour (bgMid().brighter (0.3f));
    g.strokePath (bgArc, juce::PathStrokeType (3.f));

    // Value arc
    const float angle = startAngle + pos * (endAngle - startAngle);
    juce::Path valArc;
    valArc.addCentredArc (cx, cy, r, r, 0.f, startAngle, angle, true);
    g.setColour (accent());
    g.strokePath (valArc, juce::PathStrokeType (3.f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));

    // Thumb dot
    const float tx = cx + r * std::cos (angle - juce::MathConstants<float>::halfPi);
    const float ty = cy + r * std::sin (angle - juce::MathConstants<float>::halfPi);
    g.setColour (accent());
    g.fillEllipse (tx - 4.f, ty - 4.f, 8.f, 8.f);

    // Centre dot
    g.setColour (bgMid());
    g.fillEllipse (cx - r * 0.3f, cy - r * 0.3f, r * 0.6f, r * 0.6f);
}

void SpecterLookAndFeel::drawGroupComponentOutline (juce::Graphics& g,
                                                    int w, int h,
                                                    const juce::String& text,
                                                    const juce::Justification&,
                                                    juce::GroupComponent&)
{
    const float textH = 14.f, indent = 8.f, textW = g.getCurrentFont().getStringWidthFloat (text) + 10.f;
    juce::Path p;
    p.startNewSubPath (indent + textW, textH * 0.5f);
    p.lineTo (w - indent, textH * 0.5f);
    p.lineTo (w - indent, h - indent);
    p.lineTo (indent,     h - indent);
    p.lineTo (indent,     textH * 0.5f);
    p.lineTo (indent + 4.f, textH * 0.5f);
    g.setColour (accent().withAlpha (0.4f));
    g.strokePath (p, juce::PathStrokeType (1.f));

    g.setColour (accent());
    g.setFont (juce::Font (12.f, juce::Font::bold));
    g.drawText (text, (int)(indent + 4.f), 0, (int)textW, (int)textH, juce::Justification::centredLeft);
}

//==============================================================================
// SampleDropZone
//==============================================================================
SampleDropZone::SampleDropZone (SpecterProcessor& p)
    : proc (p), thumb (512, p.formatManager, thumbCache)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

bool SampleDropZone::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".wav")  || f.endsWithIgnoreCase (".aif")  ||
            f.endsWithIgnoreCase (".aiff") || f.endsWithIgnoreCase (".mp3")  ||
            f.endsWithIgnoreCase (".flac") || f.endsWithIgnoreCase (".ogg"))
            return true;
    return false;
}

void SampleDropZone::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    if (!files.isEmpty())
        loadFile (juce::File (files[0]));
    repaint();
}

void SampleDropZone::mouseUp (const juce::MouseEvent&)
{
    juce::FileChooser chooser ("Load Sample",
                               juce::File::getSpecialLocation (juce::File::userHomeDirectory),
                               "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
    if (chooser.browseForFileToOpen())
        loadFile (chooser.getResult());
}

void SampleDropZone::loadFile (const juce::File& file)
{
    proc.loadSampleFile (file);

    // Update waveform thumbnail
    std::unique_ptr<juce::AudioFormatReader> reader (
        proc.formatManager.createReaderFor (file));
    if (reader)
        thumb.setReader (reader.release(), (juce::int64)file.hashCode64());

    repaint();
}

void SampleDropZone::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.f);

    // Background
    g.setColour (SpecterLookAndFeel::bgMid());
    g.fillRoundedRectangle (bounds, 4.f);

    // Border
    g.setColour (dragOver ? SpecterLookAndFeel::accent()
                           : SpecterLookAndFeel::accent().withAlpha (0.4f));
    g.drawRoundedRectangle (bounds, 4.f, 1.5f);

    if (proc.hasSample() && thumb.getTotalLength() > 0.0)
    {
        // Draw waveform
        g.setColour (SpecterLookAndFeel::accent().withAlpha (0.7f));
        thumb.drawChannels (g, bounds.reduced (8.f).toNearestInt(),
                            0.0, thumb.getTotalLength(), 1.f);
    }
    else
    {
        // Drop prompt
        g.setColour (SpecterLookAndFeel::textCol().withAlpha (0.5f));
        g.setFont (juce::Font (13.f));
        g.drawText ("Drop a sample here  or  click to browse",
                    bounds.toNearestInt(), juce::Justification::centred);
    }
}

void SampleDropZone::resized() {}

//==============================================================================
// KnobWidget
//==============================================================================
KnobWidget::KnobWidget (const juce::String& label,
                        SpecterProcessor&  proc,
                        const juce::String& paramId,
                        juce::LookAndFeel* laf)
{
    slider.setSliderStyle (juce::Slider::Rotary);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
    slider.setLookAndFeel (laf);
    addAndMakeVisible (slider);

    labelComp.setText (label, juce::dontSendNotification);
    labelComp.setJustificationType (juce::Justification::centred);
    labelComp.setFont (juce::Font (10.f));
    labelComp.setColour (juce::Label::textColourId, SpecterLookAndFeel::textCol().withAlpha (0.8f));
    addAndMakeVisible (labelComp);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, paramId, slider);
}

void KnobWidget::resized()
{
    auto b = getLocalBounds();
    labelComp.setBounds (b.removeFromBottom (16));
    slider.setBounds    (b);
}

//==============================================================================
// SpecterEditor
//==============================================================================
SpecterEditor::SpecterEditor (SpecterProcessor& p)
    : AudioProcessorEditor (&p), proc (p), dropZone (p)
{
    setLookAndFeel (&laf);
    setSize (880, 560);

    addAndMakeVisible (dropZone);

    auto addKnob = [&] (std::vector<std::unique_ptr<KnobWidget>>& vec,
                        const juce::String& label,
                        const juce::String& paramId)
    {
        auto w = std::make_unique<KnobWidget> (label, proc, paramId, &laf);
        addAndMakeVisible (*w);
        vec.push_back (std::move (w));
    };

    // GRAIN
    addKnob (grainKnobs,   "SIZE",    "grain_size");
    addKnob (grainKnobs,   "DENSITY", "grain_density");
    addKnob (grainKnobs,   "SCATTER", "grain_scatter");
    addKnob (grainKnobs,   "PITCH",   "grain_pitch");
    addKnob (grainKnobs,   "POSIT",   "grain_pos");
    addKnob (grainKnobs,   "MIX",     "grain_mix");

    // SHIMMER
    addKnob (shimmerKnobs, "ROOM",    "shim_room");
    addKnob (shimmerKnobs, "DECAY",   "shim_decay");
    addKnob (shimmerKnobs, "SHIMMER", "shim_amount");
    addKnob (shimmerKnobs, "INTERV",  "shim_interval");
    addKnob (shimmerKnobs, "MIX",     "shim_mix");

    // TAPE
    addKnob (tapeKnobs,    "CRUSH",   "tape_crush");
    addKnob (tapeKnobs,    "SATUR",   "tape_saturate");
    addKnob (tapeKnobs,    "WOW",     "tape_wow");
    addKnob (tapeKnobs,    "W.RATE",  "tape_wowrate");
    addKnob (tapeKnobs,    "CRACKLE", "tape_crackle");

    // SPACE
    addKnob (spaceKnobs,   "PAN RT",  "pan_rate");
    addKnob (spaceKnobs,   "WIDTH",   "pan_width");
    addKnob (spaceKnobs,   "SUB LV",  "sub_level");
    addKnob (spaceKnobs,   "SUB TUN", "sub_tune");

    // MASTER
    addKnob (masterKnobs,  "VOLUME",  "master_vol");
    addKnob (masterKnobs,  "MIX",     "master_mix");

    startTimerHz (30);
}

SpecterEditor::~SpecterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SpecterEditor::paint (juce::Graphics& g)
{
    // Background gradient
    g.setGradientFill (juce::ColourGradient (SpecterLookAndFeel::bgDark(),   0.f, 0.f,
                                              SpecterLookAndFeel::bgMid(),    0.f, (float)getHeight(),
                                              false));
    g.fillAll();

    // Title
    g.setColour (SpecterLookAndFeel::accent());
    g.setFont   (juce::Font (22.f, juce::Font::bold));
    g.drawText  ("SPECTER", 16, 8, 160, 28, juce::Justification::centredLeft);

    g.setColour (SpecterLookAndFeel::textCol().withAlpha (0.4f));
    g.setFont   (juce::Font (10.f));
    g.drawText  ("Atmospheric Sample Processor", 16, 32, 260, 16, juce::Justification::centredLeft);

    // VU bar
    const int vuX = getWidth() - 24, vuH = getHeight() - 60, vuY = 44;
    g.setColour (SpecterLookAndFeel::bgMid().brighter (0.3f));
    g.fillRect  (vuX, vuY, 8, vuH);
    g.setColour (SpecterLookAndFeel::bgMid().brighter (0.3f));
    g.fillRect  (vuX + 10, vuY, 8, vuH);

    // Fill level
    auto drawBar = [&] (int bx, float level)
    {
        const int barH = static_cast<int> (juce::jlimit (0.f, 1.f, level) * vuH);
        const juce::Colour col = level < 0.7f ? SpecterLookAndFeel::accent()
                                               : juce::Colours::orange;
        g.setColour (col.withAlpha (0.9f));
        g.fillRect  (bx, vuY + vuH - barH, 8, barH);
    };
    drawBar (vuX,      vuLDisplay);
    drawBar (vuX + 10, vuRDisplay);

    // Section labels
    struct SectionLabel { const char* name; int x; };
    for (auto [name, x] : { SectionLabel{"GRAIN", 16}, {"SHIMMER", 234},
                             {"TAPE", 442}, {"SPACE", 638} })
    {
        g.setColour (SpecterLookAndFeel::accent().withAlpha (0.6f));
        g.setFont   (juce::Font (10.f, juce::Font::bold));
        g.drawText  (name, x, 150, 190, 14, juce::Justification::centredLeft);
        g.setColour (SpecterLookAndFeel::accent().withAlpha (0.25f));
        g.drawLine  ((float)x, 164.f, (float)(x + 190), 164.f, 1.f);
    }

    // Master section label
    g.setColour (SpecterLookAndFeel::accent2().withAlpha (0.6f));
    g.setFont   (juce::Font (10.f, juce::Font::bold));
    g.drawText  ("MASTER", 16, 390, 190, 14, juce::Justification::centredLeft);
    g.setColour (SpecterLookAndFeel::accent2().withAlpha (0.25f));
    g.drawLine  (16.f, 404.f, 206.f, 404.f, 1.f);
}

void SpecterEditor::resized()
{
    auto b = getLocalBounds().reduced (12);

    // Drop zone at top
    dropZone.setBounds (b.removeFromTop (120).reduced (0, 4));

    b.removeFromTop (8);  // gap

    // ── Section knob layout (4 columns) ───────────────────────────────────────
    const int sectionW = (getWidth() - 40 - 24) / 4;  // leave room for VU
    const int knobW    = 72, knobH = 86;

    auto layoutKnobs = [&] (std::vector<std::unique_ptr<KnobWidget>>& vec,
                             int startX, int startY)
    {
        int x = startX, y = startY;
        for (auto& kw : vec)
        {
            kw->setBounds (x, y, knobW, knobH);
            x += knobW + 4;
            if (x > startX + sectionW)
            {
                x  = startX;
                y += knobH + 4;
            }
        }
    };

    const int rowY = 170;
    layoutKnobs (grainKnobs,   16,              rowY);
    layoutKnobs (shimmerKnobs, 16 + sectionW,   rowY);
    layoutKnobs (tapeKnobs,    16 + sectionW*2, rowY);
    layoutKnobs (spaceKnobs,   16 + sectionW*3, rowY);

    // Master knobs at the bottom
    layoutKnobs (masterKnobs,  16, 410);
}

void SpecterEditor::timerCallback()
{
    // Smooth VU decay
    const float L  = proc.vuL.load();
    const float R  = proc.vuR.load();
    vuLDisplay = vuLDisplay * 0.85f + L * 0.15f;
    vuRDisplay = vuRDisplay * 0.85f + R * 0.15f;
    repaint (getWidth() - 28, 44, 24, getHeight() - 60);
}
