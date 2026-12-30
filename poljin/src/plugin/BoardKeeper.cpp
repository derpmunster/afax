#include "BoardKeeper.h"

namespace poljin {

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
    bool rings = false;
    for (int i = 0; i < next.count; ++i) rings = rings || pedalInfo (next.pedals[static_cast<std::size_t> (i)].type).tail;
    rings_ = rings;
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
