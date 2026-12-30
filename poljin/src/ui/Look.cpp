// From Takatalvi's ui/Look.cpp at 38f3e2b, changed for Poljin.
#include "Look.h"
#include <UiFonts.h>

namespace poljin::ui {

namespace {
struct Typefaces
{
    juce::Typeface::Ptr plain = juce::Typeface::createSystemTypefaceFor (UiFonts::InterMediumsubset_otf, UiFonts::InterMediumsubset_otfSize);
    juce::Typeface::Ptr strong = juce::Typeface::createSystemTypefaceFor (UiFonts::InterSemiBoldsubset_otf, UiFonts::InterSemiBoldsubset_otfSize);
};

const Typefaces& typefaces()
{
    // Lives as long as something in the window holds a font from it, and goes before JUCE does.
    struct Holder final : juce::DeletedAtShutdown
    {
        ~Holder() override { instance() = nullptr; }
        static Holder*& instance() { static Holder* h = nullptr; return h; }
        Typefaces faces;
    };
    auto*& h = Holder::instance();
    if (h == nullptr) h = new Holder();
    return h->faces;
}
} // namespace

juce::Font font (float size, bool strong)
{
    const auto& t = typefaces();
    return juce::Font (juce::FontOptions (strong ? t.strong : t.plain).withPointHeight (size));
}

LookAndFeel::LookAndFeel()
{
    using namespace juce;
    setColour (PopupMenu::backgroundColourId, colours::panel);
    setColour (PopupMenu::textColourId, colours::frost);
    setColour (PopupMenu::headerTextColourId, colours::dim);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::line);
    setColour (PopupMenu::highlightedTextColourId, colours::frost);
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    return f.isBold() ? typefaces().strong : typefaces().plain;
}

void LookAndFeel::drawPopupMenuBackgroundWithOptions (juce::Graphics& g, int w, int h, const juce::PopupMenu::Options&)
{
    g.fillAll (colours::panel);
    g.setColour (colours::edge);
    g.drawRect (0, 0, w, h);
}

void LookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (over || dragging ? colours::soft : colours::faint);
    const auto a = static_cast<float> (w), b = static_cast<float> (h);
    for (const float k : { 0.35f, 0.65f })
        g.drawLine (a * k, b - 2.0f, a - 2.0f, b * k, 1.4f);
}

void write (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area, const juce::Font& f, juce::Colour c, juce::Justification j)
{
    if (written != nullptr && s.isNotEmpty())
        written->push_back ({ s, juce::GlyphArrangement::getStringWidth (f, s), area.getWidth(), f.getHeightInPoints() });
    g.setFont (f);
    g.setColour (c);
    g.drawText (s, area, j, true);
}

void drawFocusRing (juce::Graphics& g, juce::Rectangle<float> area, float corner)
{
    g.setColour (colours::frost);
    g.drawRoundedRectangle (area.reduced (1.0f), corner, 2.0f);
}

} // namespace poljin::ui
