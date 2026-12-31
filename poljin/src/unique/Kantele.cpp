// Knobs that glide, and the filter, are Takatalvi's (pedals/SpaceKit.h, tone/Filters.h).
#include "Ear.h"
#include "Strings.h"
#include "Strokes.h"
#include "Unique.h"
#include "dynamics/Key.h"
#include "engine/Pedals.h"
#include "pedals/SpaceKit.h"

namespace poljin {
using namespace tkt::tone;
using kantele::Strings;

namespace {

/** How far from A = 440 the guitar is tuned, from the ground tones of the notes that sound. Only a tone that stands still from one look to the next counts, so a bend on
    its way or a vibrato says little, and what it says is the mean of some thirty seconds of playing: a harp isn't tuned again for one note. */
class Tuning
{
public:
    static constexpr double kMost = 35;
    void clear() noexcept { *this = {}; }
    double cents() const noexcept { return now_; }
    /** The nearest note, on a guitar that is tuned like this. */
    int noteOf (double hz) const noexcept { return static_cast<int> (std::lround (69 + 12 * std::log2 (hz / 440) - now_ / 100)); }
    void hear (const ear::Note* notes, int count, float least) noexcept
    {
        std::array<double, 8> hz {};
        double x = 0, y = 0, all = 0;
        for (int i = 0; i < count; ++i)
        {
            const auto& n = notes[i];
            if (n.size < least) continue;
            hz[static_cast<std::size_t> (i)] = n.hz;
            const bool still = std::any_of (before_.begin(), before_.end(), [&] (double b) { return std::abs (n.hz - b) < 0.0018 * n.hz; }); // 3 cents
            if (! still) continue;
            // A cent of a low note is a smaller part of what the frame can tell apart.
            const double turn = 2 * tkt::tone::kPi * 12 * std::log2 (n.hz / 440), counts = static_cast<double> (n.size) * std::min (1.0, n.hz / 200);
            x += counts * std::cos (turn);
            y += counts * std::sin (turn);
            all += counts;
        }
        before_ = hz;
        if (all <= 0) return;
        const double stays = std::exp (-ear::Spectrum::kSeconds / kRemembers);
        x_ = x_ * stays + x / all;
        y_ = y_ * stays + y / all;
        looks_ = looks_ * stays + 1;
        if (std::hypot (x_, y_) < std::max (2.0, kAgrees * looks_)) return; // not yet sure, or everything is bent
        double to = 100 / (2 * tkt::tone::kPi) * std::atan2 (y_, x_);
        if (std::abs (to) > 43 && to * now_ < 0) to = -to; // half way between two notes: stay on the side where it is
        to_ = std::clamp (to, -kMost, kMost);
    }
    /** Goes there, at most a fifth of a semitone in a second. */
    void pass (double seconds) noexcept { now_ += std::clamp ((to_ - now_) * std::min (1.0, seconds / 0.3), -20 * seconds, 20 * seconds); }

private:
    std::array<double, 8> before_ {};
    static constexpr double kRemembers = 30, kAgrees = 0.7; ///< seconds, and how much of all looks have to say the same
    double x_ = 0, y_ = 0, looks_ = 0, to_ = 0, now_ = 0;
};

/** Strings that ring along. For 70 ms after a stroke they hear everything, and later only a little, so they answer what is played and don't drone under a
    held note. Then those that took up most get a soft touch, one after the other: that lets a string sound with its own ground tone when
    it was woken by an overtone, and is what makes a harmony out of a single line. */
class Kantele final : public Processor
{
public:
    Kantele() noexcept { for (std::size_t k = 0; k < kKnobs; ++k) target_[k] = static_cast<double> (pedalInfo (PedalType::Kantele).knobs[k].def); }
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Kantele&> (other); return true; }
    int latencySamples() const noexcept override { return 0; }
    int key() const noexcept { return key_.root(); }
    double tuned() const noexcept { return tuning_.cents(); }

    void prepare (double rate, int) override
    {
        rate_ = rate;
        tick_ = steam::tickSamples (rate);
        every_ = few::samplesEach (rate);
        low_ = rate / every_;
        for (auto& k : knobs_) k.prepare (rate);
        down_.prepare (rate, every_, 4600);
        up_.prepare (every_);
        spectrum_.prepare (low_);
        hand_.prepare (rate);
        strings_.prepare (low_);
        reset();
    }
    /** What was learned of the key lives on for Hold, as in Railo. */
    void reset() noexcept override
    {
        for (std::size_t k = 0; k < kKnobs; ++k) { knobs_[k].aim (target_[k]); knobs_[k].snap(); }
        if (keyPlace() == 1) key_.hold();
        key_.restart();
        choose();
        at_ = 0;
        quiet_ = 0;
        turn_ = 0;
        tuning_.clear();
        rest();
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
        else if (index == kKantelePlace) place_ = static_cast<int> (std::lround (v * (kKantelePlaces - 1)));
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
                if (loud < kNothing) { give (x * D2 (tkt::space::addedDry (knobs_[Blend].now())), l[i], r[i]); continue; }
                quiet_ = 0;
                tune (0);
            }
            hand_.write (static_cast<float> (clean));
            struck_ = hand_.takeStruck() || struck_;
            loudest_ = std::max (loudest_, loud);
            const double mono = 0.5 * (x.left() + x.right());
            if (at_ == 0) onTick();
            at_ = (at_ + 1) % tick_;

            if (down_ (D2 (mono, clean)))
            {
                const auto in = static_cast<float> (down_.now().left()), string = static_cast<float> (down_.now().right());
                spectrum_.push (string, 0);
                heard_ = std::max (heard_, static_cast<double> (std::abs (in)));
                float a = 0, b = 0;
                strings_.next (in * static_cast<float> (drive_.next()), a, b);
                up_.push (a, b);
            }
            const D2 wet = bright_ (up_.next());
            loudest_ = std::max ({ loudest_, std::abs (wet.left()), std::abs (wet.right()) });
            give (x * D2 (dry_.next()) + wet * D2 (wet_.next()), l[i], r[i]);
        }
    }

private:
    enum Knob { Ring, Touch, Range, Tone, Blend, kKnobs };
    static constexpr double kNothing = 1.0e-7, kBurst = 0.070, kWet = 0.456;
    static constexpr int kTouched = 6;

    static void give (D2 y, float& l, float& r) noexcept { l = static_cast<float> (y.left()); r = static_cast<float> (y.right()); }
    bool resting() const noexcept { return quiet_ > 0.6 * rate_; }
    bool chordMode() const noexcept { return place_ >= kKeyPlaces; }
    int keyPlace() const noexcept { return place_ % kKeyPlaces; }
    void choose() noexcept
    {
        const int at = keyPlace();
        if (at == 1) key_.hold();
        else if (at >= 2 && key_.root() != at - 2) key_.set (at - 2);
    }

    void rest() noexcept
    {
        down_.clear();
        up_.clear();
        at_ = 0;
        spectrum_.clear();
        hand_.reset();
        bright_.clear();
        strings_.clear();
        drive_.go (0, 0);
        since_ = 1e9;
        level_ = heard_ = loudest_ = loudThen_ = 0;
        struck_ = false;
        owed_ = false;
        waiting_.fill ({});
        before_.fill (0);
        played_ = 0;
        strings_.tune (tuning_.cents());
        for (std::size_t n = 0; n < Strings::kCount; ++n) set (n);
    }

    void tune (int samples) noexcept
    {
        if (samples == 0 || knobs_[Tone].now() != toneFor_)
        {
            toneFor_ = knobs_[Tone].now();
            bright_.go (matchedLowPass (900 * std::pow (12.0, toneFor_), 0.6, rate_), samples);
        }
        dry_.go (tkt::space::addedDry (knobs_[Blend].now()), samples);
        wet_.go (kWet * tkt::space::addedWet (knobs_[Blend].now()), samples);
    }

    /** 1 in the middle of the range, two and a half octaves wide, and 0 outside. */
    double inRange (std::size_t n) const noexcept
    {
        const double from = std::abs (static_cast<double> (n) + Strings::kLowest - (53 + 27 * knobs_[Range].now()));
        return std::clamp ((15 - from) / 3, 0.0, 1.0);
    }
    static int classOf (int midi) noexcept { return ((midi % 12) + 12) % 12; }
    /** May this note ring? */
    bool belongs (int midi) const noexcept { return chordMode() ? (played_ >> classOf (midi) & 1u) != 0 : key_.has (midi); }
    /** In the first moments after a stroke nobody can know the chord. Until then every string may take up what is played. */
    bool open() const noexcept { return chordMode() && (owed_ || since_ < kBurst); }

    void set (std::size_t n) noexcept
    {
        const int midi = Strings::kLowest + static_cast<int> (n);
        const bool own = belongs (midi), may = own || open();
        const double near = inRange (n), seconds = stringSeconds (knobs_[Ring].now());
        unsigned partials = 0;
        static constexpr std::array<int, Strings::kPartials> above { 0, 12, 19, 24, 28, 31, 36, 38 }; // semitones, nearest
        for (std::size_t k = 0; k < Strings::kPartials; ++k) if (may && (open() || belongs (midi + above[k]))) partials |= 1u << k;
        // As full as the playing is loud, it takes no more.
        const double full = strings_.size (n) / (1.5 * level_ + 1e-9), room = std::max (0.0, 1 - full * full);
        const double takes = may ? 2 / (kBurst * low_) * near * room : 0;
        strings_.set (n, own || (may && since_ < 1) ? seconds : std::min (seconds, 0.15), takes, partials);
    }

    void onTick() noexcept
    {
        const double ticks = rate_ / tick_, passed = 1 / ticks;
        quiet_ = loudest_ >= kNothing ? 0 : quiet_ + tick_;
        loudest_ = 0;
        if (resting()) { rest(); return; }
        choose();
        level_ = std::max (heard_, level_ * std::exp (-passed / 0.8));
        heard_ = 0;
        since_ += passed;
        if (struck_)
        {
            struck_ = false;
            // One that comes before the strings were touched for the last one takes its place, and what they had then still counts.
            if (! owed_) for (std::size_t n = 0; n < Strings::kCount; ++n) before_[n] = strings_.size (n);
            owed_ = true;
            loudThen_ = hand_.level();
            since_ = 0;
        }
        const double touch = knobs_[Touch].now();
        const double to = (since_ < kBurst ? 1.0 : 0.25 * touch) * fromDb (-14 + 24 * touch);
        drive_.go (drive_.to + (to - drive_.to) * perSample (to > drive_.to ? 0.001 : 0.015, ticks), tick_ / every_);

        tuning_.pass (passed);
        strings_.tune (tuning_.cents());
        if (spectrum_.work()) onNotes();
        if (owed_ && ! chordMode() && since_ >= kBurst) wake();

        // Each string is looked at 100 times a second.
        for (int k = 0; k < 2; ++k)
        {
            strings_.measure (turn_);
            set (turn_);
            turn_ = (turn_ + 1) % Strings::kCount;
        }
        for (auto& w : waiting_)
        {
            if (w.ticks <= 0) continue;
            if (w.wait > 0) { --w.wait; continue; }
            strings_.touch (w.string, w.by);
            --w.ticks;
        }
        tune (tick_);
    }

    /** News of which notes sound. */
    void onNotes() noexcept
    {
        std::array<ear::Note, 8> notes;
        const int count = ear::notesOf (spectrum_.first().peaks.data(), spectrum_.first().count, notes);
        if (! hand_.ringing()) return;
        float most = 0;
        for (int i = 0; i < count; ++i) most = std::max (most, notes[static_cast<std::size_t> (i)].size);
        if (since_ > 0.10) tuning_.hear (notes.data(), count, 0.17f * most);
        unsigned classes = 0;
        for (int i = 0; i < count; ++i)
        {
            const auto& n = notes[static_cast<std::size_t> (i)];
            if (n.size < 0.17f * most) continue;
            const int midi = tuning_.noteOf (n.hz);
            classes |= 1u << classOf (midi);
            if (keyPlace() == 0) key_.hear (midi, ear::Spectrum::kSeconds);
        }
        if (keyPlace() == 0 && classes != 0) key_.decide();
        // Most of what was heard has to be younger than the stroke.
        if (classes == 0 || since_ < 0.20) return;
        played_ = classes;
        if (owed_ && chordMode()) wake();
    }

    /** The strings that took up most since the stroke are touched, the lowest first. */
    void wake() noexcept
    {
        owed_ = false;
        if (hand_.level() < 0.4 * loudThen_) return; // that was the hand that stops the strings
        std::array<double, Strings::kCount> more {};
        double most = 0;
        for (std::size_t n = 0; n < Strings::kCount; ++n)
        {
            if (! belongs (Strings::kLowest + static_cast<int> (n))) continue;
            more[n] = std::max (0.0, strings_.size (n) - before_[n]) * inRange (n);
            most = std::max (most, more[n]);
        }
        if (most < 1e-6) return;
        const double touch = knobs_[Touch].now(), least = most * (0.5 - 0.35 * touch);
        std::array<std::size_t, kTouched> best {};
        int count = 0;
        for (; count < kTouched; ++count)
        {
            const auto top = static_cast<std::size_t> (std::max_element (more.begin(), more.end()) - more.begin());
            if (more[top] < least || more[top] <= 0) break;
            best[static_cast<std::size_t> (count)] = top;
            const double by = 0.5 * std::min (more[top], 1.5 * level_ * fromDb (-14 + 24 * touch));
            const int lasts = std::max (1, static_cast<int> (0.006 * rate_ / tick_));
            waiting_[static_cast<std::size_t> (count)] = { top, by / lasts, 0, lasts };
            more[top] = 0;
        }
        std::sort (waiting_.begin(), waiting_.begin() + count, [] (const Touching& a, const Touching& b) { return a.string < b.string; });
        for (int k = 0; k < count; ++k) waiting_[static_cast<std::size_t> (k)].wait = static_cast<int> (0.022 * k * rate_ / tick_);
    }

    struct Touching { std::size_t string = 0; double by = 0; int wait = 0, ticks = 0; };

    std::array<double, kKnobs> target_ {};
    std::array<tkt::space::Glide, kKnobs> knobs_;
    few::Down down_;
    few::Up up_;
    ear::Spectrum spectrum_;
    ear::Strokes hand_;
    pitch::Key key_;
    Strings strings_;
    Tuning tuning_;
    Biquad bright_;
    Ramp dry_, wet_, drive_;
    std::array<Touching, kTouched> waiting_ {};
    std::array<double, Strings::kCount> before_ {};
    double rate_ = 48000, low_ = 12000, since_ = 1e9, level_ = 0, heard_ = 0, loudest_ = 0, loudThen_ = 0, quiet_ = 0, toneFor_ = -1;
    std::size_t turn_ = 0;
    unsigned played_ = 0;     ///< Chord: one bit for each of the twelve notes
    int tick_ = 16, every_ = 4, at_ = 0, place_ = 0;
    bool struck_ = false;
    bool owed_ = false;       ///< a stroke whose strings haven't been touched yet
};

} // namespace

double harpTuned (const Processor& pedal) noexcept { return static_cast<const Kantele&> (pedal).tuned(); }
std::unique_ptr<Processor> makeKantele() { return std::make_unique<Kantele>(); }

} // namespace poljin
