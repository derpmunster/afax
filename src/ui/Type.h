#pragma once

#include <juce_graphics/juce_graphics.h>

/** The plugin's one typeface, built in so that Windows and Mac show the same thing.
    Sizes are the height of a capital-to-descender em, as in print and on the web. */
namespace afax::type
{

/** Sizes used in the editor. Nothing is set smaller than `small`. */
inline constexpr float name = 26.0f, value = 15.0f, label = 13.0f, small = 11.0f;

juce::Font regular (float size);
juce::Font medium (float size);
juce::Font semibold (float size);

/** Keeps the typefaces loaded. The Theme holds one for as long as an editor is open. */
struct Faces
{
    Faces();
    juce::Typeface::Ptr regular, medium, semibold;
};
using Holder = juce::SharedResourcePointer<Faces>;

float width (const juce::Font&, const juce::String&);

} // namespace afax::type
