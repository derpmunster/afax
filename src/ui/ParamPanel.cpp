#include "ParamPanel.h"
#include "KnobSlider.h"

namespace afax
{

juce::String sentenceCase (const juce::String& name)
{
    auto words = juce::StringArray::fromTokens (name, " ", {});
    for (int k = 1; k < words.size(); ++k)
        if (words[k] != words[k].toUpperCase() && ! words[k].containsAnyOf ("0123456789"))
            words.set (k, words[k].substring (0, 1).toLowerCase() + words[k].substring (1));
    auto text = words.joinIntoString (" ");
    // "High-Pass" and "Low/Mid" too, but not "A/B" or "Soft-1".
    for (int k = 2; k < text.length() - 1; ++k)
        if ((text[k - 1] == '-' || text[k - 1] == '/') && juce::CharacterFunctions::isLowerCase (text[k - 2]) && juce::CharacterFunctions::isLowerCase (text[k + 1]))
            text = text.replaceSection (k, 1, text.substring (k, k + 1).toLowerCase());
    return text;
}

void ControlLabel::paint (juce::Graphics& g)
{
    g.setColour (findColour (Theme::quietId));
    g.setFont (type::medium (type::label));
    g.drawFittedText (text, getLocalBounds(), justification, 1, 0.9f);
}

ParamPanel::ParamPanel (juce::AudioProcessorValueTreeState& state, const Effect& effect, bool adv, const juce::String& mainControl, Picked picked)
    : advanced (adv)
{
    for (const auto& spec : effect.getUiParams())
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

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (choice->choices, 1);
            c->combo->setTitle (spec.label);
            c->cAtt = std::make_unique<ChoiceAttachment> (*choice, *c->combo, state.undoManager, [picked, id = spec.id] (int index) { return picked (id, index); });
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            c->toggle = std::make_unique<ParamButton> (label);
            c->toggle->setClickingTogglesState (true);
            c->toggle->getProperties().set (Theme::kind, "rocker");
            c->toggle->setTitle (spec.label);
            if (effect.getShown (spec.id) == Effect::itself)
                c->bAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, spec.id, *c->toggle);
            else
                c->toggle->onClick = [picked, id = spec.id, button = c->toggle.get()] { picked (id, button->getToggleState() ? 1 : 0); };
        }
        else
        {
            c->slider = std::make_unique<KnobSlider>();
            c->slider->setTitle (spec.label);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 88, Theme::valueHeight);
            c->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, spec.id, *c->slider);
        }

        c->isMain = spec.id == mainControl;
        c->label = std::make_unique<ControlLabel>();
        c->label->setText (sentenceCase (label));
        addAndMakeVisible (*c->label);
        c->main()->getProperties().set (paramIdProperty, spec.id);
        if (auto* tip = dynamic_cast<juce::SettableTooltipClient*> (c->main()))
            tip->setTooltip (spec.help);
        addAndMakeVisible (c->main());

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

    // No menu entry may be cut off: in Advanced, a menu with long entries gets two columns.
    for (auto& c : controls)
    {
        if (c->combo == nullptr)
            continue;
        const auto group = c->spec.group;
        const auto inGroup = std::count_if (controls.begin(), controls.end(), [&] (auto& other) { return other->spec.group == group; });
        const float cell = group.isEmpty() ? (float) cellWidth : juce::jmin ((float) cellWidth, 740.0f / (float) inGroup);
        float widest = 0.0f;
        for (int k = 0; k < c->combo->getNumItems(); ++k)
            widest = juce::jmax (widest, type::width (type::medium (type::value), c->combo->getItemText (k)));
        c->menuWidth = widest * 0.88f + (float) (2 * menuMargin + Theme::menuPadding);
        c->span = advanced && c->menuWidth > cell ? 2 : 1;
    }
    showOthers (effect);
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

void ParamPanel::showMovement (const Effect& effect)
{
    bool rearrange = false;
    for (auto& c : controls)
    {
        for (int i = 0; c->number < 0 && i < effect.getNumControls(); ++i)
            if (effect.getControlId (i) == c->spec.id)
                c->number = i;
        if (const bool used = c->number < 0 || effect.usesControl (c->number); used != c->used)
        {
            c->used = used;
            for (auto* part : { c->main(), (juce::Component*) c->label.get() })
            {
                part->setVisible (used || advanced);
                part->setAlpha (used ? 1.0f : 0.3f);
            }
            rearrange = rearrange || ! advanced;
        }
        if (c->slider == nullptr)
            continue;
        auto& marks = c->slider->getProperties();
        float value = 0.0f;
        const bool moved = c->number >= 0 && effect.getWorkingValue (c->number, value);
        const double now = c->slider->valueToProportionOfLength (juce::jlimit (c->slider->getMinimum(), c->slider->getMaximum(), (double) value));
        // Amount holds every control it knows, also those it leaves where they are.
        if (moved && std::abs (now - c->slider->valueToProportionOfLength (c->slider->getValue())) > 0.002)
        {
            if (std::abs (now - (double) marks.getWithDefault (Theme::movedTo, -1.0)) < 0.002)
                continue;
            marks.set (Theme::movedTo, now);
            c->slider->repaint();
        }
        else if (marks.remove (Theme::movedTo))
            c->slider->repaint();
    }
    if (rearrange)
        resized();
}

void ParamPanel::showOthers (const Effect& effect)
{
    for (auto& c : controls)
    {
        const int shown = c->slider == nullptr ? effect.getShown (c->spec.id) : Effect::itself;
        if (c->combo != nullptr && shown == Effect::none)
        {
            c->combo->setTextWhenNothingSelected ("Any");
            c->combo->setSelectedId (0, juce::dontSendNotification);
        }
        else if (c->combo != nullptr && c->combo->getSelectedId() == 0)
            c->cAtt->refresh();
        else if (c->toggle != nullptr && shown != Effect::itself)
            c->toggle->setToggleState (shown == 1, juce::dontSendNotification);
    }
}

void ParamPanel::paint (juce::Graphics& g)
{
    const auto ink = findColour (Theme::inkId), line = findColour (Theme::lineId);
    int lastTop = 0;
    for (size_t i = 0; i < groupLabelAreas.size(); ++i)
    {
        const auto r = groupLabelAreas[i];
        if (r.getY() > lastTop + 8) // a line between the rows, not above the first
        {
            g.setColour (line);
            g.fillRect (0, r.getY(), getWidth(), 1);
            lastTop = r.getY();
        }
        g.setColour (ink);
        g.setFont (type::semibold (type::label));
        g.drawFittedText (sentenceCase (groupLabels[i]), r.withTrimmedTop (rowPadding).withTrimmedRight (6), juce::Justification::topLeft, 3, 1.0f);
    }
}

void ParamPanel::layoutRow (const std::vector<Control*>& row, juce::Rectangle<int> area, const std::vector<float>& widths, float knob, float mainKnob)
{
    float x = (float) area.getX();
    for (size_t k = 0; k < row.size(); ++k)
    {
        auto* c = row[k];
        const float left = x;
        x += widths[k];
        auto cell = area.withLeft (juce::roundToInt (left)).withRight (juce::roundToInt (x));
        c->label->setBounds (cell.removeFromTop (labelHeight));
        const int middle = cell.getY() + (cell.getHeight() - Theme::valueHeight) / 2;
        if (c->combo)
            c->combo->setBounds (cell.reduced (menuMargin, 0).withHeight (30).withY (middle - 15));
        else
            c->main()->setBounds (cell);
        if (c->slider)
            c->slider->getProperties().set (Theme::knobSize, c->isMain ? mainKnob : knob);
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
            n += c->span;
    return n;
}

int ParamPanel::getContentHeight (int width) const
{
    if (! advanced)
        return 0;
    const int w = width;
    if (! groupOrder.empty())
        return (int) packGroups (w).size() * minGroupRow;
    return (int) gridRows (juce::jmax (1, w / cellWidth)).size() * minGridRow;
}

void ParamPanel::resized()
{
    groupLabelAreas.clear();
    groupLabels.clear();
    auto area = getLocalBounds();

    if (! advanced)
    {
        std::vector<Control*> all;
        for (auto& c : controls)
            if (c->used)
                all.push_back (c.get());
        const int n = (int) all.size();
        if (n == 0)
            return;
        const int rows = n > 8 ? 2 : 1, perRow = (n + rows - 1) / rows;
        const int rowH = juce::jmin (rows == 1 ? 154 : 104, area.getHeight() / rows);
        const float knob = juce::jmin (rows == 1 ? 88.0f : 60.0f, (float) (rowH - labelHeight - Theme::valueHeight - 4));
        const float mainKnob = rows == 1 ? juce::jmin (110.0f, (float) (rowH - labelHeight - Theme::valueHeight - 4)) : knob;
        // All columns are equally wide, except that a menu's column is as wide as its longest entry needs,
        // and the main control's is wider by as much as its knob is.
        std::vector<float> widths ((size_t) perRow, 0.0f);
        float room = (float) area.getWidth(), column = rows == 1 ? 136.0f : 142.0f;
        for (int i = 0; i < n; ++i)
        {
            widths[(size_t) (i % perRow)] = juce::jmax (widths[(size_t) (i % perRow)], all[(size_t) i]->menuWidth);
            room -= all[(size_t) i]->isMain ? mainKnob - knob : 0.0f;
        }
        for (int pass = 0; pass < perRow; ++pass)
        {
            float wide = 0.0f;
            int others = 0;
            for (float w : widths)
                if (w > column) wide += w; else ++others;
            column = juce::jmin (column, (room - wide) / (float) juce::jmax (1, others));
        }
        for (int c = 0; c < perRow; ++c)
            widths[(size_t) c] = juce::jmax (widths[(size_t) c], column);
        for (int i = 0; i < n; ++i)
            if (all[(size_t) i]->isMain)
                widths[(size_t) (i % perRow)] += mainKnob - knob;
        std::vector<std::vector<Control*>> lines;
        std::vector<int> heights;
        int total = 0;
        for (int r = 0; r < rows; ++r)
        {
            // A line of menus and switches needs less height than a line of knobs.
            lines.emplace_back (all.begin() + r * perRow, all.begin() + juce::jmin (n, (r + 1) * perRow));
            const bool knobs = std::any_of (lines.back().begin(), lines.back().end(), [] (auto* c) { return c->slider != nullptr; });
            heights.push_back (knobs ? rowH : juce::jmin (rowH, labelHeight + 36 + Theme::valueHeight));
            total += heights.back();
        }
        const int gap = rows == 1 ? 0 : juce::jlimit (0, 14, (area.getHeight() - total) / (rows - 1));
        area = area.withSizeKeepingCentre (area.getWidth(), total + gap * (rows - 1));
        for (int r = 0; r < rows; ++r)
        {
            layoutRow (lines[(size_t) r], area.removeFromTop (heights[(size_t) r]), widths, knob, mainKnob);
            area.removeFromTop (gap);
        }
        return;
    }

    if (! groupOrder.empty())
    {
        const auto lines = packGroups (area.getWidth());
        const int rowH = juce::jlimit (minGroupRow, maxGroupRow, area.getHeight() / juce::jmax (1, (int) lines.size()));
        const float knob = juce::jlimit (50.0f, 66.0f, (float) (rowH - rowPadding - labelHeight - Theme::valueHeight - 10));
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

                const int want = groupLabelWidth + groupSize (gi) * cellWidth;
                auto groupArea = lineArea.removeFromLeft (line.size() == 1 ? lineArea.getWidth() : juce::jmin (want, lineArea.getWidth()));
                lineArea.removeFromLeft (groupGap);
                groupLabelAreas.push_back (groupArea.removeFromLeft (groupLabelWidth));
                groupLabels.push_back (grp);
                const float cellW = juce::jmin ((float) cellWidth, (float) groupArea.getWidth() / (float) juce::jmax (1, groupSize (gi)));
                layoutRow (row, groupArea.withTrimmedTop (rowPadding).withTrimmedBottom (2), spanWidths (row, cellW), knob, knob);
            }
        }
        return;
    }

    const int cols = juce::jmax (1, area.getWidth() / cellWidth);
    const auto rows = gridRows (cols);
    const int rowH = juce::jlimit (minGridRow, maxGridRow, area.getHeight() / juce::jmax (1, (int) rows.size()));
    const float size = juce::jmin (rowH > 120 ? 68.0f : 50.0f, (float) (rowH - rowPadding - labelHeight - Theme::valueHeight - 4));
    for (const auto& row : rows)
    {
        auto rowArea = area.removeFromTop (rowH).withTrimmedTop (rowPadding);
        rowArea = rowArea.withHeight (juce::jmin (rowArea.getHeight(), labelHeight + juce::roundToInt (size) + 10 + Theme::valueHeight));
        layoutRow (row, rowArea, spanWidths (row, (float) area.getWidth() / (float) cols), size, size);
    }
}

std::vector<float> ParamPanel::spanWidths (const std::vector<Control*>& row, float column)
{
    std::vector<float> widths;
    for (auto* c : row)
        widths.push_back (column * (float) c->span);
    return widths;
}

std::vector<std::vector<ParamPanel::Control*>> ParamPanel::gridRows (int cols) const
{
    std::vector<std::vector<Control*>> rows;
    int used = cols;
    for (auto& c : controls)
    {
        if (used + c->span > cols)
        {
            rows.push_back ({});
            used = 0;
        }
        rows.back().push_back (c.get());
        used += c->span;
    }
    return rows;
}

} // namespace afax
