#include "Dynamics.h"
#include "Key.h"
#include "Shifter.h"
#include "pedals/DriveTools.h"
#include "unique/Listener.h"

namespace poljin {
using namespace tkt::drive;

namespace {

enum { Down, Up, Dry, Tone };

/** What both have in common: the hand on the strings, and rest. */
template <int Modes>
class Shifting : public DrivePedal<4, Modes>
{
protected:
    using Base = DrivePedal<4, Modes>;
    Shifting() noexcept : Base (tkt::PedalType::Railo) {}

    void prepareBase (double rate)
    {
        rate_ = rate;
        this->prepareKnobs (rate);
        top_.prepare (rate);
        hand_.prepare (rate);
        rests_ = static_cast<int> (0.3 * rate);
        rumble_.c = highPass (28, 0.7, rate);
    }
    void resetBase() noexcept
    {
        this->resetKnobs();
        top_.clear();
        hand_.reset();
        rumble_.clear();
        bright_.clear();
        quiet_ = rests_;
        this->mark();
        bright_.go (matchedLowPass (hz(), 0.7, rate_), 0);
    }
    /** Listens. False when nothing has come in for longer than a tape holds. */
    bool take (double x, float clean) noexcept
    {
        hand_.write (clean);
        quiet_ = std::abs (x) > 1.0e-6 ? 0 : std::min (quiet_ + 1, rests_);
        return quiet_ < rests_;
    }
    void tune (int samples) noexcept
    {
        if (this->turned (Tone)) bright_.go (matchedLowPass (hz(), 0.7, rate_), samples);
        this->mark();
    }
    double hz() const noexcept { return between (900, 9000, this->knob (Tone)); }

    pitch::Top top_;
    steam::Hand hand_;
    Biquad rumble_, bright_;
    double rate_ = 48000;
    int quiet_ = 0, rests_ = 1;
};

//==============================================================================
/** Two voices, one below and one above, each so many steps of the song's scale away. Which note is played says how many
    semitones that is, and the voice is the played sound itself at that distance, so it bends and shakes with the hand.
    On a chord there is no single note, and a third above a chord is another chord: there the voices go to the octave, which is
    never wrong.

    Hold has the key that was learned last, also after a bypass, a visit to another mode or a new sample rate: that lives through
    reset() and prepare(). Follow begins there as new, to the last bit. The learned key isn't saved with the project: a player who wants to be sure of the key chooses it by its name. */
class Harmony final : public Shifting<kKeyPlaces>
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Harmony&> (other); return true; }
    int key() const noexcept { return key_.root(); }

    void prepare (double sampleRate, int) override
    {
        prepareBase (sampleRate);
        listener_.prepare (sampleRate);
        tape_.prepare (sampleRate);
        for (auto& v : voices_) v.head.prepare (sampleRate);
        soon_ = perSample (0.004, sampleRate / Grid::kStep);
        later_ = perSample (0.012, sampleRate / Grid::kStep);
        fade_ = perSample (0.006, sampleRate / Grid::kStep);
        reset();
    }
    void reset() noexcept override
    {
        resetBase();
        listener_.reset();
        tape_.reset();
        if (place() == 1) key_.hold();
        key_.restart();
        choose();
        note_ = -1;
        other_ = -1;
        held_ = chord_ = otherFor_ = sinceStroke_ = 0;
        off_ = 0;
        known_ = false;
        for (auto& v : voices_) v.steps = stepsOf (v); // of both, before share() asks for them
        for (auto& v : voices_)
        {
            v.wanted = 0;
            v.semis = v.wanted = wantedFor (v);
            v.ratio = std::exp2 (v.semis / 12);
            v.head.reset (v.ratio);
            v.on = v.steps != 0 ? 1 : 0;
            v.gain.go (v.on * share(), 0);
        }
    }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            const D2 x (tame (l[i]), tame (r[i]));
            const auto clean = static_cast<float> (tame (context.clean[i]));
            const bool awake = take (0.5 * (x.left() + x.right()), clean);
            if (listener_.write (clean, hand_.level() > steam::Hand::kFloor)) follow();
            if (awake) tape_.write (top_ (0.5 * (x.left() + x.right())));
            if (grid_()) turn();
            double sum = 0;
            const bool struck = hand_.takeStruck();
            if (struck) { sinceStroke_ = 0; known_ = false; }
            for (auto& v : voices_)
            {
                const double gain = v.gain.next();
                if (! awake || (v.on <= 0 && v.steps == 0)) continue;
                if (struck) v.head.strike (v.ratio);
                sum += gain * v.head.read (tape_, v.ratio);
            }
            const D2 wet = awake ? bright_ (rumble_ (D2 (sum))) : D2 (0.0);
            if (! awake) { bright_.clear(); rumble_.clear(); top_.clear(); tape_.rest(); }
            give (x * D2 (kDry * knob (Dry)) + wet, l[i], r[i]);
        }
    }

private:
    static constexpr double kDry = 1.035, kWet = 0.75;
    struct OneVoice { pitch::Voice head; int knob = Down, sign = -1, steps = 0; double semis = 0, wanted = 0, ratio = 1, on = 0; Ramp gain; };

    /** 0, or 2 for a third to 7 for an octave: how many notes up the scale the voice stands. */
    int stepsOf (const OneVoice& v) const noexcept
    {
        const int place = static_cast<int> (std::lround (target (v.knob) * 6));
        return place == 0 ? 0 : place + 1;
    }
    double share() const noexcept { return kWet / std::sqrt (std::max (1.0, (voices_[0].steps != 0 ? 1.0 : 0.0) + (voices_[1].steps != 0 ? 1.0 : 0.0))); }
    double wantedFor (const OneVoice& v) const noexcept
    {
        if (v.steps == 0) return v.wanted;
        if (chord_ > kChord || note_ < 0) return 12 * v.sign;
        return key_.interval (note_, v.sign * v.steps);
    }

    int place() const noexcept { return static_cast<int> (std::lround (target (kMode) * (kKeyPlaces - 1))); }
    void choose() noexcept
    {
        const int at = place();
        if (at == 1) key_.hold();
        else if (at >= 2 && key_.root() != at - 2) key_.set (at - 2);
    }

    /** News of the pitch, every 4 ms. */
    void follow() noexcept
    {
        constexpr double dt = steam::Pitch::seconds();
        const bool one = listener_.single() && listener_.hz() > 0;
        sinceStroke_ += dt;
        if (! one)
        {
            // A new note is not clear at first, and one that dies away among others isn't either: what was heard after a stroke counts until the next.
            if (! known_) chord_ += hand_.ringing() ? dt : 0;
            held_ = 0;
            return;
        }
        chord_ = 0;
        const double at = 69 + 12 * std::log2 (listener_.hz() / 440) - off_;
        const int nearest = static_cast<int> (std::lround (at));
        if (nearest != note_ && (note_ < 0 || std::abs (at - note_) > 0.65))
        {
            // A string that is bent passes notes that don't belong. They get a partner of their own only if it stays there.
            otherFor_ = nearest == other_ ? otherFor_ + dt : 0;
            other_ = nearest;
            if (note_ < 0 || key_.has (nearest) || otherFor_ > 0.12 || sinceStroke_ < 0.10) { note_ = nearest; held_ = 0; otherFor_ = 0; }
        }
        held_ += dt;
        if (held_ > 0.05 && nearest == note_)
        {
            known_ = true;
            // The guitar may not be tuned to 440 Hz.
            off_ = std::clamp (off_ + 0.004 * (at - note_), -0.45, 0.45);
            if (place() == 0 && held_ < 1)
            {
                key_.hear (note_, held_ < 0.05 + 1.5 * dt ? 0.15 : dt); // a short note counts as well
                if (held_ < 0.05 + 1.5 * dt) key_.decide();
            }
        }
    }
    void turn() noexcept
    {
        tune (Grid::kStep);
        choose();
        const double full = share();
        for (auto& v : voices_)
        {
            const int steps = stepsOf (v);
            if (steps != 0 && v.steps == 0 && v.on <= 0) { v.steps = steps; v.semis = v.wanted = wantedFor (v); v.head.reset (std::exp2 (v.semis / 12)); }
            v.steps = steps;
            v.on = steps != 0 ? 1 : std::max (0.0, v.on - fade_);
            v.wanted = wantedFor (v);
            v.semis += (v.wanted - v.semis) * (sinceStroke_ < 0.08 ? soon_ : later_);
            if (std::abs (v.wanted - v.semis) < 0.002) v.semis = v.wanted;
            v.ratio = std::exp2 (v.semis / 12);
            const double to = steps != 0 ? full : 0;
            v.gain.go (v.gain.now + (to - v.gain.now) * fade_, Grid::kStep);
            if (std::abs (to - v.gain.to) < 1.0e-5) v.gain.go (to, Grid::kStep);
            if (steps == 0 && v.gain.to <= 0) v.on = 0;
        }
    }
    static constexpr double kChord = 0.09; // seconds

    steam::Pitch listener_;
    pitch::Tape tape_;
    pitch::Key key_;
    std::array<OneVoice, 2> voices_ { OneVoice { {}, Down, -1, 0, 0, 0, 1, 0, {} }, OneVoice { {}, Up, 1, 0, 0, 0, 1, 0, {} } };
    int note_ = -1, other_ = -1;
    double held_ = 0, chord_ = 0, otherFor_ = 0, sinceStroke_ = 0, off_ = 0, soon_ = 1, later_ = 1, fade_ = 1;
    bool known_ = false; ///< the note of the last stroke
};

//==============================================================================
/** The sound in three bands. All partials of a chord never repeat together within the time there is, but the few in a band nearly do. */
class Split
{
public:
    static constexpr std::size_t kBands = 3;
    void prepare (double rate) noexcept
    {
        for (auto& f : low_) f.c = lowPass (kFirst, 0.7071, rate);
        for (auto& f : rest_) f.c = highPass (kFirst, 0.7071, rate);
        for (auto& f : mid_) f.c = lowPass (kSecond, 0.7071, rate);
        for (auto& f : high_) f.c = highPass (kSecond, 0.7071, rate);
        clear();
    }
    void clear() noexcept { for (auto* two : { &low_, &rest_, &mid_, &high_ }) for (auto& f : *two) f.clear(); }
    std::array<double, kBands> operator() (double x) noexcept
    {
        const D2 rest = rest_[1] (rest_[0] (D2 (x)));
        return { low_[1] (low_[0] (D2 (x))).left(), mid_[1] (mid_[0] (rest)).left(), high_[1] (high_[0] (rest)).left() };
    }
private:
    static constexpr double kFirst = 280, kSecond = 900;
    std::array<Biquad, 2> low_, rest_, mid_, high_;
};

/** Everything that is played, up or down by as much as an octave, like a pedal under the foot. Up less Down is the pitch. While
    a knob moves the pitch glides with it, and where it stops near a semitone it settles on that, in tune with the band. In
    the middle there is only the untouched sound, not late at all. */
class PitchBend final : public Shifting<0>
{
public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const PitchBend&> (other); return true; }

    void prepare (double sampleRate, int) override
    {
        prepareBase (sampleRate);
        split_.prepare (sampleRate);
        for (auto& t : tapes_) t.prepare (sampleRate);
        for (auto& h : heads_) h.prepare (sampleRate);
        settle_ = perSample (0.045, sampleRate / Grid::kStep);
        close_ = perSample (0.008, sampleRate / Grid::kStep);
        reset();
    }
    void reset() noexcept override
    {
        resetBase();
        still_ = 1;
        was_ = raw();
        lean_ = nearest() - was_;
        aim (0);
        direct_.go (there(), 0);
        levels (0);
        split_.clear();
        for (auto& t : tapes_) t.reset();
        for (auto& h : heads_) h.reset (ratio_.now);
    }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            const D2 x (tame (l[i]), tame (r[i]));
            const double mono = 0.5 * (x.left() + x.right());
            const bool awake = take (mono, static_cast<float> (tame (context.clean[i])));
            if (awake)
            {
                const auto bands = split_ (top_ (mono));
                for (std::size_t b = 0; b < Split::kBands; ++b) tapes_[b].write (bands[b]);
            }
            else { top_.clear(); split_.clear(); for (auto& t : tapes_) t.rest(); }
            if (grid_()) turn();
            const double ratio = ratio_.next(), direct = direct_.next(), wet = wet_.next(), dry = dry_.next();
            const bool struck = hand_.takeStruck();
            D2 y = x * D2 (dry + wet * direct);
            if (awake && direct < 1)
            {
                if (struck) for (auto& h : heads_) h.strike (ratio);
                double sum = 0;
                for (std::size_t b = 0; b < Split::kBands; ++b) sum += heads_[b].read (tapes_[b], ratio);
                y = y + bright_ (rumble_ (D2 (sum))) * D2 (kLift * wet * (1 - direct));
            }
            else { bright_.clear(); rumble_.clear(); for (auto& h : heads_) h.reset (ratio); }
            give (y, l[i], r[i]);
        }
    }

private:
    double raw() const noexcept { return 12 * (knob (Up) - knob (Down)); }
    /** The semitone where a foot that stands still means to be. */
    double nearest() const noexcept { const double s = std::round (was_); return std::abs (was_ - s) < 0.35 ? s : was_; }
    double there() const noexcept { return std::abs (was_ + lean_) < 0.01 ? 1 : 0; }
    void aim (int samples) noexcept { ratio_.go (std::exp2 (std::clamp (was_ + lean_, -12.0, 12.0) / 12), samples); }
    /** As loud at every setting of Dry, and also where both are the same sound and add up. */
    void levels (int samples) noexcept
    {
        const double dry = 0.87 * knob (Dry), wet = 1 - 0.3 * knob (Dry), both = std::sqrt (dry * dry + wet * wet + 2 * direct_.to * dry * wet);
        dry_.go (dry / both, samples);
        wet_.go (wet / both, samples);
    }
    void turn() noexcept
    {
        tune (Grid::kStep);
        const double now = raw();
        still_ = std::abs (now - was_) > 1.0e-7 ? 0 : still_ + Grid::kStep / rate_;
        was_ = now;
        lean_ += ((still_ > 0.12 ? nearest() - was_ : 0) - lean_) * settle_;
        if (still_ > 0.12 && std::abs (nearest() - was_ - lean_) < 0.001) lean_ = nearest() - was_;
        aim (Grid::kStep);
        const double to = there(), next = direct_.now + (to - direct_.now) * close_;
        direct_.go (std::abs (to - next) < 0.001 ? to : next, Grid::kStep);
        levels (Grid::kStep);
    }

    static constexpr double kLift = 1.07; ///< what the bands lose at their edges, where each stands in a phase of its own

    Split split_;
    std::array<pitch::Tape, Split::kBands> tapes_;
    std::array<pitch::Voice, Split::kBands> heads_;
    Ramp ratio_, direct_, wet_, dry_;
    double was_ = 0, lean_ = 0, still_ = 0, settle_ = 1, close_ = 1;
};

} // namespace

std::unique_ptr<tkt::Processor> makeHarmony() { return std::make_unique<Harmony>(); }
std::unique_ptr<tkt::Processor> makePitchBend() { return std::make_unique<PitchBend>(); }
int keyOf (const tkt::Processor& harmony) noexcept { return static_cast<const Harmony&> (harmony).key(); }

} // namespace poljin
