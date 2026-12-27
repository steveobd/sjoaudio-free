#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace palette
{
inline const juce::Colour panelLight { 0xffd9dadb };
inline const juce::Colour panelDark { 0xffb3b5b8 };
inline const juce::Colour print { 0xff1b1c1e };     // Silk-screened lettering.
inline const juce::Colour black { 0xff0d0d0e };
inline const juce::Colour highlight { 0xff4b4b4f };
inline const juce::Colour gripLight { 0xff5a5a5f };
inline const juce::Colour bevel { 0xff8b8c91 };
inline const juce::Colour capDark { 0xff1c1c1f };
inline const juce::Colour capLight { 0xff56575c };
inline const juce::Colour pointer { 0xfff4f2ec };
inline const juce::Colour meterCentre { 0xfffff4d2 };
inline const juce::Colour meterEdge { 0xffe8c884 };
inline const juce::Colour meterInk { 0xff241d14 };
inline const juce::Colour meterRed { 0xffb3261e };

inline juce::Font font (float height, bool bold = true)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}
}
