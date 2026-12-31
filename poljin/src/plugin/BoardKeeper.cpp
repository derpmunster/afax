#include "BoardKeeper.h"
#include "space/Space.h"

namespace poljin {

static_assert (kNumPedals <= 64); // the bits of stands_

BoardKeeper::BoardKeeper (EngineKeeper& e, juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s) : engine_ (e), processor_ (p), parameters_ (s)
{
    for (const auto& one : pedalParams())
    {
        const auto pedal = static_cast<std::size_t> (one.pedal.index());
        const auto* value = parameters_.getRawParameterValue (juce::String (one.id));
        jassert (value != nullptr);
        if (one.kind == PedalParam::Kind::On) on_[pedal] = value;
        else settings_[pedal][static_cast<std::size_t> (one.slot)] = { value, &one };
    }
}

double BoardKeeper::tailSeconds() const noexcept
{
    double longest = 0;
    const auto stands = stands_.load();
    for (std::size_t pedal = 0; pedal < settings_.size(); ++pedal)
    {
        if ((stands >> pedal & 1) == 0 || on_[pedal] == nullptr || on_[pedal]->load() < 0.5f) continue;
        std::array<float, static_cast<std::size_t> (kPedalSlots)> set {};
        for (std::size_t k = 0; k < set.size(); ++k)
            if (const auto& one = settings_[pedal][k]; one.value != nullptr) set[k] = one.info->normalized (one.value->load());
        longest = std::max (longest, poljin::tailSeconds (static_cast<PedalType> (pedal / kPedalCopies), set));
    }
    return longest;
}

bool BoardKeeper::setOrder (const BoardOrder& wanted)
{
    if (! isValid (wanted)) return false;
    {
        const std::scoped_lock l (lock_);
        const auto next = tidy (wanted);
        if (next == order_) return true;
        if (undo_.size() == maxSteps) undo_.erase (undo_.begin());
        undo_.push_back (order_);
        redo_.clear();
        play (next);
    }
    tellEveryone();
    return true;
}

void BoardKeeper::step (std::vector<BoardOrder>& from, std::vector<BoardOrder>& to)
{
    {
        const std::scoped_lock l (lock_);
        if (from.empty()) return;
        to.push_back (order_);
        const auto next = from.back();
        from.pop_back();
        play (next);
    }
    tellEveryone();
}

/** With the lock held. */
void BoardKeeper::play (const BoardOrder& next)
{
    order_ = next;
    engine_.change ([&] (Engine& e) { e.setBoard (next); });
    std::uint64_t stands = 0;
    for (int i = 0; i < next.count; ++i)
        if (const auto id = next.pedals[static_cast<std::size_t> (i)]; pedalInfo (id.type).tail) stands |= std::uint64_t { 1 } << id.index();
    stands_ = stands;
}

void BoardKeeper::save (juce::ValueTree& state) const { state.setProperty ("board", juce::String (boardText (order())), nullptr); }

void BoardKeeper::load (const juce::ValueTree& state)
{
    std::string why;
    const auto next = parseBoard (state.getProperty ("board").toString().toStdString(), why).value_or (BoardOrder {});
    {
        const std::scoped_lock l (lock_);
        undo_.clear();
        redo_.clear();
        play (next);
    }
    sendChangeMessage();
}

} // namespace poljin
