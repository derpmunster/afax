#include "MaisteriStrip.h"

namespace afax
{

namespace
{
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

MaisteriStrip::MaisteriStrip (AfaxProcessor& p, Masteri& m) : processor (p), maisteri (m), loudness (m)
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
    addAndMakeVisible (loudness);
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
    const auto rs = maisteri.getReferenceStatus();
    if (const auto text = rs.isNotEmpty() ? rs : juce::String ("No reference loaded"); text != refText)
    {
        refText = text;
        repaint (refArea);
    }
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
    loudness.setBounds (r);
}

void MaisteriStrip::paint (juce::Graphics& g)
{
    g.setColour (findColour (Theme::quietId));
    g.setFont (type::regular (type::label));
    g.drawFittedText ("Reference: " + refText, refArea, juce::Justification::centredLeft, 1, 0.9f);
}

} // namespace afax
