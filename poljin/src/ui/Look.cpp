// From Takatalvi's ui/Look.cpp at 38f3e2b, changed for Poljin.
#include "Look.h"
#include <UiFonts.h>
#include <cmath>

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
    setColour (PopupMenu::backgroundColourId, colours::felt);
    setColour (PopupMenu::textColourId, colours::light);
    setColour (PopupMenu::headerTextColourId, colours::dim);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::pressed);
    setColour (PopupMenu::highlightedTextColourId, colours::light);
    setColour (AlertWindow::backgroundColourId, colours::felt);
    setColour (AlertWindow::textColourId, colours::light);
    setColour (AlertWindow::outlineColourId, colours::brass);
    setColour (TextEditor::backgroundColourId, colours::deep);
    setColour (TextEditor::textColourId, colours::light);
    setColour (TextEditor::outlineColourId, colours::edge);
    setColour (TextEditor::focusedOutlineColourId, colours::light);
    setColour (TextEditor::shadowColourId, Colours::transparentBlack);
    setColour (TextEditor::highlightColourId, colours::pressed);
    setColour (TextEditor::highlightedTextColourId, colours::light);
    setColour (CaretComponent::caretColourId, colours::light);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    setColour (ListBox::outlineColourId, Colours::transparentBlack);
    setColour (ScrollBar::thumbColourId, colours::dim);
    setColour (juce::TextButton::buttonColourId, colours::raised);
    setColour (juce::TextButton::textColourOffId, colours::light);
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    return f.isBold() ? typefaces().strong : typefaces().plain;
}

void LookAndFeel::drawPopupMenuBackgroundWithOptions (juce::Graphics& g, int w, int h, const juce::PopupMenu::Options&)
{
    g.fillAll (colours::felt);
    g.setColour (colours::brass);
    g.drawRect (0, 0, w, h);
}

void LookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                     const juce::String& s, const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* c)
{
    const auto dim = colours::dim;
    LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, true, isActive && isHighlighted, isTicked, hasSubMenu, s, shortcut, icon, isActive ? c : &dim);
}

void LookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (over || dragging ? colours::light : colours::dim);
    const auto a = static_cast<float> (w), b = static_cast<float> (h);
    for (const float k : { 0.35f, 0.65f })
        g.drawLine (a * k, b - 2.0f, a - 2.0f, b * k, 1.4f);
}

void write (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area, const juce::Font& f, juce::Colour c, juce::Justification j)
{
    if (written != nullptr && s.isNotEmpty())
        written->push_back ({ s, juce::GlyphArrangement::getStringWidth (f, s), area.getWidth(), f.getHeightInPoints() });
    if (! g.clipRegionIntersects (area.getSmallestIntegerContainer())) return; // laying out letters costs more than drawing them
    g.setFont (f);
    g.setColour (c);
    g.drawText (s, area, j, true);
}

void drawFocusRing (juce::Graphics& g, juce::Rectangle<float> area, float corner, juce::Colour c)
{
    g.setColour (c);
    g.drawRoundedRectangle (area.reduced (1.0f), corner, 2.0f);
}

void Still::draw (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key, const std::function<void (juce::Graphics&)>& paint)
{
    if (area.isEmpty() || ! g.clipRegionIntersects (area.getSmallestIntegerContainer())) return;
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::roundToInt (std::ceil (area.getWidth() * scale)), h = juce::roundToInt (std::ceil (area.getHeight() * scale));
    if (! image_.isValid() || image_.getWidth() != w || image_.getHeight() != h || ! juce::approximatelyEqual (scale, scale_) || key != key_)
    {
        image_ = juce::Image (juce::Image::ARGB, w, h, true);
        scale_ = scale;
        key_ = key;
        juce::Graphics on (image_);
        on.addTransform (juce::AffineTransform::translation (-area.getX(), -area.getY()).scaled (scale));
        paint (on);
    }
    const juce::Graphics::ScopedSaveState state (g);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // pixel for pixel, also where the place falls between two
    g.setOpacity (1.0f);
    g.drawImageTransformed (image_, juce::AffineTransform::scale (1.0f / scale).translated (area.getX(), area.getY()));
}

} // namespace poljin::ui
