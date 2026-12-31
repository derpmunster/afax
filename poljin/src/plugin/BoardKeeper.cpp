#include "BoardKeeper.h"
#include "space/Space.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace poljin {

static_assert (kNumPedals <= 64); // the bits of stands_

static float plainOf (const juce::RangedAudioParameter& p) { return p.convertFrom0to1 (static_cast<const juce::AudioProcessorParameter&> (p).getValue()); }

/** As a file keeps it: without the last bits that a host's 0 to 1 leaves behind. */
static float rounded (float v) { return static_cast<float> (std::round (static_cast<double> (v) * 1.0e5) / 1.0e5); }

BoardKeeper::BoardKeeper (EngineKeeper& e, juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s) : engine_ (e), processor_ (p), parameters_ (s)
{
    for (const auto& one : paramTable())
    {
        const juce::String id (std::string (one.id));
        const int quick = one.param >= ParamId::QuickDrive ? static_cast<int> (one.param) - static_cast<int> (ParamId::QuickDrive) : -1;
        if (quick >= 0) quickKnobs_[static_cast<std::size_t> (quick)] = parameters_.getRawParameterValue (id);
        if (! keptByBoards (one.id))
            touched_.push_back ({ parameters_.getParameter (id), std::string (one.id), one.def, -1, one.kind == ParamInfo::Kind::Menu ? menuCount (one.param) : 0, quick });
    }
    for (const auto& one : pedalParams())
    {
        const auto pedal = static_cast<std::size_t> (one.pedal.index());
        const auto* value = parameters_.getRawParameterValue (juce::String (one.id));
        jassert (value != nullptr);
        if (one.kind == PedalParam::Kind::On) on_[pedal] = value;
        else
        {
            auto& setting = settings_[pedal][static_cast<std::size_t> (one.slot)];
            setting.value = value;
            setting.info = &one;
        }
        const int places = one.kind == PedalParam::Kind::Menu ? pedalInfo (one.pedal.type).menus[static_cast<std::size_t> (one.slot - kMaxKnobs)].count : 0;
        touched_.push_back ({ parameters_.getParameter (juce::String (one.id)), one.id, one.def, one.pedal.index(), places, -1 });
    }
}

double BoardKeeper::tailSeconds() const noexcept
{
    double longest = 0;
    const auto stands = stands_.load();
    QuickPlan::Amounts quick;
    for (std::size_t q = 0; q < quick.size(); ++q) quick[q] = quickKnobs_[q]->load();
    for (std::size_t pedal = 0; pedal < settings_.size(); ++pedal)
    {
        if ((stands >> pedal & 1) == 0 || on_[pedal] == nullptr || on_[pedal]->load() < 0.5f) continue;
        std::array<float, static_cast<std::size_t> (kPedalSlots)> set {};
        for (std::size_t k = 0; k < set.size(); ++k)
            if (const auto& one = settings_[pedal][k]; one.value != nullptr)
            {
                QuickPlan::Amounts amounts;
                for (std::size_t q = 0; q < amounts.size(); ++q) amounts[q] = one.amounts[q].load();
                set[k] = quickValue (one.info->normalized (one.value->load()), amounts, quick);
            }
        longest = std::max (longest, poljin::tailSeconds (static_cast<PedalType> (pedal / kPedalCopies), set));
    }
    return longest;
}

//==============================================================================
/** With the lock held. */
void BoardKeeper::remember()
{
    if (undo_.size() == maxSteps) undo_.erase (undo_.begin());
    undo_.push_back ({ now_, {} });
    redo_.clear();
}

bool BoardKeeper::setOrder (const BoardOrder& wanted)
{
    if (! isValid (wanted)) return false;
    {
        const std::scoped_lock l (lock_);
        const auto next = tidy (wanted);
        if (next == now_.order) return true;
        remember();
        play ({ next, now_.quick });
    }
    tellEveryone();
    return true;
}

bool BoardKeeper::setQuick (const std::optional<QuickMap>& wanted)
{
    std::string why;
    if (wanted && ! isValid (*wanted, why)) return false;
    {
        const std::scoped_lock l (lock_);
        if (wanted == now_.quick) return true;
        remember();
        play ({ now_.order, wanted });
    }
    tellEveryone();
    return true;
}

void BoardKeeper::step (std::vector<Step>& from, std::vector<Step>& to)
{
    std::optional<Everything> all;
    const EngineKeeper::Hold hold (engine_);
    {
        const std::scoped_lock l (lock_);
        if (from.empty()) return;
        auto next = std::move (from.back());
        from.pop_back();
        to.push_back ({ now_, {} });
        if (next.all) to.back().all = Everything { next.all->values.empty() ? std::vector<float>() : values(), ready_, versions_ };
        all = std::move (next.all);
        if (all) { ready_ = all->ready; versions_ = all->versions; }
        if (all && ! all->values.empty()) take (next.board);
        else                              play (next.board);
    }
    if (all && ! all->values.empty())
    {
        setValues (all->values);
        playAll();
    }
    tellEveryone();
}

/** With the lock held. */
void BoardKeeper::play (const Board& next)
{
    take (next);
    engine_.change ([&] (Engine& e) { e.setBoard (next.order, next.quick); });
}

void BoardKeeper::playAll()
{
    Settings settings;
    std::size_t at = 0; // in the order in which the constructor put them there
    for (const auto& p : paramTable()) if (! keptByBoards (p.id)) settings.params[static_cast<std::size_t> (p.param)] = plainOf (*touched_[at++].parameter);
    for (auto& v : settings.pedals) v = plainOf (*touched_[at++].parameter);
    const std::scoped_lock l (lock_);
    engine_.change ([&] (Engine& e) { e.load (now_.order, now_.quick, settings); });
}

/** With the lock held. All but the sound of it. */
void BoardKeeper::take (const Board& next)
{
    now_ = next;
    std::uint64_t stands = 0;
    for (int i = 0; i < next.order.count; ++i)
        if (const auto id = next.order.pedals[static_cast<std::size_t> (i)]; pedalInfo (id.type).tail) stands |= std::uint64_t { 1 } << id.index();
    const auto plan = quickPlan (next.quick.value_or (usualQuick (next.order)), next.order);
    for (std::size_t pedal = 0; pedal < settings_.size(); ++pedal)
        for (std::size_t k = 0; k < settings_[pedal].size(); ++k)
        {
            const int t = plan.ofPedal[pedal][k];
            for (std::size_t q = 0; q < static_cast<std::size_t> (kNumQuick); ++q)
                settings_[pedal][k].amounts[q] = t < 0 ? 0.0f : plan.targets[static_cast<std::size_t> (t)].amounts[q];
        }
    stands_ = stands;
}

//============================================================================== ready boards
std::vector<float> BoardKeeper::values() const
{
    std::vector<float> out;
    out.reserve (touched_.size());
    for (const auto& t : touched_) out.push_back (static_cast<const juce::AudioProcessorParameter*> (t.parameter)->getValue());
    return out;
}

/** 0 to 1, as values() gave them. Never with the lock held, because a host may ask for the project in between. What stays as it is isn't
    touched, and what changes is a whole gesture, as if a hand had turned it. */
void BoardKeeper::setValues (const std::vector<float>& wanted)
{
    for (std::size_t i = 0; i < touched_.size(); ++i)
    {
        auto& p = *touched_[i].parameter;
        if (juce::exactlyEqual (static_cast<juce::AudioProcessorParameter&> (p).getValue(), wanted[i])) continue;
        p.beginChangeGesture();
        p.setValueNotifyingHost (wanted[i]);
        p.endChangeGesture();
    }
}

void BoardKeeper::setReady (std::shared_ptr<const Ready> r)
{
    {
        const std::scoped_lock l (lock_);
        ready_ = std::move (r);
    }
    tellEveryone();
}

BoardFile BoardKeeper::capture (bool quickWorkedIn) const
{
    BoardFile out;
    {
        const std::scoped_lock l (lock_);
        out.order = now_.order;
        out.quick = now_.quick;
    }
    const auto plan = quickPlan (out.quick.value_or (usualQuick (out.order)), out.order);
    QuickPlan::Amounts quick;
    for (std::size_t q = 0; q < quick.size(); ++q) quick[q] = quickKnobs_[q]->load();
    std::uint64_t stands = 0;
    for (int i = 0; i < out.order.count; ++i) stands |= std::uint64_t { 1 } << out.order.pedals[static_cast<std::size_t> (i)].index();
    for (const auto& t : touched_)
    {
        if ((t.pedal >= 0 && (stands >> t.pedal & 1) == 0) || (t.quick >= 0 && quickWorkedIn)) continue;
        float v = plainOf (*t.parameter);
        if (t.places > 0) v = std::min (std::round (v), static_cast<float> (t.places - 1)); // the engine takes the last one, too
        else if (quickWorkedIn)
            for (const auto& target : plan.targets)
                if (target.pedal >= 0 ? target.pedal == t.pedal && pedalParams()[static_cast<std::size_t> (findPedalParam (t.id))].slot == target.slot
                                      : t.pedal < 0 && paramInfo (target.param).id == t.id) v = quickValue (v, target.amounts, quick);
        if (v = rounded (v); ! juce::exactlyEqual (v, t.def)) out.values.emplace_back (t.id, v);
    }
    return out;
}

void BoardKeeper::put (const BoardFile& file, bool quickToo, std::shared_ptr<const Versions> versions)
{
    const EngineKeeper::Hold hold (engine_);
    auto before = Everything { values(), {}, {} };
    std::vector<float> wanted;
    for (const auto& t : touched_)
    {
        const auto at = std::find_if (file.values.begin(), file.values.end(), [&] (const auto& v) { return v.first == t.id; });
        wanted.push_back (t.parameter->convertTo0to1 (at != file.values.end() && (t.quick < 0 || quickToo) ? at->second : t.def));
    }
    {
        const std::scoped_lock l (lock_);
        before.ready = ready_;
        before.versions = versions_;
        if (versions != nullptr) versions_ = std::move (versions);
        remember();
        undo_.back().all = std::move (before);
        take ({ tidy (file.order), file.quick });
    }
    setValues (wanted);
    playAll();
}

void BoardKeeper::load (const BoardFile& file, bool own)
{
    put (file, false, {});
    auto as = capture (false);
    as.name = file.name;
    as.category = file.category;
    as.tags = file.tags;
    as.use = file.use;
    setReady (std::make_shared<const Ready> (Ready { std::move (as), own }));
}

//============================================================================== versions
void BoardKeeper::chooseVersion (int to)
{
    if (to == version() || ! juce::isPositiveAndBelow (to, Versions::count)) return;
    auto here = heard();
    auto next = std::make_shared<Versions> (*versions());
    next->kept[static_cast<std::size_t> (next->now)] = here;
    next->now = to;
    const auto there = std::exchange (next->kept[static_cast<std::size_t> (to)], {}).value_or (std::move (here)); // an empty one is a copy
    put (there.board, true, std::move (next));
    setReady (there.ready);
}

void BoardKeeper::copyVersion (int from, int to)
{
    if (from == to || ! juce::isPositiveAndBelow (from, Versions::count) || ! juce::isPositiveAndBelow (to, Versions::count) || ! hasVersion (from)) return;
    if (to == version())
    {
        const auto there = *versions()->kept[static_cast<std::size_t> (from)];
        put (there.board, true, {});
        setReady (there.ready);
        return;
    }
    auto next = std::make_shared<Versions> (*versions());
    next->kept[static_cast<std::size_t> (to)] = from == version() ? heard() : *next->kept[static_cast<std::size_t> (from)];
    {
        const std::scoped_lock l (lock_);
        remember();
        undo_.back().all = Everything { {}, ready_, versions_ };
        versions_ = std::move (next);
    }
    tellEveryone();
}

//==============================================================================
void BoardKeeper::save (juce::ValueTree& state) const
{
    const std::scoped_lock l (lock_);
    state.setProperty ("board", juce::String (boardText (now_.order)), nullptr);
    const auto keep = [&] (const char* name, bool is, const std::string& text)
    {
        if (is) state.setProperty (name, juce::String::fromUTF8 (text.c_str()), nullptr);
        else    state.removeProperty (name, nullptr);
    };
    keep ("quick", now_.quick.has_value(), now_.quick ? quickText (*now_.quick) : std::string());
    saveReady (state, "ready", ready_.get());
    versions_->save (state);
}

void BoardKeeper::load (const juce::ValueTree& state)
{
    std::string why;
    const auto text = [&] (const char* name) { return state.getProperty (name).toString().toStdString(); };
    Board next;
    next.order = parseBoard (text ("board"), why).value_or (BoardOrder {});
    if (state.hasProperty ("quick")) next.quick = parseQuick (text ("quick"), why);
    auto ready = loadReady (state, "ready");
    auto versions = std::make_shared<const Versions> (Versions::load (state));
    {
        const std::scoped_lock l (lock_);
        undo_.clear();
        redo_.clear();
        ready_ = std::move (ready);
        versions_ = std::move (versions);
        take (next);
    }
    playAll();
    sendChangeMessage();
}

} // namespace poljin
