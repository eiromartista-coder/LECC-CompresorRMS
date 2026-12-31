#pragma once
#include "PluginProcessor.h"

struct Look : juce::LookAndFeel_V4
{
    Look()
    {
        const juce::Colour ink (0xff231f1a);
        setColour (juce::Slider::textBoxTextColourId, ink);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ToggleButton::textColourId, ink);
        setColour (juce::ToggleButton::tickColourId, juce::Colour (0xffb3261e));
        setColour (juce::ToggleButton::tickDisabledColourId, ink);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider&) override
    {
        auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6);
        const float d = juce::jmin (r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre (d, d);
        const auto c = r.getCentre();
        g.setGradientFill ({ juce::Colour (0xff4a4742), c.x, r.getY(), juce::Colour (0xff0d0c0b), c.x, r.getBottom(), false });
        g.fillEllipse (r);
        const float a = a0 + pos * (a1 - a0);
        g.setColour (juce::Colours::white);
        g.drawLine ({ c.getPointOnCircumference (d * 0.18f, a), c.getPointOnCircumference (d * 0.47f, a) }, 3.0f);
    }
};

struct Meter : juce::Component
{
    juce::String title;
    float shown = -30.0f, target = -15.0f;

    // -30..-15 ocupa el 25% del arco; -15..0 el 75% (1 dB por marca)
    static float angle (float db)
    {
        db = juce::jlimit (-30.0f, 0.0f, db);
        const float p = db < -15.0f ? (db + 30.0f) / 15.0f * 0.25f : 0.25f + (db + 15.0f) / 15.0f * 0.75f;
        return juce::degreesToRadians (-52.0f + 104.0f * p);
    }
    void push (float db, float t) { shown += 0.35f * (juce::jmax (-30.0f, db) - shown); target = t; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xfff6e7b8)); g.fillRoundedRectangle (b, 8);
        g.setColour (juce::Colour (0xff231f1a)); g.drawRoundedRectangle (b.reduced (1.5f), 8, 3);
        const juce::Point<float> c (b.getCentreX(), b.getBottom() - 12);
        const float R = b.getHeight() - 45;
        auto mark = [&] (int db, bool label)
        {
            const float a = angle ((float) db);
            g.drawLine ({ c.getPointOnCircumference (R - 6, a), c.getPointOnCircumference (R, a) }, 1.2f);
            if (label)
            {
                const auto p = c.getPointOnCircumference (R + 10, a);
                g.drawText (juce::String (db), juce::Rectangle<float> (22, 12).withCentre (p), juce::Justification::centred);
            }
        };
        g.setFont (juce::FontOptions (10.0f));
        for (int db = -15; db <= -1; ++db) mark (db, true);
        mark (-20, true); mark (-30, true); mark (0, false);

        g.setColour (juce::Colour (0xff2e7d32));   // objetivo
        g.drawLine ({ c.getPointOnCircumference (R - 22, angle (target)), c.getPointOnCircumference (R - 7, angle (target)) }, 4.0f);
        g.setColour (juce::Colour (0xffb3261e));   // aguja
        g.drawLine ({ c, c.getPointOnCircumference (R - 8, angle (shown)) }, 2.0f);
        g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre (c));
        g.setColour (juce::Colour (0xff231f1a));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (title + "  " + (shown <= -29.5f ? juce::String ("--") : juce::String (shown, 1)) + " dB",
                    getLocalBounds().removeFromBottom (44).removeFromTop (20), juce::Justification::centred);
    }
};

class LeccEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LeccEditor (LeccProcessor& processor) : AudioProcessorEditor (processor), proc (processor)
    {
        setLookAndFeel (&look);
        in.title = "ENTRADA"; out.title = "SALIDA";
        addAndMakeVisible (in); addAndMakeVisible (out);
        const char* ids[] = { "target", "speed", "sens" };
        for (int i = 0; i < 3; ++i)
        {
            knob[i].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            knob[i].setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
            addAndMakeVisible (knob[i]);
            knobLink[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], knob[i]);
        }
        addAndMakeVisible (bypass); addAndMakeVisible (learn);
        bypassLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypass);
        learnLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "learn", learn);
        setSize (680, 400);
        startTimerHz (30);
    }
    ~LeccEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill ({ juce::Colour (0xffd9d6cf), 0, 0, juce::Colour (0xffa9a59d), 0, (float) getHeight(), false });
        g.fillAll();
        g.setColour (juce::Colour (0xff231f1a));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawText ("LECC", 16, 8, 100, 30, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText ("VOCAL LEVELER", 0, 10, getWidth(), 26, juce::Justification::centred);
        g.drawText ("GR " + juce::String (proc.gainDb.load(), 1) + " dB", getWidth() - 136, 10, 120, 26, juce::Justification::centredRight);
        const char* names[] = { "RMS OBJETIVO", "VELOCIDAD", "SENSIBILIDAD" };
        for (int i = 0; i < 3; ++i)
            g.drawText (names[i], knob[i].getX(), knob[i].getY() - 16, knob[i].getWidth(), 16, juce::Justification::centred);
    }
    void resized() override
    {
        in.setBounds (16, 46, 318, 200); out.setBounds (346, 46, 318, 200);
        for (int i = 0; i < 3; ++i) knob[i].setBounds (60 + i * 140, 272, 120, 115);
        learn.setBounds (494, 290, 175, 30); bypass.setBounds (494, 335, 175, 30);
    }

private:
    void timerCallback() override
    {
        const float t = proc.apvts.getRawParameterValue ("target")->load();
        in.push (proc.inDb.load(), t); out.push (proc.outDb.load(), t);
        repaint (getWidth() - 140, 10, 130, 26);
    }
    LeccProcessor& proc;
    Look look;
    Meter in, out;
    juce::Slider knob[3];
    juce::ToggleButton bypass { "BYPASS" }, learn { "APRENDER 1a VOCAL" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobLink[3];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink, learnLink;
};
