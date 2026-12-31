#include "Engine.h"
#include <tkt/DenormalGuard.h>
#include <algorithm>
#include <cmath>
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

Engine::Engine()
{
    for (std::size_t i = 0; i < amps_.size(); ++i) amps_[i] = makeAmp (static_cast<AmpKind> (i));
    for (std::size_t i = 0; i < cabinets_.size(); ++i) cabinets_[i] = makeCabinet (static_cast<CabinetKind> (i));
    for (const auto& p : paramTable()) params_[static_cast<std::size_t> (p.param)] = p.def;
    for (int p = 0; p < kNumPedals; ++p)
        for (int k = 0; k < kPedalSlots; ++k) hands_[static_cast<std::size_t> (p)][static_cast<std::size_t> (k)] = pedals_.get (p, k);
    plans_.give (makePlan());
}

Engine::~Engine() = default;

void Engine::prepare (double rate, int maxBlock)
{
    rate_ = rate;
    maxBlock_ = std::max (1, maxBlock);
    rampSteps_ = std::max (1, static_cast<int> (0.02 * rate));
    for (auto* v : { &clean_, &spareL_, &spareR_ }) v->assign (static_cast<std::size_t> (maxBlock_), 0.0f);

    choose (true);
    takeNews();
    latency_ = 0;
    for (auto& a : amps_) { a->prepare (rate, maxBlock_); latency_ = std::max (latency_, a->latencySamples()); }
    wire_.setLate (latency_);
    wire_.prepare (rate, maxBlock_);
    for (auto& c : cabinets_) c->prepare (rate, maxBlock_);
    if (own_ != nullptr && own_->cabinet != nullptr) own_->cabinet->prepare (rate, maxBlock_);
    amp_.prepare (rate);
    cabinet_.prepare (rate);
    takePlan();
    for (const auto& t : plan_->targets) if (t.pedal >= 0) settlePedal (t.pedal, t.slot); // the knobs may have been turned since
    board_.prepare (rate, maxBlock_);
    tuner_.prepare (rate);
    inputStep_.prepare (rate);
    for (const auto& p : paramTable()) apply (p.param);
    reset();
}

void Engine::reset() noexcept
{
    takeNews();
    takePlan();
    board_.reset();
    choose (true);
    amp_.reset();
    cabinet_.reset();
    retireCabinet();
    input_.snap();
    output_.snap();
    mute_.snap();
    tuner_.reset();
}

bool Engine::resetSome (int n) noexcept
{
    // Two seconds of sound at 192 kHz are emptied in a third of a millisecond or less.
    return board_.resetSome (1 + static_cast<int> (n / (0.001 * rate_)));
}

//==============================================================================
void Engine::setOwnCabinet (const tkt::Impulse& impulse)
{
    Own next;
    if (! impulse.l.empty())
    {
        next.cabinet = makeOwnCabinet (impulse);
        if (maxBlock_ > 0) next.cabinet->prepare (rate_, maxBlock_);
    }
    news_.give (std::move (next));
}

void Engine::setBoard (const BoardOrder& order, const std::optional<QuickMap>& map)
{
    const bool same = tidy (order) == board_.order() && map == quick_;
    board_.setOrder (order);
    if (same) return;
    quick_ = map;
    plans_.give (makePlan()); // after the board, see takePlan()
}

void Engine::collect()
{
    board_.collect();
    plans_.collect();
    news_.collect();
}

void Engine::takeNews() noexcept
{
    retireCabinet();
    if (ownBefore_ == nullptr)
        if (auto* next = news_.take())
        {
            ownBefore_ = std::exchange (own_, next);
            choose (false);
            retireCabinet(); // at once if nobody listens to it
        }
}

/** Never before the board that it was made for, because then it would move the knobs of pedals that are about to leave. */
void Engine::takePlan() noexcept
{
    if (auto* next = plans_.take())
    {
        auto* before = std::exchange (plan_, next);
        if (before != nullptr) for (const auto& t : before->targets) settle (t);
        for (const auto& t : next->targets) settle (t);
        tkt::Handover<QuickPlan>::finish (before);
    }
}

void Engine::retireCabinet() noexcept
{
    if (ownBefore_ != nullptr && ! cabinet_.uses (ownBefore_->cabinet.get()))
        tkt::Handover<Own>::finish (std::exchange (ownBefore_, nullptr));
}

void Engine::choose (bool atOnce) noexcept
{
    const auto place = [this] (ParamId p, int count) { return static_cast<std::size_t> (std::clamp (static_cast<int> (value (p)), 0, count - 1)); };
    amp_.choose (value (ParamId::AmpOn) >= 0.5f ? amps_[place (ParamId::AmpModel, kNumAmps)].get() : &wire_);

    const auto cabinet = place (ParamId::CabModel, kNumCabinets);
    Processor* c = nullptr;
    if (value (ParamId::CabOn) >= 0.5f)
        c = cabinet < cabinets_.size() ? cabinets_[cabinet].get()
          : own_ != nullptr && own_->cabinet != nullptr ? own_->cabinet.get()
          : cabinets_[static_cast<std::size_t> (CabinetKind::TwoOpen)].get(); // nothing is loaded yet, and a bare amp would be a shock
    cabinet_.choose (c);
    if (atOnce) { amp_.snap(); cabinet_.snap(); }
}

//==============================================================================
void Engine::setParam (ParamId p, float v) noexcept
{
    const auto& info = paramInfo (p);
    v = std::isfinite (v) ? std::clamp (v, info.min, info.max) : info.def;
    if (info.kind == ParamInfo::Kind::Menu || info.kind == ParamInfo::Kind::Switch) v = std::round (v);
    auto& stored = params_[static_cast<std::size_t> (p)];
    if (std::exchange (stored, v) == v || maxBlock_ == 0) return;
    apply (p);
    if (const auto q = static_cast<std::size_t> (static_cast<int> (p) - static_cast<int> (ParamId::QuickDrive)); q < static_cast<std::size_t> (kNumQuick) && plan_ != nullptr)
        for (const auto& t : plan_->targets) if (t.amounts[q] != 0) settle (t);
}

QuickPlan::Amounts Engine::quickKnobs() const noexcept
{
    QuickPlan::Amounts at;
    for (std::size_t q = 0; q < at.size(); ++q) at[q] = params_[static_cast<std::size_t> (ParamId::QuickDrive) + q];
    return at;
}

float Engine::moved (ParamId p) const noexcept
{
    const int t = plan_ != nullptr ? plan_->ofParam[static_cast<std::size_t> (p)] : -1;
    return t < 0 ? value (p) : quickValue (value (p), plan_->targets[static_cast<std::size_t> (t)].amounts, quickKnobs());
}

float Engine::moved (int pedal, int slot) const noexcept
{
    const auto i = static_cast<std::size_t> (pedal), k = static_cast<std::size_t> (slot);
    const int t = plan_ != nullptr ? plan_->ofPedal[i][k] : -1;
    return t < 0 ? hands_[i][k] : quickValue (hands_[i][k], plan_->targets[static_cast<std::size_t> (t)].amounts, quickKnobs());
}

/** Whatever the plan before said: in the sound the knob stands where it should now. */
void Engine::settle (const QuickPlan::Target& t) noexcept
{
    if (t.pedal >= 0) settlePedal (t.pedal, t.slot);
    else if (maxBlock_ > 0 && moved (t.param) != heard_[static_cast<std::size_t> (t.param)]) apply (t.param);
}

void Engine::settlePedal (int pedal, int slot) noexcept
{
    const float to = moved (pedal, slot);
    if (pedals_.get (pedal, slot) == to) return;
    pedals_.at (pedal, slot).store (to, std::memory_order_relaxed);
    board_.valueChanged (pedal, slot, to);
}

void Engine::apply (ParamId p) noexcept
{
    const float v = heard_[static_cast<std::size_t> (p)] = moved (p);
    const auto amp = [&] (int knob) { for (auto& a : amps_) a->setParam (knob, v); };
    const auto cabinet = [&] (int knob, float to) { for (auto& c : cabinets_) c->setParam (knob, to); };
    switch (p)
    {
        case ParamId::Input:        input_.aim (fromDb (v), rampSteps_); break;
        case ParamId::Output:       output_.aim (fromDb (v), rampSteps_); break;
        case ParamId::AmpOn:
        case ParamId::AmpModel:
        case ParamId::CabOn:
        case ParamId::CabModel:     choose (false); break;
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
    if (! std::isfinite (v)) v = p.def;
    if (p.kind == PedalParam::Kind::On)
    {
        if (const bool on = v >= 0.5f; pedals_.isOn (pedal) != on)
        {
            pedals_.on (pedal).store (on, std::memory_order_relaxed);
            board_.switched (pedal, on);
        }
        return;
    }
    const float to = std::clamp (p.normalized (v), 0.0f, 1.0f);
    if (std::exchange (hands_[static_cast<std::size_t> (pedal)][static_cast<std::size_t> (p.slot)], to) != to) settlePedal (pedal, p.slot);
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
    takeNews();
    for (int done = 0; done < n;)
    {
        board_.begin();
        if (! board_.hasNews()) takePlan();
        const int run = board_.longestRun (std::min (n - done, maxBlock_));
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
        if (value (ParamId::Tuner) >= 0.5f) tuner_.listen (clean_.data(), run);
        c.beat = t.beat + (t.playing ? done * c.bpm / (60.0 * rate_) : 0.0);
        c.clean = clean_.data();
        board_.before (0, a, b, run, c);
        amp_.process (a, b, run, c, spareL_.data(), spareR_.data());
        cabinet_.process (a, b, run, c, spareL_.data(), spareR_.data());
        board_.after (a, b, run, c);
        board_.end (run);
        for (int i = 0; i < run; ++i)
        {
            const float g = output_.next() * mute_.next();
            a[i] *= g;
            b[i] *= g;
        }
        done += run;
    }
}

} // namespace poljin
