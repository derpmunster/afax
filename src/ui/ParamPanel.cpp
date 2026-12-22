#include "ParamPanel.h"
#include "KnobSlider.h"

namespace afax
{

void Nameplate::paint (juce::Graphics& g)
{
    // Jersey nameplate: a team-coloured bar with bold uppercase lettering.
    auto r = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
    const auto fill = findColour (juce::Slider::rotarySliderFillColourId);
    g.setColour (fill.withAlpha (0.85f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (fill.contrasting (0.9f));
    g.setFont (juce::FontOptions (juce::jmin (13.0f, r.getHeight() * 0.72f), juce::Font::bold));
    g.drawFittedText (text.toUpperCase(), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

ParamPanel::ParamPanel (juce::AudioProcessorValueTreeState& state, const std::vector<ParamSpec>& specs, bool adv)
    : advanced (adv)
{
    for (const auto& spec : specs)
    {
        if (! advanced && ! spec.simple)
            continue;
        auto* param = state.getParameter (spec.id);
        if (param == nullptr)
            continue;

        auto c = std::make_unique<Control>();
        c->spec = spec;
        juce::String label = spec.label;
        // In grouped rows the group name already says "Band 3"; drop the "B3 " prefix.
        if (advanced && spec.group.isNotEmpty() && label.length() > 3 && label[0] == 'B' && juce::CharacterFunctions::isDigit (label[1]) && label[2] == ' ')
            label = label.substring (3);

        if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr)
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (param->getAllValueStrings(), 1);
            c->combo->setTitle (spec.label);
            c->cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, spec.id, *c->combo);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            c->toggle = std::make_unique<ParamButton> (label);
            c->toggle->setClickingTogglesState (true);
            c->toggle->setTitle (spec.label);
            c->bAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, spec.id, *c->toggle);
        }
        else
        {
            c->slider = std::make_unique<KnobSlider>();
            c->slider->setTitle (spec.label);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
            c->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, spec.id, *c->slider);
        }

        c->label = std::make_unique<Nameplate>();
        c->label->setText (label);
        addAndMakeVisible (*c->label);
        c->main()->getProperties().set (paramIdProperty, spec.id);
        if (auto* tip = dynamic_cast<juce::SettableTooltipClient*> (c->main()))
            tip->setTooltip (spec.help);
        addAndMakeVisible (c->main());
        if (c->toggle)
            c->label->setVisible (false); // the button carries its own text

        if (advanced && spec.group.isNotEmpty() && std::find (groupOrder.begin(), groupOrder.end(), spec.group) == groupOrder.end())
            groupOrder.push_back (spec.group);

        controls.push_back (std::move (c));
    }

    // Any ungrouped controls get their own "Main" row at the top.
    if (advanced && ! groupOrder.empty())
    {
        bool anyUngrouped = false;
        for (auto& c : controls)
            if (c->spec.group.isEmpty())
            {
                c->spec.group = "Main";
                anyUngrouped = true;
            }
        if (anyUngrouped && std::find (groupOrder.begin(), groupOrder.end(), juce::String ("Main")) == groupOrder.end())
            groupOrder.insert (groupOrder.begin(), "Main");
    }
}

ParamPanel::~ParamPanel()
{
    for (auto& c : controls)
    {
        c->sAtt.reset();
        c->cAtt.reset();
        c->bAtt.reset();
    }
}

void ParamPanel::paint (juce::Graphics& g)
{
    const auto text = findColour (juce::Label::textColourId);
    const auto line = findColour (juce::Slider::rotarySliderFillColourId);
    for (size_t i = 0; i < groupLabelAreas.size(); ++i)
    {
        auto r = groupLabelAreas[i];
        // Row header styled like a blue-line marking.
        g.setColour (line.withAlpha (0.25f));
        g.fillRect (r.withWidth (4).translated (r.getWidth() - 8, 6).withHeight (r.getHeight() - 12));
        g.setColour (text.withAlpha (0.9f));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawFittedText (groupLabels[i].toUpperCase(), r.withTrimmedRight (12), juce::Justification::centredLeft, 2);
    }
}

void ParamPanel::layoutRow (std::vector<Control*>& row, juce::Rectangle<int> area, int cellW, bool big)
{
    const int total = cellW * (int) row.size();
    auto r = area.withSizeKeepingCentre (juce::jmin (area.getWidth(), total), area.getHeight());
    const int labelH = big ? 20 : 17;
    for (auto* c : row)
    {
        auto cell = r.removeFromLeft (cellW).reduced (big ? 6 : 3, 2);
        if (c->toggle)
        {
            c->toggle->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), big ? 34 : 26));
            continue;
        }
        c->label->setBounds (cell.removeFromTop (labelH));
        if (c->combo)
            c->combo->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), big ? 30 : 24).withY (cell.getY() + (big ? 14 : 8)));
        else
            c->slider->setBounds (cell);
    }
}

std::vector<std::vector<size_t>> ParamPanel::packGroups (int width) const
{
    // Small groups share a line (e.g. "Crossovers" beside "Low band"); big ones get their own.
    std::vector<std::vector<size_t>> lines;
    int used = 0;
    for (size_t gi = 0; gi < groupOrder.size(); ++gi)
    {
        const int need = groupLabelWidth + groupSize (gi) * cellWidth + groupGap;
        if (lines.empty() || used + need > width)
        {
            lines.push_back ({});
            used = 0;
        }
        lines.back().push_back (gi);
        used += need;
    }
    return lines;
}

int ParamPanel::groupSize (size_t gi) const
{
    int n = 0;
    for (auto& c : controls)
        if (c->spec.group == groupOrder[gi])
            ++n;
    return n;
}

int ParamPanel::getContentHeight (int width) const
{
    if (! advanced)
        return 0;
    const int w = width - 16;
    if (! groupOrder.empty())
        return (int) packGroups (w).size() * minGroupRow + 8;
    const int cols = juce::jmax (1, w / cellWidth);
    return ((int) controls.size() + cols - 1) / cols * minGridRow + 8;
}

void ParamPanel::resized()
{
    groupLabelAreas.clear();
    groupLabels.clear();
    auto area = getLocalBounds().reduced (8, 4);

    if (! advanced)
    {
        std::vector<Control*> all;
        for (auto& c : controls)
            all.push_back (c.get());
        const int rows = all.size() > 7 ? 2 : 1;
        const int perRow = ((int) all.size() + rows - 1) / rows;
        const int rowH = juce::jmin (150, area.getHeight() / rows);
        const int cellW = juce::jmin (130, area.getWidth() / juce::jmax (1, perRow));
        auto rowsArea = area.withSizeKeepingCentre (area.getWidth(), rowH * rows);
        for (int r = 0; r < rows; ++r)
        {
            std::vector<Control*> row (all.begin() + r * perRow, all.begin() + juce::jmin ((int) all.size(), (r + 1) * perRow));
            layoutRow (row, rowsArea.removeFromTop (rowH), cellW, true);
        }
        return;
    }

    if (! groupOrder.empty())
    {
        const auto lines = packGroups (area.getWidth());
        const int rowH = juce::jlimit (minGroupRow, maxGroupRow, area.getHeight() / juce::jmax (1, (int) lines.size()));
        for (const auto& line : lines)
        {
            auto lineArea = area.removeFromTop (rowH);
            for (auto gi : line)
            {
                const auto& grp = groupOrder[gi];
                std::vector<Control*> row;
                for (auto& c : controls)
                    if (c->spec.group == grp)
                        row.push_back (c.get());

                const int want = groupLabelWidth + (int) row.size() * cellWidth;
                auto groupArea = lineArea.removeFromLeft (line.size() == 1 ? lineArea.getWidth() : juce::jmin (want, lineArea.getWidth()));
                lineArea.removeFromLeft (groupGap);
                groupLabelAreas.push_back (groupArea.removeFromLeft (groupLabelWidth));
                groupLabels.push_back (grp);
                const int cellW = juce::jmin (cellWidth, groupArea.getWidth() / juce::jmax (1, (int) row.size()));
                layoutRow (row, groupArea.withWidth (cellW * (int) row.size()), cellW, false);
            }
        }
        return;
    }

    const int cols = juce::jmax (1, area.getWidth() / cellWidth);
    const int cellW = area.getWidth() / cols;
    const int rows = ((int) controls.size() + cols - 1) / cols;
    const int rowH = juce::jlimit (minGridRow, maxGridRow, area.getHeight() / juce::jmax (1, rows));
    for (size_t i = 0; i < controls.size(); i += (size_t) cols)
    {
        std::vector<Control*> row;
        for (size_t k = i; k < std::min (controls.size(), i + (size_t) cols); ++k)
            row.push_back (controls[k].get());
        auto rowArea = area.removeFromTop (rowH);
        layoutRow (row, rowArea.withWidth (cellW * (int) row.size()), cellW, rowH > 120);
    }
}

} // namespace afax
