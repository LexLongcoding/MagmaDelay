// Magma Delay - procedural black-light floral poster (rendered once per size, then cached)
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace UVPoster
{
// Renders an original UV / fluorescent floral poster at the given pixel size.
// Deterministic for a given seed, so the artwork stays the same when the window resizes.
juce::Image render (int width, int height, juce::uint32 seed = 0x5EEDu);
} // namespace UVPoster
