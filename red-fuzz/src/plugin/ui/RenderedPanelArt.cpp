#include "RenderedPanelArt.h"

#include <BinaryData.h>

RenderedPanelArt::RenderedPanelArt()
    : archive (std::make_unique<juce::MemoryInputStream> (BinaryData::panel_zip, BinaryData::panel_zipSize, false))
{
    if (const auto file = open ("layout.json"))
        layout = juce::JSON::parse (*file);
}

std::unique_ptr<juce::InputStream> RenderedPanelArt::open (const juce::String& file) const
{
    const auto index = archive.getIndexOfFileName (file);
    jassert (index >= 0);
    return std::unique_ptr<juce::InputStream> (index >= 0 ? archive.createStreamForEntry (index) : nullptr);
}

juce::Rectangle<int> RenderedPanelArt::getArea (const juce::String& part) const
{
    const auto& area = layout[juce::Identifier (part)];
    return { area["x"], area["y"], area["width"], area["height"] };
}

int RenderedPanelArt::getFrameCount (const juce::String& part) const
{
    return layout[juce::Identifier (part)]["frames"];
}

juce::Image RenderedPanelArt::loadFrame (const juce::String& part, int frame) const
{
    const auto file = open (part + "-" + juce::String (frame) + ".jpg");
    return file != nullptr ? juce::ImageFileFormat::loadFrom (*file) : juce::Image();
}
