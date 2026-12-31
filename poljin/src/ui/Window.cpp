#include "Window.h"
#include "Remembered.h"

namespace poljin::ui {

static juce::Point<int>& lastSize() { static juce::Point<int> size { Window::width, Window::height }; return size; }

//==============================================================================
VersionButton::VersionButton (BoardModel& m, int number) : Button ("Version " + juce::String (number + 1)), model_ (m), number_ (number)
{
    setMouseClickGrabsKeyboardFocus (false);
    onClick = [this] { model_.chooseVersion (number_); };
    update();
}

void VersionButton::update()
{
    const bool here = model_.version() == number_, used = model_.hasVersion (number_);
    if (getTitle().isNotEmpty() && here == here_ && used == used_) return;
    here_ = here;
    used_ = used;
    const auto name = "Version " + juce::String (number_ + 1);
    setTitle (name + (here_ ? ", heard now" : used_ ? "" : ", empty"));
    setHelpText (here_ ? name + " of this board is what you hear. Right-click to copy another one here"
                       : used_ ? name + " of this board. Click to hear it, right-click to copy another one here"
                               : name + " is empty. Click, and it begins as a copy of what you hear");
    repaint();
}

juce::PopupMenu VersionButton::menu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Version " + juce::String (number_ + 1));
    for (int i = 0; i < Versions::count; ++i)
        if (i != number_)
            m.addItem ("Copy version " + juce::String (i + 1) + " here", model_.hasVersion (i), false, [safe = SafePointer<VersionButton> (this), i] { if (safe != nullptr) safe->model_.copyVersion (i, safe->number_); });
    return m;
}

void VersionButton::showMenu()
{
    auto m = menu();
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withDeletionCheck (*this).withTargetComponent (this));
}

void VersionButton::paintButton (juce::Graphics& g, bool over, bool) { draw::version (g, getLocalBounds().toFloat(), number_ + 1, here_, used_, over, hasKeyboardFocus (false)); }

void VersionButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu(); else Button::mouseDown (e);
}

bool VersionButton::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress (juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0)) return Button::keyPressed (key);
    showMenu();
    return true;
}

//==============================================================================
Window::Window (juce::AudioProcessor& p, BoardModel& board, OwnFiles own, GuitarModel& guitar, Boards& ready) : AudioProcessorEditor (p), model_ (board), boards_ (ready), pedals_ (board, own),
    input_ (*board.parameters().getParameter ("input_gain"), "Input", 40, 56), output_ (*board.parameters().getParameter ("output_gain"), "Output", 48, 56),
    tunerButton_ (*board.parameters().getParameter ("tuner"), "Tuner"), tuner_ (guitar), boardsPanel_ (ready), inputPanel_ (guitar, *board.parameters().getParameter ("input_gain")),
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
    for (juce::Component* c : std::initializer_list<juce::Component*> { &undo_, &redo_, &previous_, &boardButton_, &next_ }) bar_.addAndMakeVisible (*c);
    for (int i = 0; i < Versions::count; ++i) bar_.addAndMakeVisible (*(versions_[static_cast<std::size_t> (i)] = std::make_unique<VersionButton> (model_, i)));
    for (juce::Component* c : std::initializer_list<juce::Component*> { &tunerButton_, &setInput_, &input_, &output_ }) bar_.addAndMakeVisible (*c);
    bar_.addMouseListener (&help_, true);
    stage_.addChildComponent (tuner_);
    stage_.addChildComponent (boardsPanel_);
    stage_.addChildComponent (inputPanel_);
    stage_.addChildComponent (notice_);
    notice_.onClosed = [this]
    {
        reach();
        if (! isShowing()) return;
        if (boardsPanel_.isVisible()) boardsPanel_.list().grabKeyboardFocus(); else if (tuner_.isVisible()) tuner_.grabKeyboardFocus(); else pedals_.grabKeyboardFocus();
    };

    undo_.setHelpText ("Undoes the last change of the board: a pedal moved, a ready board or a version");
    redo_.setHelpText ("Brings back what was undone");
    undo_.onClick = [this] { model_.undo(); };
    redo_.onClick = [this] { model_.redo(); };
    previous_.setHelpText ("Loads the ready board before this one");
    next_.setHelpText ("Loads the next ready board");
    previous_.onClick = [this] { boardsPanel_.step (-1); };
    next_.onClick = [this] { boardsPanel_.step (1); };
    const auto toggle = [this] { if (boardsPanel_.isVisible()) boardsPanel_.close(); else boardsPanel_.open(); };
    boardButton_.onClick = toggle;
    pedals_.start().chooseButton().onClick = toggle;
    boardsPanel_.onChange = [this] { update(); };
    boardsPanel_.onOpen = [this] (bool open)
    {
        if (open && tuner_.isVisible()) tuner_.onClose(); // or the boards would be silent
        if (open) inputPanel_.cancel();
        reach();
        boardButton_.setOpen (open);
        if (! open && boardButton_.isShowing()) boardButton_.grabKeyboardFocus();
        // Whoever began with a ready board hasn't seen the second line on the empty one again.
        if (! open && suggests_ && model_.order().count > 0)
        {
            pedals_.say ("One more thing: click Set input and strum hard, so that the pedals suit your guitar", 12);
            suggested();
        }
    };
    input_.setHelpText ("How loud your guitar goes in. No board changes it");
    output_.setHelpText ("How loud Poljin is");
    tunerButton_.setHelpText ("Shows the tuner and makes the output silent");
    tunerButton_.onClick = [this] { if (tunerButton_.getToggleState() && tuner_.isShowing()) tuner_.grabKeyboardFocus(); };
    tuner_.onClose = [this] { onTuner_.setValueAsCompleteGesture (0); };
    setInput_.setHelpText ("Listens to you play for five seconds and sets Input to suit your guitar");
    setInput_.onClick = pedals_.start().inputButton().onClick = [this] { setInput(); };
    suggests_ = juce::exactlyEqual (static_cast<float> (input_.getValue()), 0.0f) && ! remembered::has (remembered::setInput);
    pedals_.start().setSuggestsInput (suggests_);
    onTuner_.sendInitialUpdate();
    onBypass_.sendInitialUpdate();
    model_.addChangeListener (this);
    update();
    startTimerHz (3);

    const auto size = lastSize(); // before the limits below set their own
    setResizable (true, true);
    setResizeLimits (900, 560, width * 5 / 2, height * 5 / 2);
    setSize (size.x, size.y);
}

Window::~Window()
{
    model_.removeChangeListener (this);
    bar_.removeMouseListener (&help_);
    setLookAndFeel (nullptr);
}

void Window::reach()
{
    const bool under = boardsPanel_.isVisible() || notice_.isVisible();
    pedals_.setAccessible (! under);
    pedals_.setEnabled (! under);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &boardsPanel_, &tuner_, &inputPanel_ })
    {
        c->setAccessible (! notice_.isVisible());
        c->setEnabled (! notice_.isVisible());
    }
}

void Window::update()
{
    if (const auto news = model_.takeNews(); news.words.isNotEmpty())
    {
        inputPanel_.cancel();
        notice_.tell (news.title, news.words);
        reach();
        if (notice_.isShowing()) notice_.yesButton().grabKeyboardFocus();
    }
    const auto now = boards_.current();
    boardButton_.show (now);
    boardsPanel_.show (now);
    undo_.setEnabled (model_.canUndo());
    redo_.setEnabled (model_.canRedo());
    for (auto& v : versions_) v->update();
}

void Window::suggested()
{
    if (! std::exchange (suggests_, false)) return;
    remembered::keep (remembered::setInput);
    pedals_.start().setSuggestsInput (false);
}

void Window::setInput()
{
    if (inputPanel_.shows() == InputPanel::Shows::Listening) { inputPanel_.cancel(); return; }
    boardsPanel_.close();
    inputPanel_.start();
    suggested();
    if (inputPanel_.isShowing()) inputPanel_.grabKeyboardFocus();
}

/** Whoever turned it on: the button, the host, or a project that was saved with it. */
void Window::showTuner (bool on)
{
    if (on) { inputPanel_.cancel(); boardsPanel_.close(); }
    setInput_.setEnabled (! on);
    pedals_.setVisible (! on); // nobody can click, tab to or hear of what lies under the tuner
    tuner_.setVisible (on);
}

bool Window::keyPressed (const juce::KeyPress& key)
{
    const int command = juce::ModifierKeys::commandModifier;
    const bool back = key == juce::KeyPress ('z', command, 0), forth = key == juce::KeyPress ('y', command, 0) || key == juce::KeyPress ('z', command | juce::ModifierKeys::shiftModifier, 0);
    const bool escape = key == juce::KeyPress (juce::KeyPress::escapeKey);
    if (notice_.isVisible()) return notice_.keyPressed (key);
    if (tuner_.isVisible() || boardsPanel_.isVisible()) // the pedals lie under it
    {
        if (boardsPanel_.isVisible() && boardsPanel_.keyPressed (key)) return true;
        if (back || forth) { if (back) model_.undo(); else model_.redo(); return true; }
        if (escape && tuner_.isVisible()) { tuner_.onClose(); return true; }
        return false;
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
    boardsPanel_.setBounds (area);
    notice_.setBounds (area);

    // Left to right: what the board is, and then what belongs to the guitar. A wider window gives the room to the name and the levels.
    auto bar = bar_.getLocalBounds().reduced (24, 9);
    const int spare = juce::jmax (0, bar.getWidth() - (width - 48));
    bar.removeFromLeft (96);
    const auto next = [&bar] (juce::Component& c, int w, int gap) { c.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (gap); };
    next (undo_, 30, 2);
    next (redo_, 30, 12);
    next (previous_, 26, 2);
    next (boardButton_, 226 + juce::jmin (120, spare / 3), 2);
    next (next_, 26, 12);
    for (auto& v : versions_) next (*v, 25, v == versions_.back() ? 12 : 3);
    next (tunerButton_, tunerButton_.idealWidth(), 6);
    next (setInput_, setInput_.idealWidth(), 14);
    const int level = juce::jmin (270, (bar.getWidth() - 16) / 2);
    output_.setBounds (bar.removeFromRight (level));
    bar.removeFromRight (16);
    input_.setBounds (bar.removeFromRight (level));
    inputPanel_.setTopLeftPosition (setInput_.getX(), barHeight + 6);
}

} // namespace poljin::ui
