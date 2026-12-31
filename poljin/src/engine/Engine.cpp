#include "Engine.h"
#include "BoardFile.h"
#include <tkt/DenormalGuard.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace poljin {

static float fromDb (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

void Engine::Wire::process (float* l, float* r, int n, const Context&) noexcept
{
    if (l_.empty()) return;
    for (int i = 0; i < n; ++i)
    {
        std::swap (l[i], l_[at_]);
        std::swap (r[i], r_[at_]);
        if (++at_ == l_.size()) at_ = 0;
    }
}

//============================================================================== a board and all that is set on it
Settings::Settings()
{
    for (const auto& p : paramTable()) params[static_cast<std::size_t> (p.param)] = p.def;
    for (const auto& p : pedalParams()) pedals.push_back (p.def);
}

Settings settingsOf (const BoardFile& b)
{
    Settings s;
    for (const auto& [id, v] : b.values)
        if (const int k = findPedalParam (id); k >= 0) s.pedals[static_cast<std::size_t> (k)] = v;
        else for (const auto& p : paramTable()) if (p.id == id) s.params[static_cast<std::size_t> (p.param)] = v;
    return s;
}

static float tidied (const ParamInfo& info, float v) noexcept
{
    v = std::isfinite (v) ? std::clamp (v, info.min, info.max) : info.def;
    return info.kind == ParamInfo::Kind::Menu || info.kind == ParamInfo::Kind::Switch ? std::round (v) : v;
}

Engine::Stand::Stand (const Settings& s, const BoardOrder& order, const std::optional<QuickMap>& quick, const PedalFactory& factory)
{
    for (const auto& p : paramTable()) params[static_cast<std::size_t> (p.param)] = tidied (p, s.params[static_cast<std::size_t> (p.param)]);
    for (std::size_t i = 0; i < pedalParams().size(); ++i)
    {
        const auto& p = pedalParams()[i];
        const auto pedal = static_cast<std::size_t> (p.pedal.index());
        const float v = i < s.pedals.size() && std::isfinite (s.pedals[i]) ? s.pedals[i] : p.def;
        if (p.kind == PedalParam::Kind::On) pedals.on (p.pedal.index()) = v >= 0.5f;
        else hands[pedal][static_cast<std::size_t> (p.slot)] = std::clamp (p.normalized (v), 0.0f, 1.0f);
    }
    plans.give (makePlan (order, quick));
    plan = plans.take();
    for (const auto& p : paramTable()) heard[static_cast<std::size_t> (p.param)] = moved (p.param);
    for (const auto& p : pedalParams()) if (p.kind != PedalParam::Kind::On) pedals.at (p.pedal.index(), p.slot) = moved (p.pedal.index(), p.slot);
    board.setFactory (factory);
    board.setOrder (order);
}

QuickPlan::Amounts Engine::Stand::quickKnobs() const noexcept
{
    QuickPlan::Amounts at;
    for (std::size_t q = 0; q < at.size(); ++q) at[q] = params[static_cast<std::size_t> (ParamId::QuickDrive) + q];
    return at;
}

float Engine::Stand::moved (ParamId p) const noexcept
{
    const int t = plan->ofParam[static_cast<std::size_t> (p)];
    return t < 0 ? value (p) : quickValue (value (p), plan->targets[static_cast<std::size_t> (t)].amounts, quickKnobs());
}

float Engine::Stand::moved (int pedal, int slot) const noexcept
{
    const auto i = static_cast<std::size_t> (pedal), k = static_cast<std::size_t> (slot);
    const int t = plan->ofPedal[i][k];
    return t < 0 ? hands[i][k] : quickValue (hands[i][k], plan->targets[static_cast<std::size_t> (t)].amounts, quickKnobs());
}

void Engine::Head::hurry (bool on) noexcept
{
    for (auto& a : amps) a->hurry (on);
    for (auto& c : cabinets) c->hurry (on);
}

//==============================================================================
Engine::Engine()
{
    for (auto& h : heads_)
    {
        for (std::size_t i = 0; i < h.amps.size(); ++i) h.amps[i] = makeAmp (static_cast<AmpKind> (i));
        for (std::size_t i = 0; i < h.cabinets.size(); ++i) h.cabinets[i] = makeCabinet (static_cast<CabinetKind> (i));
    }
    stands_.push_back (std::make_unique<Stand> (Settings(), BoardOrder {}, std::nullopt, factory_));
    latest_ = now_ = stands_.back().get();
}

Engine::~Engine() = default;

void Engine::prepare (double rate, int maxBlock)
{
    arrive();
    hurryThrough();
    std::erase_if (stands_, [this] (const auto& s) { return s.get() != now_; });

    rate_ = rate;
    maxBlock_ = std::max (1, maxBlock);
    const auto samples = [rate] (double seconds) { return std::max (1, static_cast<int> (std::lround (seconds * rate))); };
    const auto within = [rate] (double seconds) { return 1 - std::exp (-1 / (seconds * rate)); };
    rampSteps_ = std::max (1, static_cast<int> (0.02 * rate));
    unheard_ = samples (kSettle);
    hurried_ = std::max (1, unheard_ - samples (kUnhurried));
    fade_ = samples (kFade);
    powerStep_ = within (0.020);
    forget_ = within (0.3);
    levelDown_ = within (0.008);
    levelUp_ = within (0.3);
    endStep_ = 1.0f / static_cast<float> (rampSteps_);
    for (auto* v : { &clean_, &spareL_, &spareR_, &oldL_, &oldR_, &feed_ }) v->assign (static_cast<std::size_t> (maxBlock_), 0.0f);
    for (auto& ring : ringing_) for (auto* v : { &ring.l, &ring.r }) v->assign (static_cast<std::size_t> (maxBlock_), 0.0f);

    if (const auto length = static_cast<std::size_t> (samples (kRehearsal)); played_.size() != length) played_ = std::vector<std::atomic<float>> (length);
    playedAt_ = 0;

    takeNews();
    latency_ = 0;
    for (auto& h : heads_)
        for (auto& a : h.amps) { a->prepare (rate, maxBlock_); latency_ = std::max (latency_, a->latencySamples()); }
    for (std::size_t i = 0; i < kHeads; ++i)
    {
        auto& h = heads_[i];
        h.wire.setLate (latency_);
        h.wire.prepare (rate, maxBlock_);
        for (auto& c : h.cabinets) c->prepare (rate, maxBlock_);
        if (auto* own = ownCabinet_.at (i)) own->prepare (rate, maxBlock_);
        if (auto* own = ownAmp_.at (i)) { own->setLate (latency_); own->prepare (rate, maxBlock_); }
        h.amp.prepare (rate);
        h.cabinet.prepare (rate);
    }
    takePlan();
    for (const auto& t : now_->plan->targets) if (t.pedal >= 0) settlePedal (t.pedal, t.slot); // the knobs may have been turned since
    now_->board.prepare (rate, maxBlock_);
    tuner_.prepare (rate);
    inputStep_.prepare (rate);
    for (const auto& p : paramTable()) apply (p.param);
    reset();
}

void Engine::reset() noexcept
{
    if (maxBlock_ == 0) return; // JUCE's VST3 calls it also before the first prepare
    arrive();
    hurryThrough();
    takeNews();
    takePlan();
    now_->board.reset();
    choose (head_, true);
    auto& head = heads_[head_];
    head.amp.reset();
    head.cabinet.reset();
    retireOwn();
    rinseOwnAmps (std::numeric_limits<int>::max(), true);
    head.output.snap();
    input_.snap();
    mute_.snap();
    tuner_.reset();
    playedAt_.store (0, std::memory_order_relaxed);
}

bool Engine::resetSome (int n) noexcept
{
    if (maxBlock_ == 0) return true;
    arrive();
    hurryThrough();
    // Two seconds of sound at 192 kHz are emptied in a third of a millisecond or less.
    const bool rinsed = rinseOwnAmps (n, true);
    return now_->board.resetSome (1 + static_cast<int> (n / (0.001 * rate_))) && rinsed;
}

//==============================================================================
void Engine::setOwnCabinet (const tkt::Impulse& impulse)
{
    OwnCabinets next;
    if (! impulse.l.empty())
        for (auto& cabinet : next.each)
        {
            cabinet = makeOwnCabinet (impulse);
            if (maxBlock_ > 0) cabinet->prepare (rate_, maxBlock_);
        }
    ownCabinet_.news.give (std::move (next));
}

bool Engine::setOwnAmp (std::shared_ptr<const Capture> capture)
{
    OwnAmps next;
    if (capture != nullptr)
        for (auto& amp : next.each)
        {
            amp = makeOwnAmp (capture);
            if (maxBlock_ == 0) continue;
            amp->setLate (latency_);
            amp->prepare (rate_, maxBlock_);
            if (! amp->works()) return false;
        }
    ownAmp_.news.give (std::move (next));
    return true;
}

void Engine::setBoard (const BoardOrder& order, const std::optional<QuickMap>& map)
{
    const bool same = tidy (order) == board() && map == quick_;
    latest_->board.setOrder (order);
    if (same) return;
    quick_ = map;
    latest_->plans.give (makePlan (board(), quick_)); // after the board, see takePlan()
}

void Engine::load (const BoardOrder& order, const std::optional<QuickMap>& map, const Settings& settings)
{
    auto stand = std::make_unique<Stand> (settings, order, map, factory_);
    if (maxBlock_ > 0)
    {
        stand->board.prepare (rate_, maxBlock_);
        rehearse (*stand);
    }
    quick_ = map;
    if (auto* unheard = mailbox_.exchange (nullptr, std::memory_order_acq_rel)) // the last one wins
        std::erase_if (stands_, [unheard] (const auto& s) { return s.get() == unheard; });
    latest_ = stand.get();
    stands_.push_back (std::move (stand));
    collect();
    mailbox_.store (latest_, std::memory_order_release);
    if (maxBlock_ > 0) return;
    arrive(); // nothing plays yet
    hurryThrough();
}

/** A compressor, a drive that finds its own level and a pad that swells need up to a second until they are what they will be. */
void Engine::rehearse (Stand& s) const
{
    const auto end = playedAt_.load (std::memory_order_acquire);
    const auto count = static_cast<std::uint32_t> (played_.size());
    std::vector<float> clean (std::min (end, count));
    float loudest = 0;
    for (std::uint32_t i = 0; i < clean.size(); ++i)
    {
        clean[i] = played_[(end - static_cast<std::uint32_t> (clean.size()) + i) % count].load (std::memory_order_relaxed);
        loudest = std::max (loudest, std::abs (clean[i]));
    }
    if (loudest < 1.0e-4f || s.board.order().count == 0) return;

    const tkt::DenormalGuard guard;
    const auto wanted = [&s] (ParamId p, int count_) { return std::clamp (static_cast<int> (s.value (p)), 0, count_ - 1); };
    const bool behind = s.board.order().beforeAmp < s.board.order().count;
    std::unique_ptr<Processor> amp, cabinet; // the ones it will have are not this thread's
    if (behind && s.value (ParamId::AmpOn) >= 0.5f)
    {
        const int kind = wanted (ParamId::AmpModel, kNumAmpPlaces);
        amp = makeAmp (kind < kNumAmps ? static_cast<AmpKind> (kind) : AmpKind::AmericanClean);
        amp->prepare (rate_, maxBlock_);
        for (int k = 0; k < kNumAmpKnobs; ++k) amp->setParam (k, s.moved (static_cast<ParamId> (static_cast<int> (ParamId::AmpGain) + k)));
        amp->reset();
    }
    if (behind && s.value (ParamId::CabOn) >= 0.5f)
    {
        const int kind = wanted (ParamId::CabModel, kNumCabinets);
        cabinet = makeCabinet (kind < kNumModelledCabinets ? static_cast<CabinetKind> (kind) : CabinetKind::TwoOpen);
        cabinet->prepare (rate_, maxBlock_);
        cabinet->reset();
    }
    Context c;
    c.sampleRate = rate_;
    c.bpm = bpm_.load (std::memory_order_relaxed);
    c.playing = playing_.load (std::memory_order_relaxed);
    const double from = beat_.load (std::memory_order_relaxed) - static_cast<double> (clean.size()) * c.bpm / (60 * rate_);
    s.board.mute();
    std::vector<float> l (static_cast<std::size_t> (maxBlock_)), r (l);
    for (std::size_t at = 0; at < clean.size();)
    {
        const int n = static_cast<int> (std::min (clean.size() - at, l.size()));
        std::copy_n (clean.data() + at, n, l.data());
        std::copy_n (clean.data() + at, n, r.data());
        c.clean = clean.data() + at;
        c.beat = from + (c.playing ? static_cast<double> (at) * c.bpm / (60 * rate_) : 0.0);
        s.board.before (0, l.data(), r.data(), n, c);
        if (amp != nullptr) amp->process (l.data(), r.data(), n, c);
        if (cabinet != nullptr) cabinet->process (l.data(), r.data(), n, c);
        if (behind) s.board.after (l.data(), r.data(), n, c);
        at += static_cast<std::size_t> (n);
    }
}

void Engine::collect()
{
    std::erase_if (stands_, [] (const auto& s) { return s->finished.load (std::memory_order_acquire); });
    latest_->board.collect();
    latest_->plans.collect();
    ownCabinet_.news.collect();
    ownAmp_.news.collect();
}

void Engine::takeNews() noexcept
{
    retireOwn();
    const bool cabinet = ownCabinet_.take(), amp = ownAmp_.take();
    if (! cabinet && ! amp) return;
    // A board that is about to leave keeps what it has, and the other head is dressed when it is needed.
    if (amp) tuneOwnAmp (newestHead());
    choose (newestHead(), false);
    retireOwn(); // at once if nobody listens to it
}

void Engine::tuneOwnAmp (std::size_t head) noexcept
{
    if (auto* own = ownAmp_.at (head))
        for (int k = 0; k < kNumAmpKnobs; ++k) own->setParam (k, standAt (head).heard[static_cast<std::size_t> (static_cast<int> (ParamId::AmpGain) + k)]);
}

/** Those that aren't heard, or `all`. True when nothing is left to do. */
bool Engine::rinseOwnAmps (int n, bool all) noexcept
{
    bool done = true;
    for (std::size_t i = 0; i < kHeads; ++i)
        if (auto* own = ownAmp_.at (i); own != nullptr && (all || ! heads_[i].amp.uses (own))) done = own->rinse (n) && done;
    return done;
}

/** Never before the board that it was made for, because then it would move the knobs of pedals that are about to leave. */
void Engine::takePlan() noexcept
{
    auto& s = newest();
    if (auto* next = s.plans.take())
    {
        auto* before = std::exchange (s.plan, next);
        for (const auto& t : before->targets) settle (t);
        for (const auto& t : next->targets) settle (t);
        tkt::Handover<QuickPlan>::finish (before);
    }
}

void Engine::retireOwn() noexcept
{
    ownCabinet_.retire ([this] (std::size_t i, const Processor* p) { return heads_[i].cabinet.uses (p); });
    ownAmp_.retire ([this] (std::size_t i, const Processor* p) { return heads_[i].amp.uses (p); });
}

void Engine::choose (std::size_t head, bool atOnce) noexcept
{
    auto& h = heads_[head];
    const auto& s = standAt (head);
    const auto place = [&s] (ParamId p, int count) { return static_cast<std::size_t> (std::clamp (static_cast<int> (s.value (p)), 0, count - 1)); };
    const auto amp = place (ParamId::AmpModel, kNumAmpPlaces);
    auto* own = ownAmp_.at (head);
    if (s.value (ParamId::AmpOn) < 0.5f) h.amp.choose (&h.wire);
    else if (amp < h.amps.size())        h.amp.choose (h.amps[amp].get());
    else if (own != nullptr && own->works()) h.amp.choose (own);
    else h.amp.choose (h.amps[static_cast<std::size_t> (AmpKind::AmericanClean)].get()); // nothing is loaded yet

    const auto cabinet = place (ParamId::CabModel, kNumCabinets);
    Processor* c = nullptr;
    if (s.value (ParamId::CabOn) >= 0.5f)
        c = cabinet < h.cabinets.size() ? h.cabinets[cabinet].get()
          : ownCabinet_.at (head) != nullptr ? ownCabinet_.at (head)
          : h.cabinets[static_cast<std::size_t> (CabinetKind::TwoOpen)].get(); // nothing is loaded yet, and a bare amp would be a shock
    h.cabinet.choose (c);
    if (atOnce) { h.amp.snap(); h.cabinet.snap(); }
}

//==============================================================================
void Engine::setParam (ParamId p, float v) noexcept
{
    v = tidied (paramInfo (p), v);
    auto& s = newest();
    if (std::exchange (s.params[static_cast<std::size_t> (p)], v) == v || maxBlock_ == 0) return;
    apply (p);
    if (const auto q = static_cast<std::size_t> (static_cast<int> (p) - static_cast<int> (ParamId::QuickDrive)); q < static_cast<std::size_t> (kNumQuick))
        for (const auto& t : s.plan->targets) if (t.amounts[q] != 0) settle (t);
}

/** Whatever the plan before said: in the sound the knob stands where it should now. */
void Engine::settle (const QuickPlan::Target& t) noexcept
{
    if (t.pedal >= 0) settlePedal (t.pedal, t.slot);
    else if (auto& s = newest(); maxBlock_ > 0 && s.moved (t.param) != s.heard[static_cast<std::size_t> (t.param)]) apply (t.param);
}

void Engine::settlePedal (int pedal, int slot) noexcept
{
    auto& s = newest();
    const float to = s.moved (pedal, slot);
    if (s.pedals.get (pedal, slot) == to) return;
    s.pedals.at (pedal, slot).store (to, std::memory_order_relaxed);
    s.board.valueChanged (pedal, slot, to);
}

/** Of a board that waits only what belongs to the player is heard. The rest comes with it, see dress(). */
void Engine::apply (ParamId p) noexcept
{
    auto& s = newest();
    const float v = s.heard[static_cast<std::size_t> (p)] = s.moved (p);
    if (waiting_ != nullptr && ! isPlayers (p)) return;
    auto& head = heads_[newestHead()];
    const auto amp = [&] (int knob) { for (auto& a : head.amps) a->setParam (knob, v); if (auto* own = ownAmp_.at (newestHead())) own->setParam (knob, v); };
    const auto cabinet = [&] (int knob, float to) { for (auto& c : head.cabinets) c->setParam (knob, to); };
    switch (p)
    {
        case ParamId::Input:        input_.aim (fromDb (v), rampSteps_); break;
        case ParamId::Output:       head.output.aim (fromDb (v), rampSteps_); break;
        case ParamId::AmpOn:
        case ParamId::AmpModel:
        case ParamId::CabOn:
        case ParamId::CabModel:     choose (newestHead(), false); break;
        case ParamId::AmpGain:      amp (AmpGain); break;
        case ParamId::AmpBass:      amp (AmpBass); break;
        case ParamId::AmpMiddle:    amp (AmpMiddle); break;
        case ParamId::AmpTreble:    amp (AmpTreble); break;
        case ParamId::AmpPresence:  amp (AmpPresence); break;
        case ParamId::AmpMaster:    amp (AmpMaster); break;
        case ParamId::AmpSag:       amp (AmpSag); break;
        case ParamId::CabMic:       cabinet (CabMic, menuValue (static_cast<int> (v))); break;
        case ParamId::CabPosition:  cabinet (CabPosition, v); break;
        case ParamId::CabDistance:  cabinet (CabDistance, v); break;
        case ParamId::CabMic2:      cabinet (CabMic2, menuValue (static_cast<int> (v))); break;
        case ParamId::CabPosition2: cabinet (CabPosition2, v); break;
        case ParamId::CabDistance2: cabinet (CabDistance2, v); break;
        case ParamId::CabBlend:     cabinet (CabBlend, v); break;
        case ParamId::Tuner:
            mute_.aim (v >= 0.5f ? 0.0f : 1.0f, rampSteps_);
            tuner_.reset(); // for the string that is played now, or for nothing
            break;
        case ParamId::Bypass: // the plugin around the engine sees to it
        case ParamId::QuickDrive: case ParamId::QuickBody: case ParamId::QuickBite: case ParamId::QuickMotion: case ParamId::QuickSpace:
        case ParamId::Count: break;
    }
}

void Engine::setPedalParam (int index, float v) noexcept
{
    const auto& p = pedalParams()[static_cast<std::size_t> (index)];
    const int pedal = p.pedal.index();
    auto& s = newest();
    if (! std::isfinite (v)) v = p.def;
    if (p.kind == PedalParam::Kind::On)
    {
        if (const bool on = v >= 0.5f; s.pedals.isOn (pedal) != on)
        {
            s.pedals.on (pedal).store (on, std::memory_order_relaxed);
            s.board.switched (pedal, on);
        }
        return;
    }
    const float to = std::clamp (p.normalized (v), 0.0f, 1.0f);
    if (std::exchange (s.hands[static_cast<std::size_t> (pedal)][static_cast<std::size_t> (p.slot)], to) != to) settlePedal (pedal, p.slot);
}

//============================================================================== from one board to another
void Engine::arrive() noexcept
{
    if (mailbox_.load (std::memory_order_relaxed) == nullptr) return;
    auto* stand = mailbox_.exchange (nullptr, std::memory_order_acq_rel);
    if (stand == nullptr) return;
    for (const auto p : { ParamId::Input, ParamId::Tuner, ParamId::Bypass })
        stand->params[static_cast<std::size_t> (p)] = stand->heard[static_cast<std::size_t> (p)] = newest().value (p);
    finish (std::exchange (waiting_, stand)); // the one that waited was never heard
}

/** Everything as the board has it that this head plays now. Nobody hears it yet. */
void Engine::dress (std::size_t head) noexcept
{
    if (maxBlock_ == 0) return;
    for (const auto& p : paramTable()) if (! isPlayers (p.param)) apply (p.param);
    choose (head, true);
    heads_[head].output.snap();
}

/** Ends all changes, for when nobody listens. */
void Engine::hurryThrough() noexcept
{
    if (leaving_ != nullptr) std::exchange (leaving_, nullptr)->stand = nullptr; // still now_, see below
    for (auto& ring : ringing_) drop (ring);
    if (waiting_ == nullptr && next_ == nullptr) return;
    auto* last = &newest();
    for (auto* s : { now_, next_ }) if (s != last) finish (s);
    now_ = last;
    next_ = waiting_ = nullptr;
    letGo (1 - head_);
    dress (head_);
}

void Engine::drop (Ringing& ring) noexcept
{
    finish (std::exchange (ring.stand, nullptr));
    ring.level = ring.end = 1;
    ring.ends = false;
}

void Engine::startNext() noexcept
{
    if (waiting_ == nullptr || next_ != nullptr) return;
    // The board that plays may need a place to ring. If there is none, the oldest is turned down, and the change waits for it.
    if (ringing() == static_cast<int> (ringing_.size()))
    {
        std::min_element (ringing_.begin(), ringing_.end(), [] (const Ringing& a, const Ringing& b) { return a.since < b.since; })->ends = true;
        return;
    }
    next_ = std::exchange (waiting_, nullptr);
    const auto head = 1 - head_;
    dress (head);
    next_->board.wait();
    parts_ = 0;
    at_ = -kPart * (kPrepared + next_->board.countBefore() + 2 + next_->board.countAfter());
    both_ = olds_ = fresh_ = 0;
}

/** Counted in samples and not in blocks, like everything here: two moments to empty the amp and the cabinet, then each part in the order in
    which the sound goes through them. */
void Engine::enterPart() noexcept
{
    auto& head = heads_[1 - head_];
    const int part = parts_++ - kPrepared, amp = next_->board.countBefore();
    if (part == 1 - kPrepared) head.amp.reset();
    if (part == 2 - kPrepared) { head.cabinet.reset(); head.hurry (true); next_->board.hurry (true); }
    if (part >= 0 && part != amp && part != amp + 1) next_->board.enter (unheard_ - at_);
}

void Engine::startFade() noexcept
{
    alike_ = olds_ * fresh_ > 1e-16 ? static_cast<float> (std::clamp (both_ / std::sqrt (olds_ * fresh_), 0.0, 1.0)) : 1.0f;
    if (! now_->board.rings()) return;
    leaving_ = &*std::find_if (ringing_.begin(), ringing_.end(), [] (const Ringing& r) { return r.stand == nullptr; }); // there is one: load() waits for it
    leaving_->stand = now_;
    leaving_->output = heads_[head_].output;
    leaving_->since = ++loads_;
    newPower_ = 0; // from here on the power of what comes
}

void Engine::endFade() noexcept
{
    if (leaving_ != nullptr)
    {
        now_->board.leave();
        leaving_->output = heads_[head_].output;
        leaving_ = nullptr;
    }
    else finish (now_);
    now_ = std::exchange (next_, nullptr);
    letGo (head_);
    head_ = 1 - head_;
}

/** Of a head that falls silent, or nothing of the user's that comes later could take the place of what it holds. */
void Engine::letGo (std::size_t head) noexcept
{
    for (auto* place : { &heads_[head].amp, &heads_[head].cabinet }) { place->choose (nullptr); place->snap(); }
}

/** `feed`: how much of each sample goes into the pedals behind the amp. `parts`: how many have come in, see enterPart(). */
void Engine::playHead (Stand& s, std::size_t head, float* l, float* r, int n, const Context& c, const float* feed, int parts) noexcept
{
    auto& h = heads_[head];
    s.board.before (0, l, r, n, c);
    const int more = parts - s.board.countBefore();
    if (more > 0) h.amp.process (l, r, n, c, spareL_.data(), spareR_.data());
    if (more > 1) h.cabinet.process (l, r, n, c, spareL_.data(), spareR_.data());
    if (feed != nullptr) for (int i = 0; i < n; ++i) { l[i] *= feed[i]; r[i] *= feed[i]; }
    s.board.after (l, r, n, c);
    s.board.end (n);
    for (int i = 0; i < n; ++i)
    {
        const float g = h.output.next();
        l[i] *= g;
        r[i] *= g;
    }
}

/** Two boards at once: one unheard, or one fading into the other. As in KindSwitch, how alike they are says how much to add so that the
    power stays level. */
void Engine::playChange (float* l, float* r, int n, const Context& c) noexcept
{
    float* a = leaving_ != nullptr ? leaving_->l.data() : oldL_.data();
    float* b = leaving_ != nullptr ? leaving_->r.data() : oldR_.data();
    std::copy_n (l, n, a);
    std::copy_n (r, n, b);
    const bool enters = at_ < 0, fades = at_ >= unheard_;
    const auto weights = [this] (int i)
    {
        const float in = 0.5f - 0.5f * std::cos (std::numbers::pi_v<float> * static_cast<float> (at_ + i + 1 - unheard_) / static_cast<float> (fade_ + 1));
        const float out = 1.0f - in, even = 1.0f / std::sqrt (in * in + out * out + 2.0f * alike_ * in * out);
        return std::pair { even * out, even * in };
    };
    if (leaving_ != nullptr) for (int i = 0; i < n; ++i) feed_[static_cast<std::size_t> (i)] = weights (i).first;
    playHead (*now_, head_, a, b, n, c, leaving_ != nullptr ? feed_.data() : nullptr);
    if (! enters) playHead (*next_, 1 - head_, l, r, n, c, nullptr);
    else if (parts_ > kPrepared) playHead (*next_, 1 - head_, l, r, n, c, nullptr, parts_ - kPrepared);
    for (int i = 0; i < n; ++i)
    {
        if (enters)
        {
            l[i] = a[i];
            r[i] = b[i];
            continue;
        }
        if (fades)
        {
            const auto [out, in] = weights (i);
            l[i] *= in;
            r[i] *= in;
            if (leaving_ == nullptr) { l[i] += out * a[i]; r[i] += out * b[i]; }
            continue;
        }
        const double x = static_cast<double> (a[i]) + static_cast<double> (b[i]), y = static_cast<double> (l[i]) + static_cast<double> (r[i]);
        both_ += x * y;
        olds_ += x * x;
        fresh_ += y * y;
        l[i] = a[i];
        r[i] = b[i];
    }
}

void Engine::playRinging (int n, const Context& c) noexcept
{
    for (auto& ring : ringing_)
    {
        if (ring.stand == nullptr || &ring == leaving_) continue;
        std::fill_n (ring.l.data(), n, 0.0f);
        std::fill_n (ring.r.data(), n, 0.0f);
        ring.stand->board.after (ring.l.data(), ring.r.data(), n, c);
        ring.stand->board.end (n);
        for (int i = 0; i < n; ++i)
        {
            const float g = ring.output.next();
            ring.l[static_cast<std::size_t> (i)] *= g;
            ring.r[static_cast<std::size_t> (i)] *= g;
        }
    }
}

/** Both boards may be as loud as each other, and the echoes of the first nearly as loud as itself. Added as they are, that would be 3 dB
    too much. So the echoes get the room that is left up to 0.6 dB over the louder of the two. */
void Engine::addRinging (float* l, float* r, int n) noexcept
{
    static constexpr double kOver = 1.15, kLeast = 0.02; // in power
    const bool any = ringing() > 0;
    for (int i = 0; i < n; ++i)
    {
        const auto k = static_cast<std::size_t> (i);
        const auto power = [] (float a, float b) { return static_cast<double> (a) * static_cast<double> (a) + static_cast<double> (b) * static_cast<double> (b); };
        newPower_ += powerStep_ * (power (l[i], r[i]) - newPower_);
        if (! any) { oldPower_ = newPower_; ringPower_ = 0; continue; }
        float a = 0, b = 0;
        for (const auto& ring : ringing_) if (ring.stand != nullptr) { a += ring.l[k]; b += ring.r[k]; }
        ringPower_ += powerStep_ * (power (a, b) - ringPower_);
        oldPower_ = std::max (oldPower_ * (1 - forget_), newPower_);
        const double room = (kOver * oldPower_ - newPower_) / std::max (ringPower_, 1e-12);
        const auto to = static_cast<float> (std::sqrt (std::clamp (room, kLeast, 1.0)));
        for (auto& ring : ringing_)
        {
            if (ring.stand == nullptr) continue;
            ring.level += static_cast<float> (to < ring.level ? levelDown_ : levelUp_) * (to - ring.level);
            if (ring.ends) ring.end = std::max (0.0f, ring.end - endStep_);
            l[i] += ring.level * ring.end * ring.l[k];
            r[i] += ring.level * ring.end * ring.r[k];
        }
    }
    for (auto& ring : ringing_)
        if (ring.stand != nullptr && &ring != leaving_ && (ring.end <= 0 || ! ring.stand->board.rings())) drop (ring);
}

void Engine::remember (const float* clean, int n) noexcept
{
    auto at = playedAt_.load (std::memory_order_relaxed);
    const auto count = static_cast<std::uint32_t> (played_.size());
    if (at >= 2 * count) at -= count; // the first of them says that all of it is filled
    for (int i = 0; i < n; ++i, ++at) played_[at % count].store (clean[i], std::memory_order_relaxed);
    playedAt_.store (at, std::memory_order_release);
}

//==============================================================================
void Engine::process (float* l, float* r, int n, const Transport& t) noexcept
{
    if (maxBlock_ == 0) return;
    const tkt::DenormalGuard guard;
    Context c;
    c.sampleRate = rate_;
    c.bpm = t.bpm > 0 ? t.bpm : 120;
    c.playing = t.playing;
    bpm_.store (c.bpm, std::memory_order_relaxed);
    beat_.store (t.beat, std::memory_order_relaxed);
    playing_.store (t.playing, std::memory_order_relaxed);
    arrive();
    startNext(); // first, so that what is new of the user's comes in with the board and not twice
    takeNews();
    rinseOwnAmps (n, false);
    for (int done = 0; done < n;)
    {
        startNext();
        const bool enters = next_ != nullptr && at_ < 0;
        if (enters && at_ % kPart == 0) enterPart();
        auto& top = next_ != nullptr && ! enters ? *next_ : *now_;
        if (! enters) top.board.begin();
        if (! newest().board.hasNews()) takePlan();
        int run = top.board.longestRun (std::min (n - done, maxBlock_));
        if (enters)
            run = std::min (run, at_ % kPart != 0 ? -(at_ % kPart) : kPart); // `at_` is under 0
        else if (next_ != nullptr)
            run = std::min (now_->board.longestRun (run), (at_ < hurried_ ? hurried_ : at_ < unheard_ ? unheard_ : unheard_ + fade_) - at_);
        else if (waiting_ != nullptr) // for a place
            for (const auto& ring : ringing_) if (ring.ends) run = std::min (run, std::max (1, static_cast<int> (std::ceil (ring.end * static_cast<float> (rampSteps_)))));
        float *a = l + done, *b = r + done;
        inputStep_.listen (a, b, run);
        for (int i = 0; i < run; ++i)
        {
            const float g = input_.next();
            // A host that sends an endless number must not silence the plugin for good.
            a[i] = std::isfinite (a[i]) ? std::clamp (a[i] * g, -64.0f, 64.0f) : 0.0f;
            b[i] = std::isfinite (b[i]) ? std::clamp (b[i] * g, -64.0f, 64.0f) : 0.0f;
            clean_[static_cast<std::size_t> (i)] = 0.5f * (a[i] + b[i]);
        }
        remember (clean_.data(), run);
        if (newest().value (ParamId::Tuner) >= 0.5f) tuner_.listen (clean_.data(), run);
        c.beat = t.beat + (t.playing ? done * c.bpm / (60.0 * rate_) : 0.0);
        c.clean = clean_.data();
        if (next_ != nullptr) playChange (a, b, run, c);
        else                  playHead (*now_, head_, a, b, run, c, nullptr);
        playRinging (run, c);
        addRinging (a, b, run);
        for (int i = 0; i < run; ++i)
        {
            const float g = mute_.next();
            a[i] *= g;
            b[i] *= g;
        }
        done += run;
        if (next_ == nullptr) continue;
        at_ += run;
        if (at_ == hurried_) { next_->board.hurry (false); heads_[1 - head_].hurry (false); }
        if (at_ == unheard_) startFade();
        if (at_ == unheard_ + fade_) endFade();
    }
}

} // namespace poljin
