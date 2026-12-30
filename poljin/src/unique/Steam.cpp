// Clock, glides and blend are Takatalvi's (pedals/SpaceKit.h).
#include "Unique.h"
#include "Steams.h"
#include "engine/Pedals.h"
#include "pedals/SpaceKit.h"

namespace poljin {
using namespace steam;
using tkt::tone::D2;
using tkt::tone::fromDb;
using tkt::tone::perSample;

namespace {

enum Knob { Amount, Pressure, Whistle, Valve, Tone, Blend, kKnobs };

/** A value that is settled once a tick and goes there in a straight line. */
struct Line
{
    double now = 0, to = 0, step = 0;
    void aim (double x, int samples) noexcept { now = to; to = x; step = (to - now) / samples; }
    double next() noexcept { const double y = now; now += step; return y; }
    void set (double x) noexcept { now = to = x; step = 0; }
};

/** A kettle's whistle on an octave of the note, between 1.4 and 2.8 kHz. It fades out where it is before it comes back
    somewhere else, so it never jumps. */
class Kettle
{
public:
    void clear() noexcept { *this = {}; }
    /** `fresh`: another note has begun. `loud` 0 to 1 is how far it has bloomed. */
    void onTick (double hz, double loud, bool fresh, double rate, int tick) noexcept
    {
        const double ticks = rate / tick;
        if (fresh || base_ <= 0) leaving_ = true;
        if (hz > 0 && base_ > 0 && std::abs (std::log2 (hz / base_)) > 0.09) leaving_ = true; // faster than any bend
        if (leaving_ && size_ < 0.004 && hz > 0)
        {
            leaving_ = false;
            times_ = 1;
            while (times_ * hz < 1400) times_ *= 2;
            base_ = hz;
        }
        const double to = leaving_ || base_ <= 0 ? 0 : loud;
        size_ += (to - size_) * perSample (to > size_ ? 0.110 : 0.012, ticks);
        if (to <= 0 && size_ < 1e-5) size_ = 0;
        if (! leaving_ && hz > 0) base_ = hz;
        phase_ += speed_ * tick;
        phase_ -= std::floor (phase_);
        speed_ = times_ * base_ / rate;
        c_ = std::cos (2 * tkt::tone::kPi * phase_);
        s_ = std::sin (2 * tkt::tone::kPi * phase_);
        wc_ = std::cos (2 * tkt::tone::kPi * speed_);
        ws_ = std::sin (2 * tkt::tone::kPi * speed_);
        flutter_.set (9, ticks);
        gain_.aim (size_ * (1 + 0.10 * std::clamp (flutter_.next (rng_), -3.0, 3.0)), tick);
    }
    bool sounds() const noexcept { return size_ > 0 || gain_.to > 0; }
    double next() noexcept
    {
        const double y = s_, c = c_ * wc_ - s_ * ws_;
        s_ = s_ * wc_ + c_ * ws_;
        c_ = c;
        return y * gain_.next();
    }

private:
    double base_ = 0, size_ = 0, phase_ = 0, speed_ = 0, c_ = 1, s_ = 0, wc_ = 1, ws_ = 0;
    int times_ = 1;
    bool leaving_ = false;
    Line gain_;
    Slow flutter_;
    tkt::Rng rng_ { 5, 5 };
};

/** Psst: noise through two filters that sink a little while it dies away. */
class Psst
{
public:
    void clear() noexcept { *this = {}; }
    void open (double loud) noexcept { size_ = std::max (size_, loud); age_ = 0; }
    void onTick (double tone, double rate, int tick) noexcept
    {
        const double passed = tick / rate;
        age_ += passed;
        const double to = size_ * (1 - std::exp (-age_ / 0.003)) * std::exp (-std::max (0.0, age_ - 0.035) / 0.030);
        if (size_ > 0 && age_ > 0.05 && to < 1e-5) { size_ = 0; for (auto& z : z_) z = 0; }
        gain_.aim (size_ > 0 ? to : 0, tick);
        const double hz = (3300 + 2600 * std::exp (-age_ / 0.050)) * std::exp2 (0.9 * (tone - 0.5));
        g_ = std::tan (tkt::tone::kPi * std::min (hz, 0.4 * rate) / rate);
        d_ = 1 / (1 + g_ * (g_ + k_));
        loud_ = std::sqrt (rate / 48000) * 3.4;
    }
    bool sounds() const noexcept { return size_ > 0 || gain_.now > 0; }
    double next() noexcept
    {
        double x = static_cast<double> (rng_.bipolar()) * loud_;
        for (std::size_t s = 0; s < 4; s += 2) // two band-passes, trapezoid rule, 1 at the middle
        {
            const double v3 = x - z_[s + 1], v1 = d_ * (z_[s] + g_ * v3), v2 = z_[s + 1] + g_ * v1;
            z_[s] = 2 * v1 - z_[s];
            z_[s + 1] = 2 * v2 - z_[s + 1];
            x = k_ * v1;
        }
        return x * gain_.next();
    }

private:
    static constexpr double k_ = 1.0;
    double size_ = 0, age_ = 9, g_ = 0.1, d_ = 1, loud_ = 1;
    std::array<double, 4> z_ {};
    Line gain_;
    tkt::Rng rng_ { 6, 6 };
};

class Steam final : public Processor
{
public:
    Steam() noexcept { for (std::size_t k = 0; k < kKnobs; ++k) target_[k] = static_cast<double> (pedalInfo (PedalType::Hoyry).knobs[k].def); }

    void prepare (double rate, int) override
    {
        rate_ = rate;
        tick_ = tickSamples (rate);
        for (auto& k : knobs_) k.prepare (rate);
        pitch_.prepare (rate);
        hand_.prepare (rate);
        clock_.prepare (rate);
        reeds_.prepare (rate, tick_);
        whisper_.prepare (rate, tick_);
        jet_.prepare (rate, tick_);
        reset();
    }
    void reset() noexcept override
    {
        for (std::size_t k = 0; k < kKnobs; ++k) { knobs_[k].aim (target_[k]); knobs_[k].snap(); }
        pitch_.reset();
        hand_.reset();
        clock_.reset();
        rest();
        at_ = 0;
        power_ = {};
        heard_ = pressure_ = single_ = sure_ = first_ = 0;
        duck_ = 1;
        hz_ = 0;
        loco_ = isLoco() ? 1 : 0;
        for (std::size_t v = 0; v < kSteamVersions; ++v) share_[v].set (v == version() ? 1 : 0);
    }
    void setParam (int index, float value) noexcept override
    {
        double v = 0;
        if (! tkt::tone::readParam (value, v)) return;
        if (index >= 0 && index < kKnobs)
        {
            target_[static_cast<std::size_t> (index)] = v;
            knobs_[static_cast<std::size_t> (index)].aim (v);
        }
        else if (index == kSteamPlace)
            place_ = static_cast<int> (std::lround (v * (kSteamModes * kSteamVersions - 1)));
    }
    int latencySamples() const noexcept override { return 0; }
    bool copyStateFrom (const Processor& other) noexcept override { *this = static_cast<const Steam&> (other); return true; }

    void process (float* l, float* r, int n, const Context& c) noexcept override
    {
        if (n <= 0) return;
        clock_.begin (c);
        for (int i = 0; i < n; ++i)
        {
            if (at_ == 0) onTick();
            at_ = (at_ + 1) % tick_;
            clock_.next();
            for (auto& k : knobs_) k.next();

            const float left = tame (l[i]), right = tame (r[i]);
            const float clean = c.clean != nullptr ? tame (c.clean[i]) : 0.5f * (left + right);
            hand_.write (clean);
            if (pitch_.write (clean, hand_.level() > Hand::kFloor)) news_ = true;
            const float x = 0.5f * (left + right);
            heard_ += 0.5 * (static_cast<double> (left) * static_cast<double> (left) + static_cast<double> (right) * static_cast<double> (right));

            const double blend = knobs_[Blend].now(), dry = tkt::space::addedDry (blend), wet = tkt::space::addedWet (blend);
            double y = 0;
            if (awake_)
            {
                double steam = 0;
                for (std::size_t v = 0; v < kSteamVersions; ++v)
                    if (share_[v].now > 0 || share_[v].step > 0)
                        steam += share_[v].next() * static_cast<double> (v == 0 ? reeds_.next (x) : v == 1 ? whisper_.next (x) : jet_.next (x));
                y = steam * gain_.next();
                if (kettle_.sounds()) y += kettle_.next() * whistle_.next();
                if (psst_.sounds()) y += psst_.next();
            }
            const auto add = static_cast<float> (wet * y);
            l[i] = static_cast<float> (dry) * left + add;
            r[i] = static_cast<float> (dry) * right + add;
        }
    }

private:
    /** No wild numbers get in. +24 dBFS does. */
    static float tame (float x) noexcept { return std::isfinite (x) ? std::clamp (x, -64.0f, 64.0f) : 0.0f; }
    std::size_t version() const noexcept { return static_cast<std::size_t> (place_ / kSteamModes); }
    bool isLoco() const noexcept { return place_ % kSteamModes == 1; }

    /** Nothing in it sounds, and nothing is left over. */
    void rest() noexcept
    {
        awake_ = false;
        reeds_.clear();
        whisper_.clear();
        jet_.clear();
        kettle_.clear();
        psst_.clear();
        gain_.set (0);
        whistle_.set (0);
    }

    void onTick() noexcept
    {
        const double ticks = rate_ / tick_, passed = 1 / ticks;
        const auto go = [&] (double& x, double to, double seconds) { x += (to - x) * perSample (seconds, ticks); };

        // How loud the note is that comes in here, wherever the pedal stands.
        const double now = heard_ / tick_;
        heard_ = 0;
        go (power_[0], now, now > power_[0] ? 0.010 : 0.022);
        go (power_[1], power_[0], power_[0] > power_[1] ? 0.004 : 0.120); // and what it was a moment ago, for the valve
        for (auto& p : power_) if (p < 1e-13) p = 0;
        const double level = std::sqrt (power_[0]);

        // The hand
        const bool struck = hand_.takeStruck(), let = hand_.takeLet(), ringing = hand_.ringing();
        const double since = hand_.sinceStroke();
        if (struck) { pressure_ *= 0.62; first_ = 0; }
        go (duck_, since < 0.032 ? 0.07 : 1.0, since < 0.032 ? 0.0018 : 0.030);

        // The note. In the first moments after a stroke nobody can know it, and the steam is low.
        if (news_)
        {
            news_ = false;
            if (pitch_.hz() > 0 && (hz_ <= 0 || std::abs (std::log2 (pitch_.hz() / hz_)) > 0.12)) { hz_ = pitch_.hz(); first_ = 0; }
        }
        if (pitch_.hz() > 0 && hz_ > 0) 
        {
            // Quick when it is sure, slow when another string beats with the note.
            const double sure = pitch_.single() ? pitch_.sure() : 0;
            hz_ *= std::exp2 (std::log2 (pitch_.hz() / hz_) * perSample (0.005 / (sure * sure * sure + 0.03), ticks));
        }
        if (ringing && since > 0.045)
        {
            const double to = pitch_.single() ? 1.0 : 0.0;
            go (single_, to, to > single_ ? 0.020 : 0.012);
            go (sure_, pitch_.single() ? pitch_.sure() : 0, 0.060);
            if (std::abs (to - single_) < 0.002) single_ = to;
            if (first_ <= 0 && since > 0.080) first_ = hz_;
        }

        // Pressure: up while a note is held, quicker while it is bent, and out in the rests.
        if (ringing && level > 1e-5)
        {
            const double bent = single_ > 0.5 && first_ > 0 ? std::min (2.0, 12 * std::abs (std::log2 (hz_ / first_))) : 0;
            pressure_ = std::min (1.0, pressure_ + passed * (1 + 0.5 * bent) / buildSeconds (knobs_[Pressure].now()));
        }
        else go (pressure_, 0, 0.35);
        if (pressure_ < 1e-6) pressure_ = 0;

        const double mode = isLoco() ? 1.0 : 0.0;
        loco_ = mode > loco_ ? std::min (mode, loco_ + passed / 0.02) : std::max (mode, loco_ - passed / 0.02);
        const double puff = 1 + loco_ * (puffAt() - 1);

        if (let) psst_.open (1.5 * knobs_[Valve].now() * std::sqrt (power_[1]) * std::pow (pressure_, 0.6));

        const double played = smoothstep (Hand::kFloor, 3 * Hand::kFloor, hand_.level());
        const double steam = level * played * duck_ * puff * kSteam * std::pow (knobs_[Amount].now(), 1.6) * fromDb (-11 + 11 * pressure_);
        const double bloom = smoothstep (0.45, 0.95, pressure_) * smoothstep (0.6, 1.0, single_) * smoothstep (0.45, 0.8, sure_) * played;
        const bool wanted = level * played > 1e-7 || let;
        if (! awake_ && ! wanted) { gain_.set (0); followVersion (true); return; }
        awake_ = true;
        gain_.aim (steam > 1e-7 ? steam : 0, tick_);
        followVersion (false);

        const double knob = knobs_[Whistle].now();
        kettle_.onTick (hz_, bloom, struck, rate_, tick_);
        whistle_.aim (0.62 * knob * knob * level, tick_);
        psst_.onTick (knobs_[Tone].now(), rate_, tick_);

        const Note note { std::max (50.0, hz_), hz_ > 0 ? single_ : 0, pressure_, knobs_[Tone].now(), &pitch_.peaks() };
        if (playing (0)) reeds_.onTick (note);
        if (playing (1)) whisper_.onTick (note);
        if (playing (2)) jet_.onTick (note);

        if (! wanted && gain_.now <= 0 && ! kettle_.sounds() && ! psst_.sounds()) rest();
    }

    static double buildSeconds (double knob) noexcept { return 3 * std::pow (1.0 / 6, knob); }

    bool playing (std::size_t v) const noexcept { return share_[v].now > 0 || share_[v].to > 0; }
    /** The version that is chosen takes over within 30 ms, and starts from nothing. */
    void followVersion (bool atOnce) noexcept
    {
        const std::size_t chosen = version();
        const double step = tick_ / (0.030 * rate_);
        for (std::size_t v = 0; v < kSteamVersions; ++v)
        {
            const bool was = playing (v);
            share_[v].aim (atOnce ? (v == chosen ? 1.0 : 0.0) : std::clamp (share_[v].to + (v == chosen ? step : -step), 0.0, 1.0), tick_);
            if (atOnce) share_[v].set (share_[v].to);
            if (was || ! playing (v)) continue;
            if (v == 0) reeds_.clear(); else if (v == 1) whisper_.clear(); else jet_.clear();
        }
    }

    /** One puff on every eighth note, the first of each beat a little stronger. */
    double puffAt() const noexcept
    {
        const double eighths = 2 * clock_.now(), whole = std::floor (eighths + 1e-6);
        const double lasts = 30 / clock_.bpm(), s = std::max (0.0, eighths - whole) * lasts;
        const double loud = std::fmod (std::abs (whole), 2.0) < 0.5 ? 1.8 : 1.35;
        return loud * (1 - std::exp (-(s + passedInTick()) / 0.0025)) * std::exp (-s / std::min (0.075, 0.28 * lasts));
    }
    double passedInTick() const noexcept { return tick_ / rate_; }

    static constexpr double kSteam = 0.85;

    std::array<double, kKnobs> target_ {};
    std::array<tkt::space::Glide, kKnobs> knobs_;
    tkt::space::SongClock clock_;
    Pitch pitch_;
    Hand hand_;
    Reeds reeds_;
    Whisper whisper_;
    Jet jet_;
    Kettle kettle_;
    Psst psst_;
    std::array<Line, kSteamVersions> share_;
    Line gain_, whistle_;
    std::array<double, 2> power_ {};
    double rate_ = 48000, heard_ = 0, pressure_ = 0, single_ = 0, sure_ = 0, duck_ = 1, hz_ = 0, first_ = 0, loco_ = 0;
    int tick_ = 16, at_ = 0, place_ = 0;
    bool awake_ = false, news_ = false;
};

} // namespace

std::unique_ptr<Processor> makeSteam() { return std::make_unique<Steam>(); }

} // namespace poljin
