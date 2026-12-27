#pragma once

#include "IPanelArt.h"

// The pictures rendered by design/pedal.py, unpacked from the plugin as they are needed.
class RenderedPanelArt final : public IPanelArt
{
public:
    RenderedPanelArt();

    juce::Rectangle<int> getArea (const juce::String& part) const override;
    int getFrameCount (const juce::String& part) const override;
    juce::Image loadFrame (const juce::String& part, int frame) const override;

private:
    std::unique_ptr<juce::InputStream> open (const juce::String& file) const;

    mutable juce::ZipFile archive;
    juce::var layout;
};
