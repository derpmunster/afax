// Knobs that glide, and the filter, are Takatalvi's (pedals/SpaceKit.h, tone/Filters.h).
#include "Tones.h"
#include "Unique.h"
#include "engine/Pedals.h"
#include "pedals/SpaceKit.h"
#include "space/Memory.h"

namespace poljin {
using namespace tkt::tone;

namespace {

/** Two short all-pass filters: as loud as what goes in, and unlike it. */
class Unlike
{
public:
    void prepare (double rate)
    {
        const std::array<double, 2> seconds { 0.0073, 0.0119 };
        for (std::size_t k = 0; k < 2; ++k) line_[k].assign (static_cast<std::size_t> (seconds[k] * rate), 0.0);
        clear();
    }
    void clear() noexcept { for (auto& l : line_) std::fill (l.begin(), l.end(), 0.0); at_ = {}; }
    double operator() (double x) noexcept
    {
        for (std::size_t k = 0; k < 2; ++k)
        {
            double& z = line_[k][at_[k]];
            const double v = x + 0.55 * z, y = z - 0.55 * v;
            z = v;
            if (++at_[k] >= line_[k].size()) at_[k] = 0;
            x = y;
        }
        return x;
    }
private:
    std::array<std::vector<double>, 2> line_;
    std::array<std::size_t, 2> at_ {};
};

/** A pick that nobody took for a stroke still jumps out of the highs. It is known here before it comes through the door, so only the highs step back
    then, and grow again like the rest. While nothing jumps the sound goes through untouched. */
class Pick
{
public:
    void prepare (double rate, double late) noexcept
    {
        high_[0].c = highPass (2600, 0.54, rate);
        high_[1].c = highPass (2600, 1.31, rate);
        under_ = 1 - std::exp (-2 * kPi * 700 / rate);
        quickly_ = perSample (0.0015, rate);
        slowly_ = perSample (0.250, rate);
        falls_ = perSample (0.020, rate);
        down_ = perSample (0.003, rate);
        up_ = perSample (0.120, rate);
        stays_ = static_cast<int> ((late + 0.012) * rate);
        clear();
    }
    void clear() noexcept { for (auto& f : high_) f.clear(); low_ = D2 (0.0); quick_ = slow_ = 0; gain_ = 1; hold_ = 0; }
    /** What is left of the highs now. */
    double gain() const noexcept { return gain_; }
    /** `ahead`: what comes in. `x`: what goes through the door now. */
    D2 operator() (double ahead, D2 x) noexcept
    {
        const double h = high_[1] (high_[0] (D2 (ahead))).left();
        quick_ += (h * h - quick_) * quickly_;
        slow_ += (quick_ - slow_) * (quick_ > slow_ ? slowly_ : falls_);
        if (slow_ < 1e-14) slow_ = 0;
        const double ratio = 2 * (slow_ + 1e-9) / (quick_ + 1e-9), want = std::min (1.0, ratio); // a power, so that twice the jump in dB is taken away
        if (want < gain_) { gain_ += (want - gain_) * down_; hold_ = stays_; }
        else if (hold_ > 0) --hold_;
        else if (gain_ < 1) { gain_ += (want - gain_) * up_; if (gain_ > 0.9999) gain_ = 1; }
        low_ = low_ + (x - low_) * D2 (under_);
        return gain_ == 1 ? x : low_ + (x - low_) * D2 (gain_);
    }
private:
    std::array<Biquad, 2> high_;
    D2 low_;
    double under_ = 1, quickly_ = 1, slowly_ = 1, falls_ = 1, down_ = 1, up_ = 1, quick_ = 0, slow_ = 0, gain_ = 1;
    int stays_ = 0, hold_ = 0;
};

//==============================================================================
/** Rise: the sound itself comes 18 ms late, so that a door can shut before the pick is there and open slowly after it. What
    was behind the door at that moment goes on: its tones were found while it rang, and oscillators play them on, in phase, up to
    where the chord would have risen and then away. So every stroke rises in full, however soon the next one comes.

    Hold: a chord that is let ring for a fifth of a second is taken up by the same oscillators, and stays. Single notes pass
    it by, also those of a lead that ring into each other: what counts is how much louder a tone is after the stroke than before. */
class Kaamos final : public Processor
{
public:
    Kaamos() noexcept { for (std::size_t k = 0; k < kKnobs; ++k) target_[k] = static_cast<double> (pedalInfo (PedalType::Kaamos).knobs[k].def); }
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Kaamos&> (other); return true; }
    int latencySamples() const noexcept override { return 0; }

    void prepare (double rate, int maxBlock) override
    {
        rate_ = rate;
        tick_ = steam::tickSamples (rate);
        every_ = few::samplesEach (rate);
        low_ = rate / every_;
        for (auto& k : knobs_) k.prepare (rate);
        down_.prepare (rate, every_, 4600);
        up_.prepare (every_);
        spectrum_.prepare (low_);
        bands_.prepare (low_);
        hand_.prepare (rate);
        late_ = static_cast<int> (std::lround (kLate * rate));
        line_.prepare (late_ + 1, maxBlock, rate);
        unlike_.prepare (rate);
        pick_.prepare (rate, kLate);
        thin_.c = highPass (45, 0.7, rate);
        reset();
    }
    void reset() noexcept override
    {
        for (std::size_t k = 0; k < kKnobs; ++k) { knobs_[k].aim (target_[k]); knobs_[k].snap(); }
        hand_.reset();
        rng_ = tkt::Rng (11, 11);
        at_ = 0;
        slow_ = 0;
        turn_ = 0;
        rest();
        quiet_ = 0;
        hold_ = place_ == 1 ? 1 : 0;
        in_ = kUsual;
        out_ = kUsual * 0.5;
        tune (0);
    }
    void setParam (int index, float value) noexcept override
    {
        double v = 0;
        if (! readParam (value, v)) return;
        if (index >= 0 && index < kKnobs)
        {
            target_[static_cast<std::size_t> (index)] = v;
            knobs_[static_cast<std::size_t> (index)].aim (v);
        }
        else if (index == kKaamosPlace) place_ = static_cast<int> (std::lround (v * (kKaamosModes - 1)));
    }

    void process (float* l, float* r, int n, const Context& c) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            for (auto& k : knobs_) k.next();
            const D2 x (tame (l[i]), tame (r[i]));
            const double clean = tame (c.clean[i]), loud = std::max ({ std::abs (x.left()), std::abs (x.right()), std::abs (clean) });
            if (resting())
            {
                if (loud < kNothing) { give (x * D2 (dryFor (knobs_[Blend].now())), l[i], r[i]); continue; }
                quiet_ = 0;
                tune (0);
            }
            hand_.write (static_cast<float> (clean));
            struck_ = hand_.takeStruck() || struck_;
            let_ = hand_.takeLet() || let_;
            loudest_ = std::max (loudest_, loud);
            const double mono = 0.5 * (x.left() + x.right());
            heard_ += mono * mono;

            if (at_ == 0) onTick();
            at_ = (at_ + 1) % tick_;

            if (down_ (D2 (mono, clean)))
            {
                spectrum_.push (static_cast<float> (down_.now().left()), static_cast<float> (down_.now().right()));
                if (hold_ < 1) bands_.push (down_.now().left());
                float a = 0, b = 0;
                for (auto& v : voices_) if (v.tones.on()) v.tones.next (static_cast<float> (v.gain.next()), a, b);
                up_.push (a, b);
                if (++slow_ >= kaamos::Tones::kSlow / static_cast<int> (kVoices))
                {
                    slow_ = 0;
                    turn_ = (turn_ + 1) % kVoices;
                    if (auto& v = voices_[turn_]; v.tones.on()) v.tones.wander (knobs_[Width].now(), low_);
                }
            }

            const std::array<float, 2> both { static_cast<float> (x.left()), static_cast<float> (x.right()) };
            line_.push (both.data());
            D2 wet = up_.next();
            if (hold_ < 1) open_ = static_cast<int> (0.25 * rate_); // and until the all-pass filters have rung out
            if (open_ > 0)
            {
                --open_;
                const D2 open = pick_ (mono, D2 (static_cast<double> (line_.at<true> (0, late_ + 1)), static_cast<double> (line_.at<true> (1, late_ + 1)))) * D2 (door_.next());
                const double other = side_.next() * unlike_ (0.5 * (open.left() + open.right()));
                wet = wet + open + D2 (other, -other);
            }
            wet = bright_ (thin_ (wet)) * D2 (lift_.next());
            given_ += 0.5 * (wet.left() * wet.left() + wet.right() * wet.right());
            loudest_ = std::max ({ loudest_, std::abs (wet.left()), std::abs (wet.right()) });
            give (x * D2 (dry_.next()) + wet * D2 (wet_.next()), l[i], r[i]);
        }
    }

private:
    enum Knob { Rise, HoldKnob, Width, Tone, Blend, kKnobs };
    static constexpr std::size_t kVoices = 8;
    static constexpr double kLate = 0.018, kShut = 0.010, kPick = 0.026, ///< the door stays shut until the brightest of the pick is over
                             kNothing = 1.0e-7;
    static constexpr int kNone = 1 << 20;
    static constexpr double kLetSeen = 0.035; ///< a hand on the strings is known that much later
    static constexpr double kLook = 0.18;     ///< after the stroke: then it is known what sounds
    static constexpr float kLeast = 0.004f;  ///< a tone that is softer is no string: -48 dBFS
    static constexpr double kFirst = 0.15, kAgain = 0.22; ///< over a held chord it takes two looks that agree
    static constexpr double kUsual = 0.0158; ///< -18 dBFS, squared

    struct Voice
    {
        kaamos::Tones tones;
        Ramp gain;
        bool pad = false, leaves = false;
        int low = 0; ///< the held chord's lowest note
        float size = 0; ///< and how large its largest tone was
        double in = 0, inSeconds = 0.01, risen = 0, fade = 1, leave = 1, leaveSeconds = 0.03, held = 0;
    };
    /** A chord whose tones were not known yet when the next one was struck. */
    struct Owed { std::int64_t from = -1; double risen = 0; kaamos::Bands::Row then {}; }; ///< and how it sounded right before that

    static void give (D2 y, float& l, float& r) noexcept { l = static_cast<float> (y.left()); r = static_cast<float> (y.right()); }
    static double eased (double x) noexcept { return tkt::space::eased (std::clamp (x, 0.0, 1.0)); }
    bool resting() const noexcept { return quiet_ > 0.6 * rate_; }

    /** Under a solo the held chord is well behind it. Where the untouched sound goes, from the middle of Blend on, the chord comes forward. */
    static double padLoud (double knob, double blend) noexcept
    {
        const double alone = eased (2 * blend - 1), under = -19 + 14 * knob;
        return fromDb (under + alone * (-4 + 4 * knob - under));
    }
    /** In Rise the untouched sound has the pick in it, so it goes early. Over a held chord it stays until the middle. */
    double dryFor (double blend) const noexcept
    {
        const double rest = 1 - blend, rise = rest * rest * rest * rest;
        return rise + hold_ * (tkt::space::addedDry (blend) - rise);
    }
    double wetFor (double blend) const noexcept
    {
        const double rest = 1 - blend, dry = rest * rest * rest * rest, rise = std::sqrt (1 - dry * dry);
        return rise + hold_ * (tkt::space::addedWet (blend) - rise);
    }

    void rest() noexcept
    {
        down_.clear();
        up_.clear();
        at_ = 0;
        spectrum_.clear();
        bands_.clear();
        line_.clear();
        unlike_.clear();
        pick_.clear();
        open_ = 0;
        thin_.clear();
        bright_.clear();
        for (auto& v : voices_) { v.tones.silence(); v.leaves = false; v.gain.go (0, 0); }
        owed_ = {};
        strokeAt_ = kLongAgo;
        shut_ = 0;
        shuts_ = kShut;
        risen_ = 1;
        heard_ = given_ = loudest_ = 0;
        struck_ = let_ = false;
        free_ = taken_ = true;
        duck_ = 1;
        off_ = 0;
        seen_ = {};
        largest_ = 0;
        notesCount_ = more_ = 0;
        heardOf_ = kNone;
        chordAhead_ = false;
    }

    void tune (int samples) noexcept
    {
        if (samples == 0 || knobs_[Tone].now() != toneFor_)
        {
            toneFor_ = knobs_[Tone].now();
            bright_.go (matchedLowPass (900 * std::pow (12.0, toneFor_), 0.6, rate_), samples);
        }
        dry_.go (dryFor (knobs_[Blend].now()), samples);
        wet_.go (wetFor (knobs_[Blend].now()), samples);
        side_.go (0.8 * knobs_[Width].now(), samples);
        door_.go (door(), samples);
        const double lift = 0.94 * std::sqrt (std::clamp (in_ / out_, 0.25, 8.0));
        lift_.go (lift + hold_ * (1 - lift), samples);
    }
    double door() const noexcept { return (1 - hold_) * eased (risen_) * (shut_ > 0 ? eased (shut_) : 1); }

    void onTick() noexcept
    {
        const double ticks = rate_ / tick_, passed = 1 / ticks;
        const bool sounds = loudest_ >= kNothing;
        quiet_ = sounds ? 0 : quiet_ + tick_;
        loudest_ = 0;
        if (resting()) { rest(); hand_.reset(); return; }

        const double now = heard_ / tick_;
        bands_.tick (pick_.gain());
        // As loud as what goes in, over some seconds of playing
        if ((now > 1e-7 || given_ > 1e-7 * tick_) && hold_ <= 0)
        {
            const double k = perSample (3.5, ticks);
            const double lift = lift_.to * lift_.to;
            in_ += (now - in_) * k;
            out_ += (given_ / tick_ / lift - out_) * k;
        }
        // Switched off, the pedal hears nothing while the strings go on: what is held goes.
        off_ = heard_ <= 0 && hand_.ringing() ? off_ + passed : 0;
        heard_ = given_ = 0;

        const double to = place_ == 1 ? 1 : 0;
        hold_ = to > hold_ ? std::min (to, hold_ + passed / 0.03) : std::max (to, hold_ - passed / 0.03);

        // The door
        const double rise = passed / riseSeconds (knobs_[Rise].now());
        if (shut_ > 0)
        {
            shut_ -= passed / shuts_;
            if (shut_ <= 0) { shut_ = 0; risen_ = -std::min (0.2, kPick / riseSeconds (knobs_[Rise].now())); }
        }
        else risen_ = std::min (1.0, risen_ + rise);

        const auto written = spectrum_.written();
        if (struck_)
        {
            if (! free_ && place_ == 0) follow (0.010, kShut);
            strokeAt_ = written;
            if (place_ == 1) spectrum_.ask (written + static_cast<std::int64_t> ((held() != nullptr ? kFirst : kLook) * low_));
            seen_ = {};
            heardOf_ = kNone;
            chordAhead_ = false;
            free_ = taken_ = false;
            looks_ = more_ = 0;
            shuts_ = std::clamp (kLate - 0.002 - hand_.age(), 0.003, kShut); // before the pick is there
            if (shut_ <= 0) shut_ = 1;
        }
        else if (let_ && ! free_)
        {
            if (place_ == 0) follow (kLetSeen, 0.04);
            free_ = true;
        }
        struck_ = let_ = false;

        if (spectrum_.work()) onTones();
        else if (heardOf_ < notesCount_) hearNote();

        for (auto& v : voices_) if (v.tones.on()) go (v, passed, rise);
        const double under = chordAhead_ && ! taken_ ? 0.3 : 1;
        largest_ *= static_cast<float> (std::exp (-0.35 * passed)); // 3 dB a second
        duck_ += (under - duck_) * perSample (0.05, ticks);
        tune (tick_);
    }

    /** The next chord is struck, or a hand stops this one: it goes on by itself, as it was so long ago. */
    void follow (double ago, double seconds) noexcept
    {
        const auto then = bands_.before (static_cast<int> (ago * rate_ / tick_), static_cast<int> (0.008 * rate_ / tick_));
        if (spectrum_.middle() >= strokeAt_ + static_cast<std::int64_t> (0.03 * low_))
        {
            const double ahead = static_cast<double> (spectrum_.written() - spectrum_.middle()) + (up_.late() + down_.late() - late_) / every_;
            if (auto* v = begin (ahead, &then)) { v->risen = std::max (0.0, risen_); v->inSeconds = seconds; }
        }
        else owe ({ strokeAt_, std::max (0.0, risen_), then });
    }
    void owe (Owed o) noexcept { if (owed_.from == -1) owed_ = o; }

    /** `then`: how it sounded where the voice takes over from the strings. */
    Voice* begin (double ahead, const kaamos::Bands::Row* then) noexcept
    {
        if (spectrum_.first().count == 0) return nullptr;
        Voice* best = nullptr;
        int on = 0;
        for (auto& v : voices_) { if (! v.tones.on()) best = &v; else on += ! v.leaves; }
        if (best == nullptr) return nullptr;
        if (on + 2 >= static_cast<int> (kVoices)) // one has to go, so that there is room for the next
        {
            Voice* least = nullptr;
            for (auto& v : voices_) if (v.tones.on() && ! v.leaves && (least == nullptr || v.gain.to < least->gain.to)) least = &v;
            leave (*least, 0.04);
        }
        std::array<float, ear::Spectrum::kMost> left;
        if (then != nullptr) left = bands_.left (spectrum_.first(), *then);
        best->tones.start (spectrum_.first(), ahead, then != nullptr ? &left : nullptr, low_, knobs_[Width].now(), rng_);
        best->pad = best->leaves = false;
        best->in = best->risen = best->held = 0;
        best->fade = best->leave = 1;
        best->gain.go (0, 0);
        return best;
    }
    static void leave (Voice& v, double seconds) noexcept { if (! v.leaves || v.leaveSeconds > seconds) { v.leaves = true; v.leaveSeconds = seconds; } }

    void go (Voice& v, double passed, double rise) noexcept
    {
        v.in = std::min (1.0, v.in + passed / v.inSeconds);
        double loud = 1;
        if (v.pad)
        {
            v.risen = std::min (1.0, v.risen + std::min (rise, passed / 0.15));
            v.held += passed;
            if (v.held > padSeconds (knobs_[HoldKnob].now())) v.fade *= std::exp (-6.9 * passed / kPadLeaves);
            if (place_ != 1) leave (v, 0.1);
            if (off_ > 0.06) leave (v, 1.2);
            loud = padLoud (knobs_[HoldKnob].now(), knobs_[Blend].now()) * duck_;
        }
        else
        {
            if (v.risen < 1) v.risen = std::min (1.0, v.risen + rise);
            else v.fade *= std::exp (-6.9 * passed / ringSeconds (knobs_[HoldKnob].now()));
            if (place_ != 0) leave (v, 0.1);
        }
        if (v.leaves) v.leave -= passed / v.leaveSeconds;
        const double gain = eased (v.in) * eased (v.risen) * eased (v.leave) * v.fade * loud;
        if (v.fade < 1e-6 || v.leave <= 0) { v.tones.silence(); v.gain.go (0, 0); return; }
        v.gain.go (gain, tick_ / every_);
    }

    /** News of what sounds. */
    void onTones() noexcept
    {
        const double seconds = static_cast<double> (spectrum_.middle() + ear::Spectrum::kSize / 2 - strokeAt_) / low_;
        if (owed_.from != -1 && spectrum_.middle() >= owed_.from + static_cast<std::int64_t> (0.05 * low_))
        {
            if (auto* v = begin (0, &owed_.then)) { v->risen = 0.5 * owed_.risen; v->inSeconds = 0.04; }
            owed_ = {};
        }
        if (more_ > 0 && place_ == 1 && hand_.ringing())
        {
            --more_;
            for (auto& v : voices_) if (v.tones.on() && v.pad && ! v.leaves) v.tones.hear (spectrum_.first(), low_);
        }
        if (place_ != 1 || taken_ || off_ > 0 || ! hand_.ringing() || seconds < 0.1) return;
        notesCount_ = ear::notesOf (spectrum_.second().peaks.data(), spectrum_.second().count, notes_);
        lookAt_ = seconds;
        if (held() != nullptr && spectrum_.answersAsked() && seconds < kAgain - 0.001) spectrum_.ask (strokeAt_ + static_cast<std::int64_t> (kAgain * low_));
        heardOf_ = 0;
        if (notesCount_ == 0) decide();
    }
    /** How loud one of the notes was right before the stroke, right after it, and is now. One at every tick, so that no block pays for all. */
    void hearNote() noexcept
    {
        const auto k = static_cast<std::size_t> (heardOf_);
        const auto at = [&] (double seconds) { return static_cast<std::int64_t> (seconds * low_); };
        before_[k] = spectrum_.sizeAt (notes_[k].hz, strokeAt_ - at (0.060));
        after_[k] = spectrum_.sizeAt (notes_[k].hz, strokeAt_ + at (0.075));
        notes_[k].size = spectrum_.sizeAt (notes_[k].hz, spectrum_.written() - at (0.042));
        if (++heardOf_ == notesCount_) decide();
    }
    void decide() noexcept
    {
        heardOf_ = kNone;
        if (taken_ || off_ > 0 || ! hand_.ringing()) return;
        const Seen now = grounds();
        const Voice* over = held();
        const bool early = lookAt_ < (over != nullptr ? kFirst : kLook) - 0.001;
        bool chord = over == nullptr ? now.isChord() : now.replaces (*over);
        if (early) { chordAhead_ = chord; return; }
        if (over != nullptr)
        {
            // Once more, and at least two of the notes that began are the same.
            const bool before = seen_.at > 0 && lookAt_ > seen_.at + 0.05;
            chordAhead_ = chord;
            if (chord && ! (before && now.agrees (seen_))) { if (seen_.at <= 0 || before) { seen_ = now; seen_.at = lookAt_; } chord = false; }
            else if (! chord) seen_ = {};
        }
        if (chord)
        {
            taken_ = true;
            for (auto& v : voices_) if (v.tones.on()) leave (v, 0.2 + riseSeconds (knobs_[Rise].now()));
            if (auto* v = begin (0, nullptr)) { v->pad = true; v->inSeconds = 0.05; v->low = now.lowest; v->size = now.size; more_ = 5; }
        }
        else if (++looks_ >= (over != nullptr ? 4 : 3)) taken_ = true;
    }
    const Voice* held() const noexcept
    {
        for (auto& v : voices_) if (v.tones.on() && v.pad && ! v.leaves && v.fade > 0.05) return &v;
        return nullptr;
    }

    /** What a look found: the notes that somebody plays, as far as they can be told from what else a string gives. */
    struct Seen
    {
        double at = 0;
        std::array<int, 8> fresh {}; ///< those that the stroke began, lowest first
        int count = 0, all = 0, louder = 0, lowest = kNone;
        float size = 0;

        /** Two strings struck together, or three that sound. */
        bool isChord() const noexcept { return louder >= 2 || all >= 3; }
        /** Over a held chord a lead is played whose notes ring into each other. There it takes three that begin with the stroke, or two with a bass, or an
            arpeggio over a bass: as low as the held chord's or lower. */
        bool replaces (const Voice& held) const noexcept
        {
            const int bass = std::max (held.low + 5, 52);
            return count >= 3 || (count >= 2 && fresh[0] <= bass) || (all >= 3 && count >= 1 && lowest <= bass);
        }
        bool agrees (const Seen& other) const noexcept
        {
            int same = 0;
            for (int i = 0; i < count; ++i) for (int k = 0; k < other.count; ++k) if (fresh[static_cast<std::size_t> (i)] == other.fresh[static_cast<std::size_t> (k)]) { ++same; break; }
            return same >= std::min (2, count);
        }
    };
    /** Not a note of its own: what is far softer than the playing, a partial of a lower one, and what lies within a tone of a louder one, because a string
        that is bent stands there twice. */
    Seen grounds() noexcept
    {
        Seen out;
        for (int i = 0; i < notesCount_; ++i) out.size = std::max (out.size, notes_[static_cast<std::size_t> (i)].size);
        largest_ = std::max (largest_, out.size);
        const Voice* over = held();
        const float least = std::max ({ 0.17f * out.size, 0.1f * largest_, over != nullptr ? 0.1f * over->size : 0.0f, kLeast });
        int last = -9;
        for (int i = 0; i < notesCount_; ++i)
        {
            const auto k = static_cast<std::size_t> (i);
            const auto& n = notes_[k];
            if (n.size < least) continue;
            bool own = true;
            for (int j = 0; j < notesCount_ && own; ++j)
            {
                const auto& o = notes_[static_cast<std::size_t> (j)];
                if (j == i || o.size < 0.3f * least) continue;
                const double times = n.hz / o.hz, whole = std::round (times);
                if (whole >= 2 && std::abs (times / whole - 1) < (whole == 2 ? 0.035 : whole <= 6 ? 0.025 : 0.012)) own = false; // no fret lies there, only a bend
                else if (std::abs (o.midi - n.midi) <= 2 && (o.size > n.size || (o.size == n.size && j < i))) own = false;
            }
            if (! own) continue;
            ++out.all;
            out.lowest = std::min (out.lowest, n.midi);
            out.louder += after_[k] > 1.25f * before_[k];
            if (after_[k] > 1.6f * before_[k] && n.midi != last) { out.fresh[static_cast<std::size_t> (out.count++)] = n.midi; last = n.midi; }
        }
        return out;
    }

    static constexpr std::int64_t kLongAgo = -(std::int64_t { 1 } << 40);

    std::array<double, kKnobs> target_ {};
    std::array<tkt::space::Glide, kKnobs> knobs_;
    few::Down down_;
    few::Up up_;
    ear::Spectrum spectrum_;
    kaamos::Bands bands_;
    ear::Strokes hand_;
    Memory<float, 2> line_;
    Unlike unlike_;
    Pick pick_;
    Biquad thin_, bright_;
    std::array<Voice, kVoices> voices_;
    std::array<ear::Note, 8> notes_ {};
    std::array<float, 8> before_ {}, after_ {};
    Owed owed_;
    Ramp dry_, wet_, side_, door_, lift_;
    tkt::Rng rng_ { 11, 11 };
    std::size_t turn_ = 0;
    Seen seen_;
    float largest_ = 0;       ///< of the notes in the last seconds
    std::int64_t strokeAt_ = kLongAgo;
    double rate_ = 48000, low_ = 12000, heard_ = 0, given_ = 0, loudest_ = 0, in_ = kUsual, out_ = kUsual, shut_ = 0, shuts_ = kShut, risen_ = 1, hold_ = 0, duck_ = 1, off_ = 0, toneFor_ = -1, quiet_ = 0;
    int tick_ = 16, every_ = 4, at_ = 0, slow_ = 0, late_ = 0, place_ = 0, notesCount_ = 0, heardOf_ = kNone, looks_ = 0, open_ = 0;
    int more_ = 0;            ///< frames in which the held chord is heard once more
    bool struck_ = false, let_ = false;
    bool free_ = true;        ///< the last stroke has already gone on by itself
    double lookAt_ = 0;       ///< how long after the stroke
    bool taken_ = true;       ///< it is known whether the last stroke was a chord
    bool chordAhead_ = false; ///< it looks like a new one
};

} // namespace

std::unique_ptr<Processor> makeKaamos() { return std::make_unique<Kaamos>(); }

} // namespace poljin
