// Knobs that glide, and the filter, are Takatalvi's (pedals/SpaceKit.h, tone/Filters.h).
#include "Few.h"
#include "IceSheet.h"
#include "Strokes.h"
#include "Unique.h"
#include "engine/Pedals.h"
#include "pedals/SpaceKit.h"
#include "space/Memory.h"
#include <vector>

namespace poljin {
using namespace tkt::tone;

namespace {

/** Keeps the peaks of the chirps near those of the playing: never more than some 2.5 dB over the highest peak that went in, whatever the knobs
    say. It hears them 2.3 ms before it gives them, so its gain has gone down when one comes; it comes back in 60 ms. A dry sound that
    rings on isn't touched by any of it. */
class Ceiling
{
public:
    void prepare (double rate) noexcept
    {
        back_ = perSample (0.060, rate / kPart);
        falls_ = std::pow (10.0, -1.5 / 20 * kPart / rate); // 1.5 dB a second, no faster than repeats die away
        clear();
    }
    void clear() noexcept { line_ = {}; need_.fill (0); at_ = 0; most_ = peak_ = 0; gain_ = from_ = to_ = 1; }
    double gain() const noexcept { return gain_; }
    double peak() const noexcept { return peak_; }
    /** A peak of what goes in. */
    void hear (double loud) noexcept { peak_ = std::max (peak_, loud); }
    /** The middle and what one side has more than it. */
    D2 operator() (double middle, double side) noexcept
    {
        most_ = std::max (most_, std::abs (middle) + std::abs (side));
        auto& z = line_[at_];
        const D2 y = z;
        z = D2 (middle, side);
        const auto k = at_ % kPart;
        gain_ = from_ + (to_ - from_) * static_cast<double> (k + 1) / kPart;
        if (++at_ == kLine) at_ = 0;
        if (k + 1 == kPart) next();
        return y * D2 (gain_);
    }

private:
    static constexpr std::size_t kPart = 8, kParts = 7, kLine = kPart * kParts;
    void next() noexcept
    {
        const double top = 1.29 * peak_, u = most_ / std::max (top, 1e-9);
        most_ = 0;
        peak_ *= falls_;
        for (std::size_t i = 0; i + 1 < kParts; ++i) need_[i] = need_[i + 1];
        need_[kParts - 1] = u <= kKnee ? 0 : std::log ((kKnee + (1 - kKnee) * std::tanh ((u - kKnee) / (1 - kKnee))) / u);
        // need_[0] is about the part that is given next, need_[1] about the one after it, whose first sample this ramp ends at.
        double least = std::min (need_[0], need_[1]);
        for (std::size_t i = 2; i < kParts; ++i) least = std::min (least, need_[i] * static_cast<double> (kParts - i) / (kParts - 1));
        from_ = to_;
        to_ = std::min (std::exp (least), to_ + (1 - to_) * back_);
    }
    static constexpr double kKnee = 0.6;
    std::array<D2, kLine> line_ {};
    std::array<double, kParts> need_ {};
    std::size_t at_ = 0;
    double most_ = 0, peak_ = 0, gain_ = 1, from_ = 1, to_ = 1, back_ = 1, falls_ = 1;
};

/** Makes a stroke that Crack has made too large smaller as a whole, before the ice draws it out. Over there it would be the ceiling's work, and a hole in the
    chirp. How high a chirp stands follows from the energy of its stroke over some 300 Hz, whose waves come out one after the other, and from how
    long the ice draws it out: over 1100 strokes of real playing it comes within 1.3 dB (one sigma). Nearly all of that energy is known before the first of it goes on. */
class Budget
{
public:
    void prepare (double rate) noexcept
    {
        line_.assign (static_cast<std::size_t> (std::lround (0.008 * rate)), D2 (0));
        low_ = perSample (1 / (2 * tkt::tone::kPi * 300), rate);
        leaks_ = std::exp (-1 / (0.250 * rate)); // chirps of strokes that follow each other fast lie over each other
        down_ = perSample (0.0015, rate);
        up_ = perSample (0.030, rate);
        clear();
    }
    void clear() noexcept { std::fill (line_.begin(), line_.end(), D2 (0)); at_ = 0; under_ = energy_ = peak_ = 0; gain_ = 1; }
    /** The highest peak of the playing, the way the ceiling sees it. */
    void hear (double peak) noexcept { peak_ = peak; }
    /** `seconds`: what the ice makes of 100 Hz. */
    void set (double seconds) noexcept { stands_ = 0.182 * std::cbrt (0.05 / seconds); }
    /** What a stroke sends in on the left, and what goes past on the right. Both come out 8 ms later. */
    double operator() (D2 in) noexcept
    {
        const double x = in.left();
        under_ += (x - under_) * low_;
        energy_ = energy_ * leaks_ + (x - under_) * (x - under_);
        const double u = stands_ * stands_ * energy_ / std::max (kMost * kMost * peak_ * peak_, 1e-18), u3 = u * u * u, to = u < 0.1 ? 1 : 1 / std::sqrt (std::cbrt (1 + u3));
        gain_ += (to - gain_) * (to < gain_ ? down_ : up_);
        const D2 y = line_[at_];
        line_[at_] = in;
        if (++at_ == line_.size()) at_ = 0;
        return y.left() * gain_ + y.right();
    }

private:
    static constexpr double kMost = 1.6;
    std::vector<D2> line_;
    std::size_t at_ = 0;
    double low_ = 1, leaks_ = 0, down_ = 1, up_ = 1, under_ = 0, energy_ = 0, peak_ = 0, gain_ = 1, stands_ = 0.1;
};

/** Every stroke is a crack in the ice: the sheet bends it into a chirp, and a plain delay says how far away it was. What comes back goes through
    the same sheet once more, so every repeat is a longer chirp than the one before. */
class Jarvenjaa final : public Processor
{
public:
    Jarvenjaa() noexcept { for (std::size_t k = 0; k < kKnobs; ++k) target_[k] = static_cast<double> (pedalInfo (PedalType::Jarvenjaa).knobs[k].def); }
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Jarvenjaa&> (other); return true; }
    int latencySamples() const noexcept override { return 0; }
    double held() const noexcept { return ceiling_.gain(); }

    void prepare (double rate, int maxBlock) override
    {
        rate_ = rate;
        tick_ = steam::tickSamples (rate);
        every_ = few::samplesEach (rate) / 2;
        low_ = rate / every_;
        for (auto& k : knobs_) k.prepare (rate);
        down_.prepare (rate, every_, 9000);
        up_.prepare (every_);
        hand_.prepare (rate);
        sheet_.prepare (low_);
        early_ = static_cast<int> (std::lround (0.005 * low_));
        apart_ = static_cast<int> (std::lround (0.0093 * low_));
        before_.prepare (early_ + 1, maxBlock, low_);
        far_.prepare (static_cast<int> (1.0 * low_) + apart_ + 2, maxBlock, low_);
        bright_.c = highShelf (900, 14, low_);
        thin_.c = highPass (60, 0.7, low_);
        opens_ = perSample (0.0006, low_);
        shuts_ = perSample (0.009, low_);
        fade_ = 1 / (0.050 * low_);
        budget_.prepare (low_);
        ceiling_.prepare (low_);
        reset();
    }
    void reset() noexcept override
    {
        for (std::size_t k = 0; k < kKnobs; ++k) { knobs_[k].aim (target_[k]); knobs_[k].snap(); }
        at_ = 0;
        always_ = place_ == 1 ? 1 : 0;
        rest();
        quiet_ = 0;
        now_ = was_ = distance();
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
        else if (index == kIcePlace) place_ = static_cast<int> (std::lround (v * (kIceModes - 1)));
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
                now_ = was_ = distance();
                tune (0);
            }
            hand_.write (static_cast<float> (clean));
            if (hand_.takeStruck()) open_ = static_cast<int> (0.011 * low_); // 5 ms of it are before the stroke
            loudest_ = std::max (loudest_, loud);
            ceiling_.hear (std::max (std::abs (x.left()), std::abs (x.right())));
            if (at_ == 0) onTick();
            at_ = (at_ + 1) % tick_;
            if (down_ (D2 (0.5 * (x.left() + x.right())))) crack();
            const D2 wet = up_.next();
            loudest_ = std::max ({ loudest_, std::abs (wet.left()), std::abs (wet.right()) });
            give (x * D2 (dry_.next()) + wet * D2 (wet_.next()), l[i], r[i]);
        }
    }

private:
    enum Knob { Crack, Ice, Distance, Repeats, Tone, Blend, kKnobs };
    static constexpr double kNothing = 1.0e-7;

    static void give (D2 y, float& l, float& r) noexcept { l = static_cast<float> (y.left()); r = static_cast<float> (y.right()); }
    /** Longer than anything takes from one end to the other. */
    bool resting() const noexcept { return quiet_ > 2.5 * rate_; }
    int distance() const noexcept { return 1 + static_cast<int> (std::lround (awaySeconds (target_[Distance]) * low_)); }

    void rest() noexcept
    {
        down_.clear();
        up_.clear();
        at_ = 0;
        hand_.reset();
        sheet_.clear();
        before_.clear();
        far_.clear();
        bright_.clear();
        thin_.clear();
        dark_.clear();
        open_ = 0;
        gate_ = 0;
        back_ = 0;
        budget_.clear();
        ceiling_.clear();
        fading_ = 1;
        loudest_ = 0;
    }

    /** One sample at the low rate. */
    void crack() noexcept
    {
        const float in = static_cast<float> (down_.now().left());
        before_.push (&in);
        const double late = static_cast<double> (before_.at<true> (0, early_ + 1));
        const double gate = open_ > 0 ? 1.0 : 0.0;
        if (open_ > 0) --open_;
        gate_ += (gate - gate_) * (gate > gate_ ? opens_ : shuts_);
        if (gate_ < 1e-7) gate_ = 0;
        budget_.hear (ceiling_.peak());
        const D2 hit = bright_ (D2 (late) * D2 (gate_ * crack_.next(), base_.next()));
        const double sent = budget_ (hit) + again_.next() * back_;
        const auto bent = sheet_ (static_cast<float> (bounded (dark_ (thin_ (D2 (sent))).left())));
        far_.push (&bent);
        const auto heard = [&] (int more)
        {
            const double y = static_cast<double> (far_.at<true> (0, now_ + more));
            return fading_ >= 1 ? y : y * eased (fading_) + static_cast<double> (far_.at<true> (0, was_ + more)) * (1 - eased (fading_));
        };
        const double y = bounded (heard (0)); // the sheet can gather a long sound into one point
        // The same once more a little later, on one side added and on the other taken away: wide, and gone in mono.
        const double other = 0.55 * bounded (heard (apart_));
        if (fading_ < 1) fading_ = std::min (1.0, fading_ + fade_);
        loudest_ = std::max (loudest_, std::abs (static_cast<double> (bent)));
        const D2 given = ceiling_ (y, other);
        back_ = given.left();
        up_.push (static_cast<float> (given.left() + given.right()), static_cast<float> (given.left() - given.right()));
    }
    /** As it is up to 8, 18 dB over full scale, and never over 24. */
    static double bounded (double x) noexcept
    {
        const double a = std::abs (x);
        return a <= 8 ? x : std::copysign (8 + 16 * (a - 8) / (a - 8 + 16), x);
    }
    static double eased (double x) noexcept { return tkt::space::eased (x); }

    void onTick() noexcept
    {
        quiet_ = loudest_ >= kNothing ? 0 : quiet_ + tick_;
        loudest_ = 0;
        if (resting()) { rest(); return; }
        const double to = place_ == 1 ? 1 : 0, step = tick_ / (0.03 * rate_);
        always_ = to > always_ ? std::min (to, always_ + step) : std::max (to, always_ - step);
        if (fading_ >= 1 && now_ != distance()) { was_ = now_; now_ = distance(); fading_ = 0; }
        tune (tick_ / every_);
    }
    void tune (int samples) noexcept
    {
        if (samples == 0 || knobs_[Ice].now() != iceFor_)
        {
            iceFor_ = knobs_[Ice].now();
            sheet_.set (sweepSeconds (iceFor_), samples);
            budget_.set (sweepSeconds (iceFor_));
        }
        if (samples == 0 || knobs_[Tone].now() != toneFor_)
        {
            toneFor_ = knobs_[Tone].now();
            dark_.go (matchedLowPass (1000 * std::pow (8.0, toneFor_), 0.6, low_), samples);
        }
        const double crack = fromDb (-12 + 12 * knobs_[Crack].now() * (1 + knobs_[Crack].now()));
        crack_.go (crack, samples);
        base_.go (0.13 * always_, samples);
        again_.go (iceGivesBack (knobs_[Repeats].now()), samples);
        dry_.go (tkt::space::addedDry (knobs_[Blend].now()), samples * every_);
        wet_.go (tkt::space::addedWet (knobs_[Blend].now()), samples * every_);
    }

    std::array<double, kKnobs> target_ {};
    std::array<tkt::space::Glide, kKnobs> knobs_;
    few::Down down_;
    few::Up up_;
    ear::Strokes hand_;
    ice::Sheet sheet_;
    Memory<float, 1> before_, far_;
    Biquad bright_, dark_, thin_;
    Budget budget_;
    Ceiling ceiling_;
    Ramp crack_, base_, again_, dry_, wet_;
    double rate_ = 48000, low_ = 24000, always_ = 0, gate_ = 0, opens_ = 1, shuts_ = 1, back_ = 0, fading_ = 1, fade_ = 1, loudest_ = 0, quiet_ = 0, iceFor_ = -1, toneFor_ = -1;
    int tick_ = 16, every_ = 2, at_ = 0, place_ = 0, early_ = 0, apart_ = 1, open_ = 0, now_ = 1, was_ = 1;
};

} // namespace

double sweepSeconds (double ice) noexcept { return 0.05 * std::pow (8.0, ice); }
double iceHeldDown (const Processor& pedal) noexcept { return static_cast<const Jarvenjaa&> (pedal).held(); }
std::unique_ptr<Processor> makeJarvenjaa() { return std::make_unique<Jarvenjaa>(); }

} // namespace poljin
