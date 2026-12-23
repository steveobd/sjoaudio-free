#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace palette
{
inline const juce::Colour benchTop { 0xff1d1a18 };
inline const juce::Colour benchBottom { 0xff0d0c0b };
inline const juce::Colour enclosureTop { 0xffa3241c };
inline const juce::Colour enclosureBottom { 0xff6a120e };
inline const juce::Colour print { 0xfff1e3c2 };     // Stencilled lettering.
inline const juce::Colour black { 0xff0b0b0c };
inline const juce::Colour highlight { 0xff48464a };
inline const juce::Colour lampOn { 0xffff5a3c };
inline const juce::Colour lampOff { 0xff3a0f0b };
inline const juce::Colour filament { 0xffff8a2a };
inline const juce::Colour glass { 0xffcfe0e6 };
inline const juce::Colour plate { 0xff3c3e42 };

inline juce::Font font (float height, bool bold = true)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}
}
