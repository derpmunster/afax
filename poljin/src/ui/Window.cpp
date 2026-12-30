#include "Window.h"

namespace poljin::ui {

static juce::Point<int>& lastSize() { static juce::Point<int> size { Window::width, Window::height }; return size; }

Window::Window (juce::AudioProcessor& p, BoardModel& board, CabinetModel& own) : AudioProcessorEditor (p), pedals_ (board, own),
    input_ (*board.parameters().getParameter ("input_gain"), "Input", 46, 62), output_ (*board.parameters().getParameter ("output_gain"), "Output", 52, 62)
{
    setLookAndFeel (&look_);
    setOpaque (true);
    setTitle (p.getName());
    addAndMakeVisible (stage_);
    stage_.setInterceptsMouseClicks (false, true);
    stage_.addAndMakeVisible (bar_);
    stage_.addAndMakeVisible (pedals_);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &pedals_.undoButton(), &pedals_.redoButton(), &input_, &output_ }) bar_.addAndMakeVisible (*c);

    const auto size = lastSize(); // before the limits below set their own
    setResizable (true, true);
    setResizeLimits (900, 560, width * 5 / 2, height * 5 / 2);
    setSize (size.x, size.y);
}

Window::~Window() { setLookAndFeel (nullptr); }

void Window::resized()
{
    if (getWidth() < 1 || getHeight() < 1) return;
    lastSize() = { getWidth(), getHeight() };
    const float zoom = juce::jmin (static_cast<float> (getWidth()) / static_cast<float> (width), static_cast<float> (getHeight()) / static_cast<float> (height));
    stage_.setTransform (juce::AffineTransform::scale (zoom));
    stage_.setBounds (0, 0, juce::roundToInt (std::ceil (static_cast<float> (getWidth()) / zoom)), juce::roundToInt (std::ceil (static_cast<float> (getHeight()) / zoom)));
    auto area = stage_.getLocalBounds();
    bar_.setBounds (area.removeFromTop (barHeight));
    pedals_.setBounds (area);

    auto bar = bar_.getLocalBounds().reduced (24, 10);
    bar.removeFromLeft (130);
    for (auto* b : { &pedals_.undoButton(), &pedals_.redoButton() }) { b->setBounds (bar.removeFromLeft (b->idealWidth())); bar.removeFromLeft (8); }
    output_.setBounds (bar.removeFromRight (270));
    bar.removeFromRight (24);
    input_.setBounds (bar.removeFromRight (264));
}

} // namespace poljin::ui
