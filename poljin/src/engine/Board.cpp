// After Takatalvi's core/src/Board.cpp at 38f3e2b, with menus of more than one switch and pedals that say themselves
// whether they have a tail. The method is the same; its tests came along in tests/BoardTests.cpp.
#include "Board.h"
#include "BoardText.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

namespace poljin {

static constexpr int kStep = 32;           // samples between one copy and the next, so that no block does them all
static constexpr float kSilence = 1.0e-5f; // -100 dBFS

static bool hasTail (PedalType t) noexcept { return pedalInfo (t).tail; }
/** It repeats what it hears. A pad holds a tone instead, and needs a while to swell, so it may begin before anybody hears it. */
static bool echoes (PedalType t) noexcept { return hasTail (t) && t != PedalType::Kaamos; }

static_assert (kNumPedals <= 64); // the bits of Order::stands

static bool isUsed (const PedalInfo& info, int slot) noexcept { return slot < kMaxKnobs ? slot < info.numKnobs : slot - kMaxKnobs < info.numMenus; }

PedalValues::PedalValues()
{
    for (const auto& p : pedalParams())
        if (const int pedal = p.pedal.index(); p.kind == PedalParam::Kind::On) on (pedal) = p.def != 0;
        else                                                                  at (pedal, p.slot) = p.normalized (p.def);
}

Board::Board (int takes, const PedalValues& values)
    : takes_ (static_cast<std::size_t> (takes)), values_ (values), factory_ (makePedal),
      gone_ (std::make_unique<std::atomic<bool>[]> ((takes_ + 1) * kMaxGhosts)), fades_ (takes_ + 1)
{
}

Board::~Board() = default;

//============================================================================== the builder's side
bool Board::isGone (bool before, int ghost) const noexcept
{
    if (! before) return gone (takes_, ghost);
    for (std::size_t take = 0; take < takes_; ++take)
        if (! gone (take, ghost)) return false;
    return true;
}

template <typename T, typename V> static bool contains (const std::vector<T>& v, const V& x) { return std::find (v.begin(), v.end(), x) != v.end(); }

/** The lane for these pedals, with the ghosts that the last one leaves behind. */
std::vector<Board::Slot> Board::slotsFor (const std::vector<PedalId>& pedals, bool before, const std::vector<Slot>& last) const
{
    using Kind = Source::Kind;
    std::vector<PedalId> was;
    for (const auto& s : last) if (s.ghost < 0) was.push_back (s.id);
    const auto place = [&] (PedalId id) { return static_cast<std::size_t> (std::find (pedals.begin(), pedals.end(), id) - pedals.begin()); };

    /** What the echoes of a place in the last lane go through. */
    const auto pathOf = [&] (std::size_t at)
    {
        auto path = last[at].trail;
        for (auto i = at + 1; i < last.size(); ++i) if (last[i].ghost < 0) path.push_back (last[i].id);
        return path;
    };
    /** Do echoes that went through `path` go through the same pedals from where `id` stands now? */
    const auto fits = [&] (const std::vector<PedalId>& path, PedalId id)
    {
        for (const auto other : was)
            if (other != id && contains (pedals, other) && contains (path, other) != (place (other) > place (id))) return false;
        return true;
    };

    std::vector<Slot> out;
    for (const auto id : pedals)
        out.push_back ({ id, -1, { contains (was, id) ? Kind::Pedal : Kind::Nothing, -1 }, {} });

    // Which ghosts still ring is asked once. The number of one that has gone may be given to another pedal
    // below, and from then on isGone() speaks of the new one.
    std::array<bool, kMaxGhosts> rings {};
    for (const auto& s : last) if (s.ghost >= 0) rings[static_cast<std::size_t> (s.ghost)] = ! isGone (before, s.ghost);
    auto used = rings;

    struct Ghost { std::size_t at; Slot slot; };
    std::vector<Ghost> ghosts;
    const auto addGhost = [&] (std::size_t from, int number)
    {
        // Behind the pedal itself and behind all that its echoes did not go through, and then before the first
        // that they did go through.
        const auto path = pathOf (from);
        const auto id = last[from].id;
        std::size_t at = 0;
        for (std::size_t i = 0; i < pedals.size(); ++i)
            if (pedals[i] == id || (contains (was, pedals[i]) && ! contains (path, pedals[i]))) at = i + 1;
        while (at < pedals.size() && ! contains (path, pedals[at])) ++at;

        Slot s { id, number, { last[from].ghost < 0 ? Kind::Pedal : Kind::Ghost, last[from].ghost }, {} };
        for (const auto p : path) if (place (p) < at) s.trail.push_back (p);
        ghosts.push_back ({ at, std::move (s) });
    };

    std::vector<std::size_t> taken;
    for (std::size_t i = 0; i < last.size(); ++i)
    {
        const auto id = last[i].id;
        if (last[i].ghost >= 0 || ! hasTail (id.type))
            continue;
        const bool stays = contains (pedals, id);
        const bool frozen = id.type == PedalType::Usva && menuPlace (pedalInfo (id.type).menus[0], values_.get (id.index(), menuIndex (0))) == 1;
        if (stays && (frozen || fits (pathOf (i), id)))
            continue;

        int number = -1;
        if (stays)
            for (std::size_t g = 0; g < last.size(); ++g)
                if (last[g].id == id && last[g].ghost >= 0 && rings[static_cast<std::size_t> (last[g].ghost)] && ! contains (taken, g)
                    && std::none_of (last[g].trail.begin(), last[g].trail.end(), [] (PedalId t) { return hasTail (t.type); }) // it rings too
                    && fits (pathOf (g), id))
                {
                    out[place (id)].source = { Kind::Ghost, last[g].ghost };
                    taken.push_back (g);
                    break;
                }
        for (int k = 0; k < kMaxGhosts && number < 0; ++k) if (! used[static_cast<std::size_t> (k)]) number = k;
        if (number < 0)
            continue; // too many: the echoes move with the pedal
        if (stays && out[place (id)].source.kind == Kind::Pedal) out[place (id)].source = {};
        used[static_cast<std::size_t> (number)] = true;
        for (std::size_t lane = before ? 0 : takes_; lane < (before ? takes_ : takes_ + 1); ++lane) gone (lane, number) = false;
        addGhost (i, number);
    }
    for (std::size_t g = 0; g < last.size(); ++g)
        if (last[g].ghost >= 0 && rings[static_cast<std::size_t> (last[g].ghost)] && ! contains (taken, g)) addGhost (g, last[g].ghost);

    std::stable_sort (ghosts.begin(), ghosts.end(), [] (const Ghost& a, const Ghost& b) { return a.at > b.at; });
    for (auto& g : ghosts) out.insert (out.begin() + static_cast<std::ptrdiff_t> (g.at), std::move (g.slot));
    return out;
}

std::unique_ptr<Board::Stage> Board::buildStage (PedalId id) const
{
    auto s = std::make_unique<Stage>();
    s->id = id;
    s->tail = hasTail (id.type);
    s->pedal = factory_ (id.type);
    s->slow = dynamic_cast<SlowTwin*> (s->pedal.get());
    s->pedal->prepare (rate_, maxBlock_);
    const auto& info = pedalInfo (id.type);
    for (int k = 0; k < kPedalSlots; ++k)
    {
        if (! isUsed (info, k)) continue;
        const float v = values_.get (id.index(), k);
        s->applied[static_cast<std::size_t> (k)] = v;
        s->pedal->setParam (k, v);
    }
    s->pedal->reset();
    if (s->tail)
    {
        s->tapL.assign (static_cast<std::size_t> (maxBlock_), 0.0f);
        s->tapR = s->tapL;
    }
    return s;
}

Board::Lane Board::buildLane (const std::vector<Slot>& slots) const
{
    Lane lane;
    for (const auto& slot : slots)
    {
        auto s = buildStage (slot.id);
        s->ghost = slot.ghost;
        s->source = slot.source;
        for (const auto id : slot.trail) s->trail.push_back (buildStage (id));
        lane.push_back (std::move (s));
    }
    return lane;
}

std::unique_ptr<Board::Order> Board::build (const BoardOrder& order, const Order* last)
{
    auto out = std::make_unique<Order>();
    const auto lane = [&] (bool before, std::vector<Slot>& slots, const std::vector<Slot>* lastSlots, bool& same)
    {
        std::vector<PedalId> pedals, was;
        for (int i = before ? 0 : order.beforeAmp; i < (before ? order.beforeAmp : order.count); ++i)
            pedals.push_back (order.pedals[static_cast<std::size_t> (i)]);
        if (lastSlots != nullptr)
            for (const auto& s : *lastSlots) if (s.ghost < 0) was.push_back (s.id);
        same = lastSlots != nullptr && was == pedals;
        slots = same ? *lastSlots : slotsFor (pedals, before, lastSlots != nullptr ? *lastSlots : std::vector<Slot> {});
    };
    for (int i = 0; i < order.count; ++i) out->stands |= std::uint64_t { 1 } << order.pedals[static_cast<std::size_t> (i)].index();
    lane (true, out->before, last != nullptr ? &last->before : nullptr, out->sameBefore);
    lane (false, out->after, last != nullptr ? &last->after : nullptr, out->sameAfter);
    for (std::size_t take = 0; take < takes_; ++take)
        out->lanes.push_back (out->sameBefore ? Lane {} : buildLane (out->before));
    out->lanes.push_back (out->sameAfter ? Lane {} : buildLane (out->after));
    return out;
}

void Board::setOrder (const BoardOrder& order)
{
    const auto wanted = tidy (order);
    if (wanted == target_)
        return;
    target_ = wanted;
    if (maxBlock_ == 0)
        return; // prepare() builds it

    // An order that nobody has heard yet is out of date. Without it, the newest one left is certain to be the
    // one that plays when the audio thread finds the next.
    if (auto* unheard = mailbox_.exchange (nullptr, std::memory_order_acq_rel))
        std::erase_if (owned_, [unheard] (const auto& o) { return o.get() == unheard; });
    collect();
    owned_.push_back (build (target_, owned_.back().get()));
    mailbox_.store (owned_.back().get(), std::memory_order_release);
}

void Board::collect()
{
    std::erase_if (owned_, [] (const auto& o) { return o->done.load (std::memory_order_acquire); });
}

void Board::prepare (double sampleRate, int maxBlock)
{
    rate_ = sampleRate;
    maxBlock_ = maxBlock;
    const auto samples = [this] (double seconds) { return std::max (1, static_cast<int> (std::lround (seconds * rate_))); };
    warm_ = times_.warm > 0 ? samples (times_.warm) : 0;
    fade_ = samples (times_.fade);
    turn_ = samples (times_.turn);
    turnStep_ = 1.0f / static_cast<float> (turn_);
    ring_ = samples (times_.ring);
    endStep_ = 1.0f / static_cast<float> (samples (times_.end));
    quiet_ = samples (times_.quiet);
    for (auto* v : { &newL_, &newR_, &dryL_, &dryR_, &wetL_, &wetR_ }) v->assign (static_cast<std::size_t> (maxBlock_), 0.0f);

    mailbox_ = nullptr;
    now_ = next_ = nullptr;
    owned_.clear();
    owned_.push_back (build (target_, nullptr));
    now_ = owned_.back().get();
    reset();
}

//============================================================================== the audio thread's side
template <typename Function> void Board::everyStage (Function&& f) noexcept
{
    for (auto* order : { now_, next_ })
        if (order != nullptr)
            for (auto& lane : order->lanes)
                for (auto& s : lane)
                {
                    f (*s);
                    for (auto& t : s->trail) f (*t);
                }
}

void Board::reset() noexcept
{
    if (now_ == nullptr)
        return;
    entered_ = kAll;
    if (next_ != nullptr) finish();
    if (auto* newest = mailbox_.exchange (nullptr, std::memory_order_acq_rel))
    {
        take (newest);
        finish();
    }
    everyStage ([this] (Stage& s) { resetStage (s); });
    resetAt_ = 0;
    for (std::size_t lane = 0; lane <= takes_; ++lane)
        for (int g = 0; g < kMaxGhosts; ++g) gone (lane, g).store (true, std::memory_order_relaxed);
}

void Board::resetStage (Stage& s) noexcept
{
    refresh (s);
    s.pedal->reset();
    s.state = {};
    s.state.on = s.ghost < 0 && values_.isOn (s.id.index());
    s.state.turn = s.state.on ? 1.0f : 0.0f;
    s.state.asleep = ! s.state.on;
    s.follow = 0;
}

bool Board::resetSome (int tails) noexcept
{
    entered_ = kAll;
    std::size_t at = 0, done = resetAt_;
    bool all = true;
    everyStage ([&] (Stage& s)
    {
        if (at++ < resetAt_ || ! all) return;
        if (s.tail && tails-- <= 0) { all = false; return; }
        resetStage (s);
        ++done;
    });
    resetAt_ = all ? 0 : done;
    return all;
}

/** Settings that have changed since the pedal was built. */
void Board::refresh (Stage& s) noexcept
{
    const auto& info = pedalInfo (s.id.type);
    for (int k = 0; k < kPedalSlots; ++k)
        if (const float v = values_.get (s.id.index(), k); isUsed (info, k) && v != s.applied[static_cast<std::size_t> (k)])
        {
            s.applied[static_cast<std::size_t> (k)] = v;
            s.pedal->setParam (k, v);
        }
}

bool Board::isStanding (int pedal) const noexcept
{
    const auto* newest = next_ != nullptr ? next_ : now_;
    return newest != nullptr && (newest->stands >> pedal & 1) != 0;
}

void Board::stayAsItWas (Stage& s, const Stage& before) noexcept
{
    const auto& info = pedalInfo (s.id.type);
    for (int k = 0; k < kPedalSlots; ++k)
        if (const auto i = static_cast<std::size_t> (k); isUsed (info, k) && s.applied[i] != before.applied[i])
        {
            s.applied[i] = before.applied[i];
            s.pedal->setParam (k, s.applied[i]);
        }
}

void Board::take (Order* order) noexcept
{
    next_ = order;
    std::size_t most = 0;
    for (std::size_t lane = 0; lane < order->lanes.size(); ++lane)
    {
        if (lane < takes_ ? order->sameBefore : order->sameAfter)
            order->lanes[lane].swap (now_->lanes[lane]);
        most = std::max (most, order->lanes[lane].size());
        fades_[lane] = {};
    }
    everyStage ([this] (Stage& s) { if (isStanding (s.id.index())) refresh (s); });
    at_ = 0;
    copyEnd_ = kStep * static_cast<int> (most);
    warmEnd_ = copyEnd_ + warm_;
    fadeEnd_ = warmEnd_ + fade_;
}

void Board::finish() noexcept
{
    for (auto& lane : next_->lanes) // none may need the old ones any more
        for (auto& s : lane)
        {
            if (s->slow != nullptr) s->slow->finishCopy();
            for (auto& t : s->trail) if (t->slow != nullptr) t->slow->finishCopy();
        }
    now_->done.store (true, std::memory_order_release); // not ours from here on
    now_ = next_;
    next_ = nullptr;
}

int Board::longestRun (int n) const noexcept
{
    return next_ != nullptr ? std::min (n, fadeEnd_ - at_) : n;
}

void Board::begin() noexcept
{
    if (next_ == nullptr && hasNews())
        if (auto* order = mailbox_.exchange (nullptr, std::memory_order_acq_rel))
        {
            resetAt_ = 0;
            take (order);
        }
}

void Board::end (int n) noexcept
{
    if (next_ != nullptr && (at_ += n) >= fadeEnd_)
        finish();
}

void Board::mute() noexcept
{
    everyStage ([] (Stage& s)
    {
        if (! echoes (s.id.type)) return;
        s.state = {};
        s.state.on = false;
        s.state.turn = 0;
        s.state.asleep = true;
    });
}

void Board::enter (int samples) noexcept
{
    const int before = countBefore(), at = entered_++;
    auto& lane = now_->lanes[at < before ? 0 : takes_];
    const auto i = static_cast<std::size_t> (at < before ? at : at - before);
    if (i >= lane.size()) return;
    auto& s = *lane[i];
    if (! echoes (s.id.type) || s.ghost >= 0) return;
    s.state = {};
    s.state.on = values_.isOn (s.id.index());
    s.state.turn = 0;
    s.state.asleep = ! s.state.on;
    s.state.wait = samples;
}

void Board::hurry (bool on) noexcept
{
    everyStage ([on] (Stage& s) { if (! s.tail) s.pedal->hurry (on); });
}

void Board::leave() noexcept
{
    if (next_ != nullptr) finish();
    for (auto& s : now_->lanes[takes_]) if (s->tail) s->state.on = false;
}

bool Board::rings() const noexcept
{
    if (now_ == nullptr) return false;
    const auto& lane = now_->lanes[takes_];
    return std::any_of (lane.begin(), lane.end(), [] (const auto& s) { return s->tail && ! s->state.asleep; });
}

bool Board::hasAfter() const noexcept
{
    return now_ != nullptr && (! now_->lanes[takes_].empty() || (next_ != nullptr && ! next_->lanes[takes_].empty()));
}

void Board::valueChanged (int pedal, int index, float normalised) noexcept
{
    if (! isStanding (pedal)) return;
    everyStage ([&] (Stage& s)
    {
        if (s.id.index() != pedal) return;
        s.applied[static_cast<std::size_t> (index)] = normalised;
        s.pedal->setParam (index, normalised);
    });
}

void Board::switched (int pedal, bool on) noexcept
{
    if (! isStanding (pedal)) return;
    everyStage ([&] (Stage& s) { if (s.id.index() == pedal && s.ghost < 0) s.state.on = on; });
}

/** The new instance takes over from the one that is playing. */
void Board::startStage (std::size_t lane, Stage& s, const Lane& old, int offset) noexcept
{
    using Kind = Source::Kind;
    const Stage* from = nullptr;
    for (const auto& o : old)
        if (o->id == s.id && (s.source.kind == Kind::Pedal ? o->ghost < 0 : s.source.kind == Kind::Ghost && o->ghost == s.source.ghost)) from = o.get();
    const auto isOn = [this] (const Stage& stage) { return values_.isOn (stage.id.index()); };
    const auto becomeTwin = [] (Stage& to, const Stage* of)
    {
        if (of == nullptr || of->state.asleep) return false;
        if (! (to.slow != nullptr ? to.slow->startCopyFrom (*of->pedal) : to.pedal->copyStateFrom (*of->pedal))) return false;
        to.state = of->state;
        return true;
    };

    const int wait = copyEnd_ - at_ - offset;
    s.state = {};
    s.follow = 0;
    if (from != nullptr && ! isStanding (s.id.index())) stayAsItWas (s, *from);
    const bool twin = becomeTwin (s, from);
    if (twin && from->ghost < 0 && s.tail && s.state.turn > 0)
    {
        s.twin = from;
        s.follow = turn_ + wait;
    }

    if (s.ghost < 0)
    {
        s.state.on = isOn (s);
        if (! twin)
        {
            // Nothing to go on with. A tail opens its input from here on, and the rest has until the fade to settle.
            s.state.turn = s.state.on && ! s.tail ? 1.0f : 0.0f;
            s.state.asleep = ! s.state.on;
            s.state.wait = s.tail ? wait : 0;
        }
        else if (from->ghost >= 0)
        {
            s.state.turn = 0;
            s.state.wait = wait;
        }
        return;
    }

    s.state.on = false;
    s.state.asleep = ! twin;
    gone (lane, s.ghost).store (s.state.asleep, std::memory_order_relaxed);
    for (auto& t : s.trail)
    {
        // From the same pedal in the ghost's trail before, or else from the one in the lane. But the echoes that
        // are in that one ring there, so here a tail starts empty.
        const Stage* source = nullptr;
        if (from != nullptr)
            for (const auto& o : from->trail) if (o->id == t->id) source = o.get();
        if (source == nullptr && ! t->tail)
            for (const auto& o : old) if (o->ghost < 0 && o->id == t->id) source = o.get();
        t->state = {};
        if (source != nullptr && ! isStanding (t->id.index())) stayAsItWas (*t, *source);
        const bool goesOn = becomeTwin (*t, source);
        t->state.on = isOn (*t);
        if (! goesOn)
        {
            t->state.turn = t->state.on && ! t->tail ? 1.0f : 0.0f;
            t->state.asleep = ! t->state.on;
            t->state.wait = t->tail ? wait : 0;
        }
    }
}

void Board::before (int take, float* l, float* r, int n, const Context& c) noexcept { playLane (static_cast<std::size_t> (take), l, r, n, c); }
void Board::after (float* l, float* r, int n, const Context& c) noexcept { playLane (takes_, l, r, n, c); }

void Board::playLane (std::size_t lane, float* l, float* r, int n, const Context& context) noexcept
{
    if (now_ == nullptr)
        return;
    const auto play = [&] (Lane& stages, std::size_t count, float* a, float* b, int run, int offset)
    {
        auto c = context;
        c.clean += offset;
        if (c.playing) c.beat += offset * c.bpm / (60.0 * c.sampleRate);
        for (std::size_t i = 0; i < count; ++i)
            if (auto& s = *stages[i]; s.ghost < 0) playStage (s, a, b, run, offset, c);
            else                                    playGhost (lane, s, a, b, run, offset, c);
    };

    auto& old = now_->lanes[lane];
    if (next_ == nullptr || (lane < takes_ ? next_->sameBefore : next_->sameAfter))
    {
        auto& stages = next_ == nullptr ? old : next_->lanes[lane];
        const int entered = lane < takes_ || entered_ == kAll ? entered_ : entered_ - countBefore();
        play (stages, std::min (stages.size(), static_cast<std::size_t> (std::max (0, entered))), l, r, n, 0);
        return;
    }

    auto& fresh = next_->lanes[lane];
    auto& fade = fades_[lane];
    for (int done = 0; done < n;)
    {
        const int at = at_ + done;
        const int until = at < copyEnd_ ? (at / kStep + 1) * kStep : at < warmEnd_ ? warmEnd_ : at < fadeEnd_ ? fadeEnd_ : at + n;
        const int run = std::min (n - done, until - at);
        float *oldL = l + done, *oldR = r + done, *newL = newL_.data(), *newR = newR_.data();

        if (at >= fadeEnd_)
        {
            play (fresh, fresh.size(), oldL, oldR, run, done);
            break;
        }

        std::copy_n (oldL, run, newL);
        std::copy_n (oldR, run, newR);
        std::size_t playing = fresh.size();
        if (at < copyEnd_)
        {
            const auto index = static_cast<std::size_t> (at / kStep);
            if (at % kStep == 0 && index < fresh.size()) startStage (lane, *fresh[index], old, done);
            playing = std::min (fresh.size(), index + 1);
        }
        play (old, old.size(), oldL, oldR, run, done);
        play (fresh, playing, newL, newR, run, done);

        if (at >= warmEnd_)
        {
            // Two versions of one sound add up to more than two different sounds. How alike they are was seen
            // while the new one played along, and says how much to add so that the power stays level.
            if (at == warmEnd_)
                fade.correlation = fade.aa * fade.bb > 1e-16 ? static_cast<float> (std::clamp (fade.ab / std::sqrt (fade.aa * fade.bb), -0.5, 1.0)) : 1.0f;
            for (int i = 0; i < run; ++i)
            {
                const float in = 0.5f - 0.5f * std::cos (std::numbers::pi_v<float> * static_cast<float> (at + i - warmEnd_ + 1) / static_cast<float> (fade_ + 1));
                const float out = 1.0f - in;
                const float even = 1.0f / std::sqrt (in * in + out * out + 2.0f * fade.correlation * in * out);
                oldL[i] = even * (out * oldL[i] + in * newL[i]);
                oldR[i] = even * (out * oldR[i] + in * newR[i]);
            }
        }
        else if (at >= copyEnd_)
            for (int i = 0; i < run; ++i)
            {
                fade.ab += static_cast<double> (oldL[i]) * static_cast<double> (newL[i]) + static_cast<double> (oldR[i]) * static_cast<double> (newR[i]);
                fade.aa += static_cast<double> (oldL[i]) * static_cast<double> (oldL[i]) + static_cast<double> (oldR[i]) * static_cast<double> (oldR[i]);
                fade.bb += static_cast<double> (newL[i]) * static_cast<double> (newL[i]) + static_cast<double> (newR[i]) * static_cast<double> (newR[i]);
            }
        done += run;
    }
}

/** Counts how long a tail has been ringing, and ends it when nothing is left, or at last by turning it down. */
void Board::ring (Stage::State& state, float l, float r) const noexcept
{
    if (++state.ringing > ring_) state.level = std::max (0.0f, state.level - endStep_);
    state.quiet = std::max (std::abs (l), std::abs (r)) < kSilence ? state.quiet + 1 : 0;
    state.asleep = state.level <= 0 || state.quiet >= quiet_;
}

/** How much of what a tail hears is still what its twin hears. */
float Board::stillOld (Stage& s) const noexcept
{
    if (s.follow > turn_) { --s.follow; return 1; }
    return static_cast<float> (--s.follow) / static_cast<float> (turn_);
}

/** Beside the lane: what it still has to say is added. */
void Board::playGhost (std::size_t lane, Stage& s, float* l, float* r, int n, int offset, const Context& c) noexcept
{
    auto& state = s.state;
    if (state.asleep)
        return;
    float *wetL = wetL_.data(), *wetR = wetR_.data();
    for (int i = 0; i < n; ++i)
    {
        // The last that it hears is what the pedal hears that it comes from. Nobody hears the ghost yet.
        const float in = s.follow > 0 ? state.turn * stillOld (s) : 0.0f;
        const auto k = static_cast<std::size_t> (offset + i);
        wetL[i] = in > 0 ? in * s.twin->tapL[k] : 0.0f;
        wetR[i] = in > 0 ? in * s.twin->tapR[k] : 0.0f;
    }
    if (s.follow == 0) state.turn = 0;
    s.pedal->process (wetL, wetR, n, c);
    for (auto& t : s.trail) playStage (*t, wetL, wetR, n, offset, c);
    for (int i = 0; i < n && ! state.asleep; ++i)
    {
        ring (state, wetL[i], wetR[i]);
        l[i] += state.level * wetL[i];
        r[i] += state.level * wetR[i];
    }
    if (state.asleep) gone (lane, s.ghost).store (true, std::memory_order_relaxed);
}

void Board::playStage (Stage& s, float* l, float* r, int n, int offset, const Context& c) noexcept
{
    auto& state = s.state;
    if (s.tail && next_ != nullptr)
    {
        std::copy_n (l, n, s.tapL.data() + offset);
        std::copy_n (r, n, s.tapR.data() + offset);
    }
    for (int i = 0; i < n && s.follow > 0; ++i)
    {
        const float old = stillOld (s);
        const auto k = static_cast<std::size_t> (offset + i);
        l[i] += old * (s.twin->tapL[k] - l[i]);
        r[i] += old * (s.twin->tapR[k] - r[i]);
    }

    if (state.asleep)
    {
        if (! state.on) return;
        s.pedal->reset();
        state = {};
        state.turn = 0;
        state.wait = s.tail ? 0 : warm_;
    }
    if (state.on && state.turn >= 1 && state.level >= 1)
    {
        s.pedal->process (l, r, n, c);
        return;
    }

    std::copy_n (l, n, dryL_.data());
    std::copy_n (r, n, dryR_.data());
    float* dryL = dryL_.data();
    float* dryR = dryR_.data();
    const auto turn = [&] { state.turn = state.on ? std::min (1.0f, state.turn + turnStep_) : std::max (0.0f, state.turn - turnStep_); };

    if (! s.tail)
    {
        // Between the sound with the pedal and the sound past it.
        s.pedal->process (l, r, n, c);
        for (int i = 0; i < n; ++i)
        {
            if (state.wait > 0) --state.wait; else turn();
            l[i] = dryL[i] + state.turn * (l[i] - dryL[i]);
            r[i] = dryR[i] + state.turn * (r[i] - dryR[i]);
        }
        state.asleep = ! state.on && state.turn <= 0;
        return;
    }

    // A tail: only what goes in is faded, so that what is in it already rings on.
    for (int i = 0; i < n; ++i)
    {
        if (state.wait > 0) --state.wait; else turn();
        l[i] *= state.turn;
        r[i] *= state.turn;
        dryL[i] -= l[i];
        dryR[i] -= r[i];
    }
    s.pedal->process (l, r, n, c);
    for (int i = 0; i < n; ++i)
    {
        if (state.on)
        {
            state.ringing = state.quiet = 0;
            state.level = std::min (1.0f, state.level + turnStep_);
        }
        else if (! state.asleep) ring (state, l[i], r[i]);
        const float level = state.asleep ? 0.0f : state.level;
        l[i] = dryL[i] + level * l[i];
        r[i] = dryR[i] + level * r[i];
    }
}

} // namespace poljin
