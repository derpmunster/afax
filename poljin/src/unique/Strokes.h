#pragma once
#include "Few.h"
#include "Listener.h"

namespace poljin::ear {

/** Strokes on strings that may ring already. What a new note always does, however loud the others are, is to make many parts of the
    spectrum louder at once than they were a moment ago. So 32 bands, 100 Hz to 3.6 kHz, are compared with themselves 16 to 60 ms before.

    The noise of the pick over 3 kHz, and steam::Hand, know it some milliseconds sooner. But a finger that only touches the strings, or stops them,
    makes such a noise too: that alone isn't believed, it only makes less of a change in the bands enough. A note without a pick, a hammer-on, needs more
    of it. How often that is right was measured on real playing, see tests/UniqueTests.cpp. */
class Strokes
{
public:
    void prepare (double rate) noexcept
    {
        rate_ = rate;
        hand_.prepare (rate);
        high_[0].c = tkt::tone::highPass (3000, 0.54, rate);
        high_[1].c = tkt::tone::highPass (3000, 1.31, rate);
        band_.c = tkt::tone::matchedLowPass (8000, 0.7, rate); // the same band at every rate
        fall_ = std::exp (-1 / (0.005 * rate));
        moment_ = tkt::tone::perSample (0.0012, rate);
        slowly_ = tkt::tone::perSample (0.030, rate);
        veryslowly_ = tkt::tone::perSample (1.5, rate);

        const int every = few::samplesEach (rate);
        const double low = rate / every;
        down_.prepare (rate, every, 4600);
        look_ = kLook / low;
        for (std::size_t b = 0; b < kBands; ++b)
        {
            const double hz = 100 * std::exp2 (static_cast<double> (b) / 6), w = 2 * tkt::tone::kPi * hz / low, a = std::sin (w) / (2 * 6);
            in_[b] = a / (1 + a);
            turn_[b] = 2 * std::cos (w) / (1 + a);
            keep_[b] = (1 - a) / (1 + a);
            soon_[b] = tkt::tone::perSample (std::max (0.0025, 0.3 / hz), low);
        }
        near_ = static_cast<int> (std::lround (0.016 / look_));
        far_ = std::min (kPast - 1, static_cast<int> (std::lround (0.060 / look_)));
        fades_ = tkt::tone::fromDb (-5 * look_); // a power: 5 dB in a second
        forgets_ = tkt::tone::fromDb (-3 * look_);
        reset();
    }
    void reset() noexcept
    {
        hand_.reset();
        for (auto& f : high_) f.clear();
        band_.clear();
        down_.clear();
        power_ = quick_ = slow_ = floor_ = sharpest_ = 0;
        a_.fill (0);
        b_.fill (0);
        now_.fill (0);
        for (auto& p : past_) p.fill (0);
        mores_.fill (0);
        louds_.fill (0);
        at_ = count_ = 0;
        top_ = most_ = peak_ = 0;
        trough_ = 1e9;
        touch_ = 0;
        since_ = sharp_ = keen_ = hint_ = first_ = 1e9;
        age_ = 0;
        ready_ = true;
        hinted_ = struck_ = false;
    }

    void write (float x) noexcept
    {
        const double y = band_ (tkt::tone::D2 (static_cast<double> (x))).left(), noise = high_[1] (high_[0] (tkt::tone::D2 (y))).left();
        hand_.write (static_cast<float> (y));
        // Its loudness over a moment, not its highest sample: that one hangs on where the samples fall.
        power_ += (noise * noise - power_) * moment_;
        if (power_ < 1e-20) power_ = 0;
        quick_ = std::max (1.6 * std::sqrt (power_), quick_ * fall_);
        const double hiss = slow_ + 0.35 * floor_ + 3e-4;
        if (quick_ > sharpest_ * hiss) sharpest_ = quick_ / hiss;
        slow_ += (quick_ - slow_) * slowly_;
        floor_ = std::min (slow_, floor_ + (slow_ - floor_) * veryslowly_); // the hiss of the guitar itself
        if (slow_ < 1e-9) slow_ = quick_ = 0;
        hinted_ = hand_.takeStruck() || hinted_;

        if (! down_ (tkt::tone::D2 (static_cast<double> (x)))) return;
        const double v = down_.now().left();
        for (std::size_t b = 0; b < kBands; ++b)
        {
            const double u = in_[b] * v, out = u + a_[b];
            a_[b] = turn_[b] * out + b_[b];
            b_[b] = -u - keep_[b] * out;
            now_[b] += (out * out - now_[b]) * soon_[b];
        }
        if (++count_ < kLook) return;
        count_ = 0;
        look();
    }
    bool takeStruck() noexcept { return std::exchange (struck_, false); }
    /** How long before that the first sign of it was, in seconds: a stroke over strings that ring isn't believed at once. */
    double age() const noexcept { return age_; }
    bool takeLet() noexcept { return hand_.takeLet(); }
    double level() const noexcept { return hand_.level(); }
    /** Somebody plays, and nobody has stopped the strings. */
    bool ringing() const noexcept { return hand_.ringing() || (hand_.level() > 2 * steam::Hand::kFloor && since_ < 0.12); }

private:
    static constexpr std::size_t kBands = 32;
    static constexpr int kLook = 16, kPast = 64; ///< of the low rate, 1.3 ms, and how many of them are remembered
    using Row = std::array<double, kBands>;

    void look() noexcept
    {
        double loudest = 0;
        for (std::size_t b = 0; b < kBands; ++b)
        {
            if (now_[b] < 1e-18) now_[b] = 0;
            if (std::abs (a_[b]) + std::abs (b_[b]) < 1e-12) a_[b] = b_[b] = 0;
            loudest = std::max (loudest, now_[b]);
        }
        top_ = std::max (loudest, top_ * fades_ * fades_);
        most_ = std::max (hand_.level(), most_ * forgets_);
        if (top_ < 1e-18) top_ = most_ = 0;
        at_ = (at_ + 1) & (kPast - 1);
        past_[static_cast<std::size_t> (at_)] = now_;
        since_ += look_;
        sharp_ += look_;
        keen_ += look_;
        hint_ += look_;
        first_ += look_;
        const bool heard = hand_.level() > 2 * steam::Hand::kFloor;
        if (hinted_ || (heard && sharpest_ > 1.5)) { if (hint_ > 0.030) first_ = 0; hint_ = 0; }
        if (heard && sharpest_ > 2.5) sharp_ = 0;
        if (heard && sharpest_ > 2) keen_ = 0;
        hinted_ = false;
        const double sharpThen = sharpest_;
        sharpest_ = 0;
        const double more = change(), loud = hand_.level();
        mores_[static_cast<std::size_t> (at_) % mores_.size()] = more;
        louds_[static_cast<std::size_t> (at_) % louds_.size()] = loud;
        const double least = *std::min_element (mores_.begin(), mores_.end()), soft = *std::min_element (louds_.begin(), louds_.end());
        const bool later = since_ > 0.045;
        peak_ *= std::exp (-look_ / 0.05);
        if (! ready_ && later && (more < 0.6 * peak_ || more < 1)) ready_ = true;
        if (ready_) trough_ = std::min (trough_, more);
        // For a while after a stroke the bands are still compared with what was before it.
        const double enough = std::max (sharp_ < 0.008 ? 0.6 : hint_ < 0.030 ? 1.9 : 2.6, trough_ + (since_ < 0.075 ? 4.0 : 0.5));
        // The same strings once more, right after they were stopped: no louder than before, but far louder than just now.
        const bool again = later && ((hint_ < 0.030 && more > std::max (0.0, least + (keen_ < 0.012 ? 2.9 : 5.0))) || (loud > 0.3 * most_ && (loud > 4 * soft || (hint_ < 0.012 && loud > 1.5 * soft && least < -2.7)))
                                     || sharpThen > 4);
        // Far softer than all that was played in the last seconds is no stroke: mostly the pick on its way to one.
        // Sometimes that is heard first all the same, and then the stroke itself is so much louder and sharper that it counts.
        if (since_ < 0.005) touch_ = std::max (touch_, loud);
        const bool stroke = (ready_ && (more > enough || again)) || (since_ > 0.005 && since_ < 0.060 && loud > 5 * touch_ && sharpThen > 3);
        if (stroke && heard && loud > 0.08 * most_)
        {
            struck_ = true;
            age_ = hint_ < 0.030 ? std::min (first_, 0.030) : 0;
            since_ = peak_ = 0;
            ready_ = false;
            trough_ = 1e9;
            touch_ = loud;
        }
        if (! ready_) peak_ = std::max (peak_, more);
    }
    /** How much louder the bands are than they were, dB, on average over those that count. */
    double change() const noexcept
    {
        if (! (top_ > 1e-12)) return 0;
        Row was {};
        for (int k = near_; k < far_; ++k)
        {
            const auto& p = past_[static_cast<std::size_t> ((at_ - k) & (kPast - 1))];
            for (std::size_t b = 0; b < kBands; ++b) was[b] += p[b];
        }
        const double least = std::max (1e-3 * top_, 1e-9);
        double sum = 0, weights = 0;
        for (std::size_t b = 0; b < kBands; ++b)
        {
            const double weight = std::clamp ((10 * std::log10 ((now_[b] + 1e-14) / top_) + 42) / 24, 0.0, 1.0);
            if (weight <= 0) continue;
            sum += weight * std::clamp (10 * std::log10 ((now_[b] + least) / (was[b] / (far_ - near_) + least)), -3.0, 20.0);
            weights += weight;
        }
        return sum / std::max (weights, 8.0);
    }

    steam::Hand hand_;
    std::array<tkt::tone::Biquad, 2> high_;
    tkt::tone::Biquad band_;
    few::Down down_;
    Row in_ {}, turn_ {}, keep_ {}, soon_ {}, a_ {}, b_ {}, now_ {};
    std::array<Row, kPast> past_ {};
    double rate_ = 48000, fall_ = 0, moment_ = 1, slowly_ = 1, veryslowly_ = 1, power_ = 0, quick_ = 0, slow_ = 0, floor_ = 0, sharpest_ = 0;
    double look_ = 0.00133, fades_ = 1, forgets_ = 1, top_ = 0, most_ = 0, peak_ = 0, trough_ = 1e9, touch_ = 0;
    double since_ = 1e9, sharp_ = 1e9, keen_ = 1e9, hint_ = 1e9; ///< seconds since the last stroke, since a clear pick, a likely one, and any sign of one
    double first_ = 1e9, age_ = 0;
    std::array<double, 24> mores_ {}; ///< the last 32 ms of change()
    std::array<double, 12> louds_ {}; ///< and 16 ms of the level
    int near_ = 12, far_ = 45, at_ = 0, count_ = 0;
    bool ready_ = true, hinted_ = false, struck_ = false;
};

} // namespace poljin::ear
