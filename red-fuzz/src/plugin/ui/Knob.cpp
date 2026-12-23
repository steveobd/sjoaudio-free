#include "Knob.h"

#include "Palette.h"

namespace
{
constexpr auto kPi = juce::MathConstants<float>::pi;
constexpr float kStartAngle = -0.8f * kPi;
constexpr float kEndAngle = 0.8f * kPi;
constexpr int kTicks = 11;
constexpr int kLobes = 12;
constexpr float kDialDiameter = 66.0f;
constexpr float kCaptionHeight = 18.0f;

float angleAt (float proportion) { return juce::jmap (proportion, kStartAngle, kEndAngle); }
}

Knob::Dial::Dial() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
{
    setRotaryParameters ({ kStartAngle + 2.0f * kPi, kEndAngle + 2.0f * kPi, true });
}

void Knob::Dial::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (5.0f);
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;
    const auto angle = angleAt (static_cast<float> (valueToProportionOfLength (getValue())));

    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (bounds.translated (0.0f, 4.0f));

    // Moulded bakelite with a scalloped grip that turns with the knob.
    juce::Path grip;
    constexpr int points = kLobes * 12;
    for (int i = 0; i < points; ++i)
    {
        const auto a = 2.0f * kPi * static_cast<float> (i) / points;
        const auto p = centre.getPointOnCircumference (radius * (0.965f + 0.035f * std::cos (kLobes * a)), a + angle);
        i == 0 ? grip.startNewSubPath (p) : grip.lineTo (p);
    }
    grip.closeSubPath();
    g.setGradientFill ({ palette::highlight, centre.x, bounds.getY(), palette::black, centre.x, bounds.getBottom(), false });
    g.fillPath (grip);

    const auto cap = bounds.reduced (radius * 0.26f);
    g.setGradientFill ({ palette::highlight.brighter (0.15f), cap.getX(), cap.getY(),
                         palette::black.brighter (0.05f), cap.getRight(), cap.getBottom(), false });
    g.fillEllipse (cap);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cap, 1.0f);

    g.setColour (palette::print);
    g.drawLine ({ centre.getPointOnCircumference (radius * 0.25f, angle), centre.getPointOnCircumference (radius * 0.92f, angle) }, 3.0f);
}

Knob::Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId)
    : caption (state.getParameter (parameterId)->getName (64)),
      attachment (state, parameterId, dial)
{
    dial.setTitle (caption);
    addAndMakeVisible (dial);
}

void Knob::resized()
{
    const auto area = getLocalBounds().toFloat().withTrimmedBottom (kCaptionHeight);
    dial.setBounds (juce::Rectangle<float> (kDialDiameter, kDialDiameter).withCentre (area.getCentre()).toNearestInt());
}

void Knob::parentHierarchyChanged()
{
    // The value pop-up is clipped to the component it lives in, and the knob itself is too small for it.
    dial.setPopupDisplayEnabled (true, true, getParentComponent());
}

void Knob::paint (juce::Graphics& g)
{
    const auto centre = dial.getBounds().toFloat().getCentre();
    const auto radius = kDialDiameter * 0.5f;

    g.setColour (palette::print);
    g.setFont (palette::font (11.0f));

    for (int i = 0; i < kTicks; ++i)
    {
        const auto a = angleAt (static_cast<float> (i) / (kTicks - 1));
        const auto major = i % 5 == 0;
        g.drawLine ({ centre.getPointOnCircumference (radius, a), centre.getPointOnCircumference (radius + (major ? 6.0f : 4.0f), a) },
                    major ? 1.8f : 1.0f);
        if (major)
            g.drawText (juce::String (i), juce::Rectangle<float> (20.0f, 14.0f).withCentre (centre.getPointOnCircumference (radius + 14.0f, a)),
                        juce::Justification::centred, false);
    }

    g.setFont (palette::font (15.0f).withExtraKerningFactor (0.06f));
    g.drawText (caption.toUpperCase(), getLocalBounds().toFloat().removeFromBottom (kCaptionHeight),
                juce::Justification::centred, false);
}
