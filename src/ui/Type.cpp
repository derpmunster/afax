#include "Type.h"
#include "FontData.h"

namespace afax::type
{

Faces::Faces()
    : regular (juce::Typeface::createSystemTypefaceFor (fontdata::IBMPlexSansCondensedRegular_ttf, fontdata::IBMPlexSansCondensedRegular_ttfSize)),
      medium (juce::Typeface::createSystemTypefaceFor (fontdata::IBMPlexSansCondensedMedium_ttf, fontdata::IBMPlexSansCondensedMedium_ttfSize)),
      semibold (juce::Typeface::createSystemTypefaceFor (fontdata::IBMPlexSansCondensedSemiBold_ttf, fontdata::IBMPlexSansCondensedSemiBold_ttfSize))
{
}

static juce::Font make (const juce::Typeface::Ptr& face, float size)
{
    return juce::Font (juce::FontOptions (face).withPointHeight (size));
}

juce::Font regular (float size)  { return make (Holder()->regular, size); }
juce::Font medium (float size)   { return make (Holder()->medium, size); }
juce::Font semibold (float size) { return make (Holder()->semibold, size); }

float width (const juce::Font& f, const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t); }

} // namespace afax::type
