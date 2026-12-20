#pragma once
#include "PluginProcessor.h"

class SudLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour amber { 0xffe9a23b };

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);

        g.setColour (juce::Colour (0xff1d1612));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);

        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r - 4, r - 4, 0, startAngle, endAngle, true);
        value.addCentredArc (c.x, c.y, r - 4, r - 4, 0, startAngle, angle, true);
        g.setColour (juce::Colour (0xff4a3b30));
        g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (amber);
        g.strokePath (value, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (juce::Colour (0xff3a2d24));
        g.fillEllipse (c.x - r * 0.62f, c.y - r * 0.62f, r * 1.24f, r * 1.24f);

        juce::Path p;
        p.addRoundedRectangle (-1.8f, -r * 0.58f, 3.6f, r * 0.34f, 1.5f);
        g.setColour (juce::Colour (0xfff5e6c8));
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c));
    }
};

class SudStoryEditor : public juce::AudioProcessorEditor
{
public:
    explicit SudStoryEditor (SudStoryProcessor& p) : AudioProcessorEditor (&p)
    {
        setLookAndFeel (&laf);

        const struct { const char* id; const char* label; } defs[] = {
            { "drive", "DRIVE" }, { "warmth", "WARMTH" }, { "wobble", "WOBBLE" }, { "bits", "BIT DEPTH" },
            { "down", "DOWNSAMPLE" }, { "hp", "LOW CUT" }, { "lp", "HIGH CUT" }, { "noise", "HISS" },
            { "crackle", "CRACKLE" }, { "out", "OUTPUT" }, { "mix", "MIX" } };

        for (auto& d : defs)
        {
            auto k = std::make_unique<Knob>();
            k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
            k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                           juce::MathConstants<float>::pi * 2.75f, true);
            k->slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xfff5e6c8));
            k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            k->label.setText (d.label, juce::dontSendNotification);
            k->label.setJustificationType (juce::Justification::centred);
            k->label.setColour (juce::Label::textColourId, SudLookAndFeel::amber);
            k->label.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
            k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, d.id, k->slider);
            addAndMakeVisible (k->slider);
            addAndMakeVisible (k->label);
            knobs.push_back (std::move (k));
        }
        setSize (640, 560);
    }

    ~SudStoryEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff2b2019));
        g.setColour (juce::Colour (0xff1d1612));
        g.fillRect (0, 0, getWidth(), 100);

        g.setColour (SudLookAndFeel::amber);
        g.setFont (juce::Font (juce::FontOptions (34.0f, juce::Font::bold)));
        g.drawText ("mp3 sud story:", 0, 12, getWidth(), 40, juce::Justification::centred);

        g.setColour (juce::Colour (0xfff5e6c8));
        g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::italic)));
        g.drawFittedText (juce::String::fromUTF8 ("che mi hai convertito a fare in wav se non mi vuoi più bene"),
                          20, 54, getWidth() - 40, 22, juce::Justification::centred, 1);

        g.setColour (juce::Colour (0xff8a7360));
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.drawText ("analog-ish saturator + lo-fi destroyer", 0, 78, getWidth(), 16, juce::Justification::centred);
    }

    void resized() override
    {
        const int cols = 4, cellW = getWidth() / cols, cellH = 150, top = 110;
        const int rows[3] = { 4, 4, 3 };
        size_t idx = 0;
        for (int r = 0; r < 3; ++r)
        {
            const int offset = (cols - rows[r]) * cellW / 2;
            for (int c = 0; c < rows[r]; ++c, ++idx)
            {
                const int x = offset + c * cellW, y = top + r * cellH;
                knobs[idx]->label.setBounds (x, y, cellW, 18);
                knobs[idx]->slider.setBounds (x + 10, y + 18, cellW - 20, cellH - 22);
            }
        }
    }

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    SudLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SudStoryEditor)
};
