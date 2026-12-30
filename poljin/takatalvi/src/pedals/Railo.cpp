// Copied from github.com/derpmunster/takatalvi, core/src/pedals/Railo.cpp at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#include "DriveTools.h"

namespace tkt {
using namespace drive;

namespace {

/** The newest sound, and what a second reading head needs to know of it: when a string was struck, after how long
    the sound repeats itself, and whether it still rings. */
class Tape
{
public:
    void prepare (double rate)
    {
        rate_ = rate;
        const auto power = [] (double least) { std::size_t size = 1; while (static_cast<double> (size) < least) size *= 2; return size; };
        line_.assign (power (0.20 * rate), 0.0f);
        soft_.assign (line_.size(), 0.0f);
        for (std::size_t k = 0; k < 3; ++k) under_[k].c = lowPass (8000, 0.5 / std::cos (kPi * (2.0 * static_cast<double> (k) + 1) / 12), rate); // Butterworth
        every_ = std::max (1, static_cast<int> (std::lround (rate / 6000)));
        const double keyRate = rate / every_;
        shortest_ = static_cast<int> (0.012 * keyRate);
        longest_ = static_cast<int> (0.062 * keyRate); // a power chord on C#1 repeats after 57.7 ms
        window_ = static_cast<int> (0.028 * keyRate);
        each_ = static_cast<int> (0.0045 * keyRate);
        key_.assign (power (0.20 * keyRate), 0.0f);
        level_.assign (key_.size(), 0.0f);
        flat_.assign (static_cast<std::size_t> (window_ + longest_ + 8), 0.0f);
        cut_.c = highPass (25, 0.7, rate);
        top_.c = lowPass (900, 0.7, rate);
        quickUp_ = perSample (0.0007, rate); quickDown_ = perSample (0.015, rate);
        slowUp_ = perSample (0.015, rate); slowDown_ = perSample (0.050, rate);
        reset();
    }
    void reset() noexcept
    {
        for (auto* v : { &line_, &soft_, &key_, &level_ }) std::fill (v->begin(), v->end(), 0.0f);
        cut_.clear(); top_.clear();
        for (auto& f : under_) f.clear();
        last_.fill (0);
        at_ = keyAt_ = 0;
        tick_ = since_ = slot_ = 0;
        period_ = quick_ = slow_ = most_ = age_ = 0;
        struck_ = false;
        armed_ = true;
    }
    void write (double x, double clean) noexcept
    {
        at_ = (at_ + 1) & (line_.size() - 1);
        line_[at_] = static_cast<float> (x);
        soft_[at_] = static_cast<float> (under_[2] (under_[1] (under_[0] (D2 (x)))).left());
        const double k = top_ (cut_ (D2 (x))).left();
        most_ = std::max (most_, std::abs (x));
        if (++tick_ >= every_)
        {
            tick_ = 0;
            keyAt_ = (keyAt_ + 1) & (key_.size() - 1);
            key_[keyAt_] = static_cast<float> (k);
            // The highest of the last 18 to 22 ms, which is more than half a swing of the lowest string.
            if (++slot_ >= 5 * each_) slot_ = 0;
            auto& now = last_[static_cast<std::size_t> (slot_ / each_)];
            now = slot_ % each_ == 0 ? most_ : std::max (now, most_);
            most_ = 0;
            level_[keyAt_] = static_cast<float> (*std::max_element (last_.begin(), last_.end()));
            ++since_;
            if (keyAt_ % 48 == 0) listen();
        }
        // A new stroke: the quick level runs away from the slow one.
        const double size = std::abs (clean);
        quick_ += (size - quick_) * (size > quick_ ? quickUp_ : quickDown_);
        slow_ += (quick_ - slow_) * (quick_ > slow_ ? slowUp_ : slowDown_);
        struck_ = armed_ && quick_ > 2.0 * slow_ + 1.0e-4;
        age_ += 1;
        if (struck_) { age_ = 0; since_ = 0; period_ = 0; armed_ = false; }
        else if (quick_ < 1.4 * slow_) armed_ = true;
    }
    bool struck() const noexcept { return struck_; }
    /** Samples since the last stroke. */
    double age() const noexcept { return age_; }
    /** In samples, or 0 as long as it is not known. */
    double period() const noexcept { return period_; }
    /** The sound `behind` samples ago; `soft` without the top, which at double speed would fold back down. */
    double read (double behind, bool soft) const noexcept
    {
        const auto& line = soft ? soft_ : line_;
        const auto whole = static_cast<std::size_t> (behind);
        const double u = behind - static_cast<double> (whole);
        const auto p = [&] (std::size_t k) { return static_cast<double> (line[(at_ - whole + 1 - k) & (line.size() - 1)]); };
        if (whole == 0) return p (1) * (1 - u) + p (2) * u; // the sample after the newest is not there yet
        const double a = p (0), b = p (1), c = p (2), d = p (3);
        return b + 0.5 * u * (c - a + u * (2 * a - 5 * b + 4 * c - d + u * (3 * (b - c) + d - a)));
    }
    /** What is read may be older than the hand that has stopped the string since. A fall of 6 dB is still a note. */
    double ringing (double behind) const noexcept
    {
        const auto then = static_cast<double> (level_[(keyAt_ - static_cast<std::size_t> (behind / every_)) & (key_.size() - 1)]);
        const double ratio = 2 * static_cast<double> (level_[keyAt_]) / (then + 1.0e-9);
        return std::min (1.0, ratio * ratio);
    }

private:
    /** Finds after how long the sound repeats itself, 12 to 62 ms, from the newest 28 ms. */
    void listen() noexcept
    {
        const int most = std::min (longest_, since_ - window_);
        if (most <= shortest_ + 2) return; // not enough of the new note yet
        for (int i = 0; i < window_ + most + 2; ++i) flat_[static_cast<std::size_t> (i)] = key_[(keyAt_ - static_cast<std::size_t> (i)) & (key_.size() - 1)];
        const float* x = flat_.data();
        const auto likeness = [&] (int lag, int step)
        {
            float ab = 0, bb = 1.0e-12f, aa = 1.0e-12f;
            for (int i = 0; i < window_; i += step) { ab += x[i] * x[i + lag]; bb += x[i + lag] * x[i + lag]; aa += x[i] * x[i]; }
            return ab / std::sqrt (aa * bb);
        };
        std::array<float, 256> c;
        const auto count = std::min (c.size(), static_cast<std::size_t> ((most - shortest_) / 2));
        float best = 0;
        for (std::size_t k = 0; k < count; ++k) { c[k] = likeness (shortest_ + 2 * static_cast<int> (k), 2); best = std::max (best, c[k]); }
        if (best < 0.5f) return;
        // The shortest one that is nearly as good as the best.
        for (std::size_t k = 0; k < count; ++k)
        {
            if (c[k] < best - 0.03f || (k > 0 && c[k - 1] > c[k]) || (k + 1 < count && c[k + 1] > c[k])) continue;
            const int near = shortest_ + 2 * static_cast<int> (k);
            int top = near;
            float high = -2;
            for (int j = near - 1; j <= near + 1; ++j) if (const float s = likeness (j, 1); s > high) { high = s; top = j; }
            const double left = likeness (top - 1, 1), right = likeness (top + 1, 1), bend = left - 2 * static_cast<double> (high) + right;
            period_ = (top + (bend < -1.0e-9 ? std::clamp (0.5 * (left - right) / bend, -0.5, 0.5) : 0.0)) * every_;
            return;
        }
    }

    std::vector<float> line_, soft_, key_, level_, flat_;
    std::array<double, 5> last_ {};
    std::size_t at_ = 0, keyAt_ = 0;
    Biquad cut_, top_;
    std::array<Biquad, 3> under_;
    double rate_ = 48000, period_ = 0, age_ = 0, most_ = 0, quick_ = 0, slow_ = 0, quickUp_ = 1, quickDown_ = 1, slowUp_ = 1, slowDown_ = 1;
    int every_ = 8, shortest_ = 72, longest_ = 372, window_ = 168, each_ = 27, tick_ = 0, since_ = 0, slot_ = 0;
    bool struck_ = false, armed_ = true;
};

/** A reading head on the tape. Jumps from one place to another without a gap. */
class Head
{
public:
    void prepare (double rate) noexcept { rate_ = rate; stopping_ = perSample (0.002, rate); reset(); }
    void reset() noexcept { behind_ = old_ = fadeStep_ = 0; fade_ = still_ = 1; }
    bool jumping() const noexcept { return fade_ < 1; }
    double behind() const noexcept { return behind_; }
    void jump (double to, double seconds) noexcept
    {
        old_ = behind_;
        behind_ = to;
        fade_ = 0;
        fadeStep_ = 1.0 / (seconds * rate_);
    }
    /** `drift`: how many samples it falls behind with each one. */
    double read (const Tape& tape, double drift) noexcept
    {
        behind_ = std::max (0.0, behind_ + drift);
        old_ = std::max (0.0, old_ + drift);
        const bool soft = drift < 0;
        double y = tape.read (behind_, soft);
        if (fade_ < 1)
        {
            fade_ = std::min (1.0, fade_ + fadeStep_);
            const double w = fade_ * fade_ * (3 - 2 * fade_);
            y = y * w + tape.read (old_, soft) * (1 - w);
        }
        still_ += (tape.ringing (behind_) - still_) * stopping_;
        return y * still_;
    }

private:
    double rate_ = 48000, behind_ = 0, old_ = 0, fade_ = 1, fadeStep_ = 0, still_ = 1, stopping_ = 1;
};

/** Runs a function at 22 to 24 kHz, whatever the host's rate. Without latency, like DriveFine: nothing waits but the one
    or few samples that make up a slow one. */
class Coarse
{
public:
    void prepare (double rate) noexcept
    {
        halvings_ = rate < 70000 ? 1 : rate < 140000 ? 2 : 3;
        rate_ = rate / (1 << halvings_);
        near_.prepare (0.09);
        for (auto& f : far_) f.prepare (0.24);
        clear();
    }
    void clear() noexcept
    {
        near_.clear();
        for (auto& f : far_) f.clear();
        held_.fill (D2 (0.0)); later_.fill (D2 (0.0)); second_.fill (false);
    }
    double rate() const noexcept { return rate_; }
    template <typename Step>
    D2 operator() (D2 x, Step&& step) noexcept { return halve (static_cast<std::size_t> (halvings_ - 1), x, step); }

private:
    template <typename Step>
    D2 halve (std::size_t depth, D2 x, Step& step) noexcept
    {
        second_[depth] = ! second_[depth];
        if (second_[depth]) { held_[depth] = x; return later_[depth]; }
        D2 now;
        if (depth == 0) near_.up (step (near_.down (held_[0], x)), now, later_[0]);
        else far_[depth - 1].up (halve (depth - 1, far_[depth - 1].down (held_[depth], x), step), now, later_[depth]);
        return now;
    }
    DriveTwice<6> near_;
    std::array<DriveTwice<3>, 2> far_;
    std::array<D2, 3> held_ {}, later_ {};
    std::array<bool, 3> second_ {};
    int halvings_ = 1;
    double rate_ = 24000;
};

/** An octave above that starts with the stroke: 12 bands, each turned into a rotating pointer whose angle is doubled.
    Partials that share a band also give the tones between them, which on the lowest strings keeps the old pitch
    in it. It carries the first cycles, until the tape knows the period. */
class Doubler
{
public:
    void prepare (double rate) noexcept
    {
        double hz = 45;
        for (std::size_t k = 0; k < kBands; ++k)
        {
            const double width = 50 + 0.3 * hz, turn = 2 * kPi * hz / rate, keep = std::exp (-2 * kPi * width / rate);
            const double e = hz / kLift, lift = std::sqrt (1 + e * e) / e; // undoes the high-pass
            band_[k] = { keep * std::cos (turn), keep * std::sin (turn), (1 - keep) * (1 - keep), (k % 2 ? -kWhole : kWhole) * lift };
            hz += 1.2 * width / (1 - 0.6 * 0.3); // so close that all of them together are even within a decibel
        }
        for (std::size_t k = 0; k < kPairs; ++k)
        {
            const auto &a = band_[2 * k], &b = band_[2 * k + 1];
            cos_[k] = D2 (a[0], b[0]); sin_[k] = D2 (a[1], b[1]); in_[k] = D2 (a[2], b[2]); out_[k] = D2 (a[3], b[3]);
        }
        lift_.set (kLift, rate);
        clear();
    }
    void clear() noexcept
    {
        lift_.clear();
        for (auto* z : { &re1_, &im1_, &re2_, &im2_ }) z->fill (D2 (0.0));
    }
    double operator() (double x) noexcept
    {
        // The strings lose so much towards the top that their lows would drown every high band. Lifted, they don't.
        const D2 v = lift_.high (D2 (x));
        D2 sum (0.0);
        for (std::size_t k = 0; k < kPairs; ++k)
        {
            const D2 a = re1_[k] * cos_[k] - im1_[k] * sin_[k] + v * in_[k], b = re1_[k] * sin_[k] + im1_[k] * cos_[k];
            const D2 c = re2_[k] * cos_[k] - im2_[k] * sin_[k] + a, d = re2_[k] * sin_[k] + im2_[k] * cos_[k] + b;
            re1_[k] = a; im1_[k] = b; re2_[k] = c; im2_[k] = d;
            const D2 cc = c * c, dd = d * d;
            sum = sum + (cc - dd) / root (cc + dd + D2 (1.0e-24)) * out_[k];
        }
        return sum.left() + sum.right();
    }

private:
    static constexpr std::size_t kBands = 12, kPairs = kBands / 2;
    static constexpr double kLift = 1200, kWhole = 1.25; ///< the bands add up to a little more than one
    std::array<std::array<double, 4>, kBands> band_ {};
    std::array<D2, kPairs> cos_ {}, sin_ {}, in_ {}, out_ {}, re1_ {}, im1_ {}, re2_ {}, im2_ {};
    Pole lift_;
};

/** Octaves below and above, read from the same tape at half and at double speed. The head at half speed falls behind,
    and whenever it is a whole period behind it jumps up to the newest sound, from one cycle into a like one. A
    new stroke takes it along at once, so it is never late for a stroke, not even on the lowest string. The one at
    double speed catches up and jumps back. For a power chord a whole period is one of both notes together, two
    of the root. Both are made of the two channels together and stand in the middle. */
class Railo final : public DrivePedal<4>
{
    enum { Down, Up, Dry, Tone };

public:
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Railo&> (other); return true; }

    Railo() noexcept : DrivePedal (PedalType::Railo) {}

    void prepare (double sampleRate, int) override
    {
        rate_ = sampleRate;
        prepareKnobs (rate_);
        tape_.prepare (rate_);
        half_.prepare (rate_);
        twice_.prepare (rate_);
        coarse_.prepare (rate_);
        first_.prepare (coarse_.rate());
        // The way down to the low rate and back takes 135 to 200 us, depending on the rate. Made the same at all of
        // them, or the octave would add up with the string in another way at each. How far a ramp falls behind is the delay.
        coarse_.clear();
        double late = 0;
        for (int i = 0; i < 4096; ++i) { const double y = coarse_ (D2 (i), [] (D2 v) { return v; }).left(); if (i >= 4096 - 8) late += (i - y) / 8; }
        wait_ = std::max (1.0, 0.00022 * rate_ - late);
        rumble_.c = highPass (28, 0.7, rate_);
        toExact_ = perSample (0.006, rate_); toFirst_ = perSample (0.0015, rate_);
        reset();
    }
    void reset() noexcept override
    {
        resetKnobs();
        tape_.reset(); half_.reset(); twice_.reset();
        coarse_.clear(); first_.clear();
        rumble_.clear(); dark_.clear(); bright_.clear();
        exact_ = 0;
        rising_ = known_ = false;
        tune (0);
    }
    void process (float* l, float* r, int n, const Context& context) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            slideKnobs();
            if (grid_()) tune (Grid::kStep);
            const D2 x (tame (l[i]), tame (r[i]));
            const double mono = 0.5 * (x.left() + x.right());
            tape_.write (mono, tame (context.clean[i]));
            D2 y = x * D2 (kFull * knob (Dry)) + dark_ (rumble_ (D2 (below()))) * D2 (kFull * knob (Down));
            // The octave above costs more than all the rest, so it only runs while it is wanted.
            const bool wanted = knob (Up) > 0 || target (Up) > 0;
            if (wanted && ! rising_) { coarse_.clear(); first_.clear(); bright_.clear(); twice_.reset(); exact_ = 0; known_ = false; }
            rising_ = wanted;
            if (wanted) y = y + bright_ (D2 (above())) * D2 (kFull * knob (Up));
            give (y, l[i], r[i]);
        }
    }

private:
    double below() noexcept
    {
        const double period = tape_.period(), most = 0.070 * rate_;
        if (tape_.struck()) half_.jump (0.0015 * rate_, 0.002);
        else if (! half_.jumping())
        {
            if (period > 0 && half_.behind() >= period + 0.0005 * rate_) half_.jump (half_.behind() - period, 0.006);
            else if (half_.behind() > most) half_.jump (half_.behind() - std::max (period, 0.5 * most), 0.010); // no period: anywhere
        }
        return half_.read (tape_, 0.5);
    }
    double above() noexcept
    {
        const double early = coarse_ (D2 (tape_.read (wait_, false)), [this] (D2 v) { return D2 (first_ (v.left())); }).left(), period = tape_.period();
        const double fade = 0.004, close = (fade + 0.0005) * rate_;
        const bool known = period > 0;
        // Counted from the stroke, so that every stroke adds up with the string in the same way.
        if (known && ! known_) twice_.jump (period * std::ceil ((tape_.age() + close) / period) - tape_.age(), fade);
        else if (known && ! twice_.jumping() && twice_.behind() <= close) twice_.jump (twice_.behind() + period, fade);
        known_ = known;
        exact_ += ((known ? 1 : 0) - exact_) * (known ? toExact_ : toFirst_);
        return early * (1 - exact_) + twice_.read (tape_, -1) * exact_;
    }
    void tune (int samples) noexcept
    {
        if (samples > 0 && ! turned (Tone)) return;
        dark_.go (lowPass (between (400, 6000, knob (Tone)), 0.7, rate_), samples);
        bright_.go (matchedLowPass (between (1200, 8000, knob (Tone)), 0.7, rate_), samples);
        mark();
    }
    static constexpr double kFull = 1.035; ///< so that the default is as loud as what comes in

    Tape tape_;
    Head half_, twice_;
    Coarse coarse_;
    Doubler first_;
    Biquad rumble_, dark_, bright_;
    double rate_ = 48000, exact_ = 0, wait_ = 1, toExact_ = 1, toFirst_ = 1;
    bool rising_ = false, known_ = false;
};

} // namespace

std::unique_ptr<Processor> makeRailo() { return std::make_unique<Railo>(); }

} // namespace tkt
