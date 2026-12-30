#include "Window.h"
#include "engine/Params.h"

namespace poljin::ui {

static juce::Point<int>& lastSize() { static juce::Point<int> size { Window::width, Window::height }; return size; }

class Window::Picker final : public juce::ComboBox
{
public:
    Picker (juce::RangedAudioParameter& p, ParamId id, CabinetModel* own)
        : own_ (own), attachment_ (p, [this] (float v) { setSelectedId (juce::roundToInt (v) + 1, juce::dontSendNotification); })
    {
        setTitle (p.getName (64));
        for (int i = 0; i < menuCount (id); ++i)
            if (menuReady (id, i)) addItem (text (menuName (id, i)), i + 1);
        if (own_ != nullptr)
        {
            addSeparator();
            addItem ("Load your own cabinet...", loadId);
        }
        onChange = [this]
        {
            if (getSelectedId() == loadId) { choose(); return; }
            if (getSelectedId() > 0) attachment_.setValueAsCompleteGesture (static_cast<float> (getSelectedId() - 1));
        };
        attachment_.sendInitialUpdate();
    }

private:
    static constexpr int loadId = 1000;

    void choose()
    {
        attachment_.sendInitialUpdate();
        chooser_ = std::make_unique<juce::FileChooser> ("Choose a cabinet recording (WAV)", juce::File(), "*.wav");
        chooser_->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = SafePointer<Picker> (this)] (const juce::FileChooser& c)
        {
            if (safe == nullptr || c.getResult() == juce::File()) return;
            if (const auto wrong = safe->own_->load (c.getResult()); wrong.isNotEmpty())
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("This cabinet can't be used").withMessage (wrong).withButton ("OK").withAssociatedComponent (safe.getComponent()), nullptr);
            else
                safe->attachment_.setValueAsCompleteGesture (static_cast<float> (menuCount (ParamId::CabModel) - 1));
        });
    }

    CabinetModel* own_;
    juce::ParameterAttachment attachment_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

Window::Window (juce::AudioProcessor& p, BoardModel& board, CabinetModel& own) : AudioProcessorEditor (p), pedals_ (board)
{
    setLookAndFeel (&look_);
    setOpaque (true);
    setTitle (p.getName());
    addAndMakeVisible (stage_);
    stage_.setInterceptsMouseClicks (false, true);
    stage_.addAndMakeVisible (bar_);
    stage_.addAndMakeVisible (pedals_);
    auto& state = board.parameters();
    controls_.push_back (std::make_unique<Picker> (*state.getParameter ("amp_model"), ParamId::AmpModel, nullptr));
    controls_.push_back (std::make_unique<Picker> (*state.getParameter ("cab_model"), ParamId::CabModel, &own));
    controls_.push_back (std::make_unique<LevelBar> (*state.getParameter ("input_gain")));
    controls_.push_back (std::make_unique<LevelBar> (*state.getParameter ("output_gain")));
    for (auto& c : controls_) bar_.addAndMakeVisible (*c);

    const auto size = lastSize(); // before the limits below set their own
    setResizable (true, true);
    setResizeLimits (900, 560, width * 5 / 2, height * 5 / 2);
    setSize (size.x, size.y);
}

Window::~Window() { setLookAndFeel (nullptr); }

void Window::resized()
{
    if (controls_.empty() || getWidth() < 1 || getHeight() < 1) return;
    lastSize() = { getWidth(), getHeight() };
    const float zoom = juce::jmin (static_cast<float> (getWidth()) / static_cast<float> (width), static_cast<float> (getHeight()) / static_cast<float> (height));
    stage_.setTransform (juce::AffineTransform::scale (zoom));
    stage_.setBounds (0, 0, juce::roundToInt (std::ceil (static_cast<float> (getWidth()) / zoom)), juce::roundToInt (std::ceil (static_cast<float> (getHeight()) / zoom)));
    auto area = stage_.getLocalBounds();
    bar_.setBounds (area.removeFromTop (barHeight));
    pedals_.setBounds (area);

    auto bar = bar_.getLocalBounds().reduced (24, 10);
    bar.removeFromLeft (130);
    for (std::size_t i = 0; i < 2; ++i) { controls_[i]->setBounds (bar.removeFromLeft (200)); bar.removeFromLeft (12); }
    for (std::size_t i = 4; i-- > 2;) { controls_[i]->setBounds (bar.removeFromRight (260)); bar.removeFromRight (20); }
}

void Window::Bar::paint (juce::Graphics& g)
{
    g.fillAll (colours::dusk);
    g.setColour (colours::line);
    g.fillRect (getLocalBounds().removeFromBottom (1));
    write (g, "POLJIN", getLocalBounds().toFloat().withTrimmedLeft (24.0f), font (17.0f, true).withExtraKerningFactor (0.18f), colours::frost);
}

} // namespace poljin::ui
