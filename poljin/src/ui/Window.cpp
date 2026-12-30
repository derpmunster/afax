#include "Window.h"

namespace poljin::ui {

static juce::Point<int>& lastSize() { static juce::Point<int> size { Window::width, Window::height }; return size; }

Window::Window (juce::AudioProcessor& p, BoardModel& board, CabinetModel& own, GuitarModel& guitar) : AudioProcessorEditor (p), pedals_ (board, own),
    input_ (*board.parameters().getParameter ("input_gain"), "Input", 46, 62), output_ (*board.parameters().getParameter ("output_gain"), "Output", 52, 62),
    tunerButton_ (*board.parameters().getParameter ("tuner"), "Tuner"), tuner_ (guitar), inputPanel_ (guitar, *board.parameters().getParameter ("input_gain")),
    onTuner_ (*board.parameters().getParameter ("tuner"), [this] (float v) { showTuner (v > 0.5f); }),
    onBypass_ (*board.parameters().getParameter ("bypass"), [this] (float v) { tuner_.setBypassed (v > 0.5f); })
{
    setLookAndFeel (&look_);
    setOpaque (true);
    setTitle (p.getName());
    addAndMakeVisible (stage_);
    stage_.setInterceptsMouseClicks (false, true);
    stage_.addAndMakeVisible (bar_);
    stage_.addAndMakeVisible (pedals_);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &pedals_.undoButton(), &pedals_.redoButton(), &tunerButton_, &setInput_, &input_, &output_ }) bar_.addAndMakeVisible (*c);
    stage_.addChildComponent (tuner_);
    stage_.addChildComponent (inputPanel_);
    tunerButton_.setHelpText ("Shows the tuner and makes the output silent");
    tunerButton_.onClick = [this] { if (tunerButton_.getToggleState() && tuner_.isShowing()) tuner_.grabKeyboardFocus(); };
    tuner_.onClose = [this] { onTuner_.setValueAsCompleteGesture (0); };
    setInput_.setHelpText ("Listens to you play for five seconds and sets Input to suit your guitar");
    setInput_.onClick = [this]
    {
        if (inputPanel_.shows() == InputPanel::Shows::Listening) { inputPanel_.cancel(); return; }
        inputPanel_.start();
        if (inputPanel_.isShowing()) inputPanel_.grabKeyboardFocus();
    };
    onTuner_.sendInitialUpdate();
    onBypass_.sendInitialUpdate();

    const auto size = lastSize(); // before the limits below set their own
    setResizable (true, true);
    setResizeLimits (900, 560, width * 5 / 2, height * 5 / 2);
    setSize (size.x, size.y);
}

Window::~Window() { setLookAndFeel (nullptr); }

/** Whoever turned it on: the button, the host, or a project that was saved with it. */
void Window::showTuner (bool on)
{
    if (on) inputPanel_.cancel();
    setInput_.setEnabled (! on);
    pedals_.setVisible (! on); // nobody can click, tab to or hear of what lies under the tuner
    for (auto* b : { &pedals_.undoButton(), &pedals_.redoButton() }) b->setVisible (! on);
    tuner_.setVisible (on);
}

bool Window::keyPressed (const juce::KeyPress& key)
{
    const bool escape = key == juce::KeyPress (juce::KeyPress::escapeKey);
    if (tuner_.isVisible())
    {
        if (escape) tuner_.onClose();
        return escape;
    }
    if (escape && inputPanel_.isVisible()) { inputPanel_.cancel(); return true; }
    return pedals_.keyPressed (key);
}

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
    tuner_.setBounds (area);

    auto bar = bar_.getLocalBounds().reduced (24, 10);
    bar.removeFromLeft (130);
    for (auto* b : { &pedals_.undoButton(), &pedals_.redoButton() }) { b->setBounds (bar.removeFromLeft (b->idealWidth())); bar.removeFromLeft (8); }
    bar.removeFromLeft (8);
    tunerButton_.setBounds (bar.removeFromLeft (tunerButton_.idealWidth()));
    output_.setBounds (bar.removeFromRight (270));
    bar.removeFromRight (24);
    input_.setBounds (bar.removeFromRight (264));
    bar.removeFromRight (12);
    setInput_.setBounds (bar.removeFromRight (setInput_.idealWidth()));
    inputPanel_.setTopLeftPosition (setInput_.getX(), barHeight + 6);
}

} // namespace poljin::ui
