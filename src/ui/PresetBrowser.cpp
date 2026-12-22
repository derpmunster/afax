#include "PresetBrowser.h"

namespace afax
{

PresetBrowser::PresetBrowser (AfaxProcessor& p, EffectId id, PresetFilter& f) : processor (p), effect (id), filter (f)
{
    search.setTextToShowWhenEmpty ("Search presets", juce::Colours::grey);
    search.setTitle ("Search presets");
    search.setFont (type::regular (type::value));
    search.setIndents (8, 5);
    search.setText (filter.search, false);
    search.onTextChange = [this] { filter.search = search.getText(); filterChanged(); };
    search.addKeyListener (this);
    addAndMakeVisible (search);

    static const std::array<PresetPurpose, 5> order { PresetPurpose::none, PresetPurpose::transform, PresetPurpose::character,
                                                      PresetPurpose::fit, PresetPurpose::fix };
    static const std::array<const char*, 5> tips { "Every preset", "Turns the sound into something else", "Adds colour",
                                                   "Helps the sound sit in the mix", "Repairs a problem" };
    for (size_t i = 0; i < purposes.size(); ++i)
    {
        auto& b = purposes[i];
        b.setButtonText (i == 0 ? "All" : purposeName (order[i]));
        b.setTooltip (tips[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (1002);
        b.getProperties().set (Theme::kind, "segment");
        b.setToggleState (filter.purpose == order[i], juce::dontSendNotification);
        b.onClick = [this, i]
        {
            if (purposes[i].getToggleState() && filter.purpose != order[i])
            {
                filter.purpose = order[i];
                filterChanged();
            }
        };
        addAndMakeVisible (b);
    }

    source.setTitle ("Source");
    source.setTooltip ("Show presets for one instrument, genre or job");
    source.onChange = [this]
    {
        const int k = source.getSelectedId() - 2;
        filter.source = k >= 0 && k < sources.size() ? sources[k] : juce::String();
        filterChanged();
    };
    addAndMakeVisible (source);

    favourites.setClickingTogglesState (true);
    favourites.setTooltip ("Show only the presets you have starred. Favourites are shared by all your projects.");
    favourites.setToggleState (filter.favouritesOnly, juce::dontSendNotification);
    favourites.onClick = [this] { filter.favouritesOnly = favourites.getToggleState(); filterChanged(); };
    addAndMakeVisible (favourites);

    done.setTooltip ("Close the list and keep this preset (Esc)");
    done.onClick = [this] { close(); };
    addAndMakeVisible (done);

    list.setModel (this);
    list.setTitle ("Presets");
    list.setRowHeight (24);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.addKeyListener (this);
    addAndMakeVisible (list);

    refresh();
    processor.setAuditioning (true);
}

PresetBrowser::~PresetBrowser()
{
    processor.setAuditioning (false);
    list.setModel (nullptr);
}

void PresetBrowser::refresh()
{
    entries = processor.getPresets().getEntries (effect);

    sources.clear();
    for (const auto& c : presetCategories())
        for (const auto& e : entries)
            if (e.source == c)
            {
                sources.add (c);
                break;
            }
    source.clear (juce::dontSendNotification);
    source.addItem ("All sources", 1);
    source.addItemList (sources, 2);
    if (! sources.contains (filter.source))
        filter.source.clear();
    source.setSelectedId (filter.source.isEmpty() ? 1 : sources.indexOf (filter.source) + 2, juce::dontSendNotification);

    filterChanged();
}

void PresetBrowser::filterChanged()
{
    shown = filter.apply (entries);
    {
        const juce::ScopedValueSetter<bool> quiet (loadOnSelect, false);
        list.deselectAllRows();
        list.updateContent();
    }
    showCurrent();
    list.repaint();
    repaint();
}

void PresetBrowser::showCurrent()
{
    const juce::ScopedValueSetter<bool> quiet (loadOnSelect, false);
    const auto name = processor.getPresets().getCurrentName();
    for (int row = 0; row < (int) shown.size(); ++row)
        if (entries[(size_t) shown[(size_t) row]].name == name)
        {
            if (! list.isRowSelected (row))
                list.selectRow (row);
            return;
        }
    list.deselectAllRows();
}

void PresetBrowser::selectedRowsChanged (int row)
{
    if (loadOnSelect && row >= 0 && row < (int) shown.size())
        processor.getPresets().load (entries[(size_t) shown[(size_t) row]]);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) shown.size() || e.x >= starWidth)
        return;
    auto& entry = entries[(size_t) shown[(size_t) row]];
    if (processor.getPresets().toggleFavourite (effect, entry))
        entry.favourite = ! entry.favourite;
    if (onFavouritesChanged != nullptr)
        onFavouritesChanged();
    if (filter.favouritesOnly)
        filterChanged();
    else
        list.repaintRow (row);
}

juce::String PresetBrowser::getNameForRow (int row)
{
    return row >= 0 && row < (int) shown.size() ? entries[(size_t) shown[(size_t) row]].name : juce::String();
}

juce::String PresetBrowser::getTooltipForRow (int)
{
    return "Click to load. Click the star to keep it as a favourite.";
}

bool PresetBrowser::keyPressed (const juce::KeyPress& key, juce::Component* from)
{
    if (key == juce::KeyPress::escapeKey || (from == &search && key == juce::KeyPress::returnKey))
    {
        close();
        return true;
    }
    if (from == &search && (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey) && ! shown.empty())
    {
        // The arrows walk the list while you type.
        const int row = list.getSelectedRow(), n = (int) shown.size();
        const int next = row < 0 ? 0 : juce::jlimit (0, n - 1, row + (key == juce::KeyPress::downKey ? 1 : -1));
        list.selectRow (next);
        return true;
    }
    return false;
}

void PresetBrowser::close()
{
    if (onClose != nullptr)
        onClose(); // may delete this
}

void PresetBrowser::visibilityChanged()
{
    if (isShowing())
        search.grabKeyboardFocus();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) shown.size())
        return;
    const auto& e = entries[(size_t) shown[(size_t) row]];
    const auto text = findColour (Theme::inkId), quiet = findColour (Theme::quietId), signal = findColour (Theme::signalId);
    auto r = juce::Rectangle<int> (width, height);

    if (selected)
    {
        g.setColour (signal);
        g.fillRect (r);
    }
    else
    {
        g.setColour (findColour (Theme::lineId).withMultipliedAlpha (0.55f));
        g.fillRect (r.removeFromBottom (1));
    }
    const auto ink = selected ? findColour (Theme::onSignalId) : text;

    const auto star = r.removeFromLeft (starWidth).toFloat().getCentre();
    juce::Path p;
    p.addStar (star, 5, 3.2f, 7.5f);
    g.setColour (e.favourite ? (selected ? ink : signal) : selected ? ink : quiet);
    if (e.favourite)
        g.fillPath (p);
    else
        g.strokePath (p, juce::PathStrokeType (1.0f));

    const bool user = e.kind == PresetManager::Entry::Kind::user;
    g.setFont (type::regular (type::label));
    g.setColour (selected ? ink : quiet);
    r.removeFromRight (8);
    g.drawText (purposeName (e.purpose), r.removeFromRight (purposeWidth), juce::Justification::centredLeft);
    g.drawText (user ? (e.source.isEmpty() ? juce::String ("Yours") : "Yours, " + e.source) : e.source,
                r.removeFromRight (sourceWidth), juce::Justification::centredLeft);

    g.setColour (ink);
    g.setFont (type::medium (type::value));
    g.drawText (user || e.source.isEmpty() ? e.name : e.name.fromFirstOccurrenceOf (": ", false, false), r, juce::Justification::centredLeft);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (findColour (Theme::plateId));
    g.setColour (findColour (Theme::fieldId));
    g.fillRect (list.getBounds());
    g.setColour (findColour (Theme::quietId));
    g.setFont (type::regular (type::label));
    g.drawFittedText (juce::String (shown.size()) + (shown.size() == 1 ? " preset" : " presets") + ". Level Match is on while this list is open.",
                      hintArea, juce::Justification::centredRight, 1, 0.9f);
    if (shown.empty())
    {
        g.setColour (findColour (Theme::inkId));
        g.setFont (type::medium (type::value));
        g.drawText (filter.favouritesOnly ? "No favourites here yet. Click a star in the list to add one."
                                          : "Nothing matches. Clear the search or pick All.",
                    list.getBounds(), juce::Justification::centred);
    }
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (24, 8);
    auto top = r.removeFromTop (30);
    done.setBounds (top.removeFromRight (72));
    top.removeFromRight (16);
    favourites.setBounds (top.removeFromRight (96));
    top.removeFromRight (16);
    source.setBounds (top.removeFromRight (180));
    top.removeFromRight (8);
    search.setBounds (top);

    r.removeFromTop (8);
    auto row = r.removeFromTop (28);
    for (size_t i = 0; i < purposes.size(); ++i)
    {
        purposes[i].setBounds (row.removeFromLeft (i == 0 ? 52 : 88));
        row.removeFromLeft (2);
    }
    row.removeFromLeft (16);
    hintArea = row;
    r.removeFromTop (8);
    list.setBounds (r.withHeight (r.getHeight() / list.getRowHeight() * list.getRowHeight())); // whole rows only
}

} // namespace afax
