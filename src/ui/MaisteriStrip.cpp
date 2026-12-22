#include "MaisteriStrip.h"

namespace afax
{

namespace
{
    juce::String lufs (float v) { return v > -69.0f ? juce::String (v, 1) : juce::String ("--"); }

    /** The Assistant's suggestions as tick boxes, with Apply and Dismiss. */
    class SuggestionList final : public juce::Component
    {
    public:
        SuggestionList (AfaxProcessor& p, Masteri& m) : processor (p), maisteri (m)
        {
            // Hidden helper values (a band's frequency, Q...) travel with the next visible line.
            Item item;
            for (const auto& s : maisteri.getSuggestions())
            {
                item.values.push_back (s);
                if (s.text.isNotEmpty())
                {
                    item.button = std::make_unique<juce::ToggleButton> (s.text);
                    item.button->setToggleState (true, juce::dontSendNotification);
                    addAndMakeVisible (*item.button);
                    items.push_back (std::move (item));
                    item = {};
                }
            }
            apply.onClick = [this] { applySelected(); };
            dismiss.onClick = [this]
            {
                maisteri.clearSuggestions();
                close();
            };
            addAndMakeVisible (apply);
            addAndMakeVisible (dismiss);
            setSize (560, 40 + 30 * (int) items.size() + 44);
        }

        void paint (juce::Graphics& g) override
        {
            g.setColour (findColour (Theme::inkId));
            g.setFont (type::semibold (type::value));
            g.drawText ("The Assistant suggests (untick what you don't want):", getLocalBounds().reduced (12, 8).removeFromTop (22),
                        juce::Justification::left);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (12, 8);
            r.removeFromTop (30);
            for (auto& it : items)
                it.button->setBounds (r.removeFromTop (30));
            auto buttons = r.removeFromBottom (32);
            dismiss.setBounds (buttons.removeFromRight (110));
            buttons.removeFromRight (8);
            apply.setBounds (buttons.removeFromRight (150));
        }

    private:
        struct Item
        {
            std::vector<Masteri::Suggestion> values;
            std::unique_ptr<juce::ToggleButton> button;
        };

        void applySelected()
        {
            bool appliedLoudness = false;
            {
                UndoHistory::ScopedGroup group (processor.getUndo(), "Assistant");
                for (auto& it : items)
                    if (it.button->getToggleState())
                        for (const auto& v : it.values)
                            if (auto* prm = processor.getState().getParameter (maisteri.paramId (v.param)))
                            {
                                UndoHistory::setAsGesture (*prm, prm->convertTo0to1 (v.value));
                                appliedLoudness = appliedLoudness || v.param == "loudness";
                            }
            }
            if (appliedLoudness)
                maisteri.startLoudnessTrim();
            maisteri.clearSuggestions();
            close();
        }

        void close()
        {
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                box->dismiss();
        }

        AfaxProcessor& processor;
        Masteri& maisteri;
        std::vector<Item> items;
        juce::TextButton apply { "Apply selected" }, dismiss { "Dismiss" };
    };
} // namespace

MaisteriStrip::MaisteriStrip (AfaxProcessor& p, Masteri& m) : processor (p), maisteri (m)
{
    loadButton.setTooltip ("Load a finished track to compare against (WAV, AIFF, FLAC, MP3, Ogg). Turn on Reference to hear it at your master's loudness.");
    clearButton.setTooltip ("Remove the reference track");
    suggestButton.setTooltip ("Turn on Assistant and play the loudest part of the song; its suggestions appear here.");
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose a reference track", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile())
                                      maisteri.loadReference (f);
                              });
    };
    clearButton.onClick = [this] { maisteri.clearReference(); };
    suggestButton.onClick = [this] { showSuggestions(); };
    for (auto* b : { &loadButton, &clearButton, &suggestButton })
        addAndMakeVisible (*b);
    startTimerHz (10);
    timerCallback();
}

MaisteriStrip::~MaisteriStrip() { stopTimer(); }

void MaisteriStrip::showSuggestions()
{
    if (maisteri.getSuggestions().empty())
        return;
    auto list = std::make_unique<SuggestionList> (processor, maisteri);
    juce::CallOutBox::launchAsynchronously (std::move (list), suggestButton.getScreenBounds(), nullptr);
}

void MaisteriStrip::timerCallback()
{
    const auto m = maisteri.getMeters();
    figures = { lufs (m.integrated), lufs (m.shortTerm), lufs (m.momentary), m.haveLra ? juce::String (m.lra, 1) : juce::String ("--"),
                m.truePeak > -99.0f ? juce::String (m.truePeak, 1) : juce::String ("--"),
                m.plr > 0.0f ? juce::String (m.plr, 1) : juce::String ("--"), juce::String (m.correlation, 2) };
    const auto warn = maisteri.codecWarning();
    warning = warn.isNotEmpty();
    noteLine = warning ? warn : maisteri.playbackNote();
    const auto rs = maisteri.getReferenceStatus();
    refText = rs.isNotEmpty() ? rs : juce::String ("No reference loaded");
    clearButton.setEnabled (rs.isNotEmpty());

    const int rev = maisteri.getSuggestionRevision();
    if (rev != shownRevision)
    {
        shownRevision = rev;
        const int n = (int) std::count_if (maisteri.getSuggestions().begin(), maisteri.getSuggestions().end(),
                                           [] (const Masteri::Suggestion& s) { return s.text.isNotEmpty(); });
        suggestButton.setButtonText (n > 0 ? "Review " + juce::String (n) + " suggestions" : "Assistant");
        suggestButton.setEnabled (n > 0);
    }
    repaint (meterArea.getUnion (refArea));
}

void MaisteriStrip::resized()
{
    auto r = getLocalBounds();
    auto left = r.removeFromLeft (328);
    auto top = left.removeFromTop (26);
    loadButton.setBounds (top.removeFromLeft (108));
    top.removeFromLeft (4);
    clearButton.setBounds (top.removeFromLeft (50));
    top.removeFromLeft (12);
    suggestButton.setBounds (top);
    refArea = left;
    r.removeFromLeft (20);
    meterArea = r;
}

void MaisteriStrip::paint (juce::Graphics& g)
{
    const auto ink = findColour (Theme::inkId), quiet = findColour (Theme::quietId);
    g.setColour (quiet);
    g.setFont (type::regular (type::label));
    g.drawFittedText ("Reference: " + refText, refArea, juce::Justification::centredLeft, 1, 0.9f);

    // Seven figures in seven columns, each under its name.
    static const std::array<const char*, 7> names { "Integrated", "Short term", "Momentary", "Range", "True peak", "Peak/loud.", "Correlation" };
    auto r = meterArea;
    auto nameRow = r.removeFromTop (13), figureRow = r.removeFromTop (18);
    const int w = meterArea.getWidth() / (int) names.size();
    for (size_t k = 0; k < names.size(); ++k)
    {
        g.setColour (quiet);
        g.setFont (type::regular (type::small));
        g.drawText (names[k], nameRow.removeFromLeft (w), juce::Justification::centredLeft);
        g.setColour (ink);
        g.setFont (type::medium (type::value));
        g.drawText (figures[(int) k], figureRow.removeFromLeft (w), juce::Justification::centredLeft);
    }
    g.setColour (warning ? ink : quiet);
    g.setFont (warning ? type::semibold (type::label) : type::regular (type::label));
    g.drawFittedText (noteLine, r, juce::Justification::centredLeft, 1, 0.9f);
}

void MaisteriStrip::mouseDown (const juce::MouseEvent& e)
{
    if (meterArea.contains (e.getPosition()))
        maisteri.requestMeterReset(); // click the meter to start measuring afresh
}

} // namespace afax
