#include "Voiced.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace poljin {

static constexpr float kSilence = 1.0e-5f; // -100 dBFS

Voiced::Voiced (PedalType t) : info_ (pedalInfo (t)) {}

int Voiced::add (Circuit c)
{
    slow_.push_back (dynamic_cast<SlowTwin*> (c.sound.get()));
    circuits_.push_back (std::move (c));
    return static_cast<int> (circuits_.size()) - 1;
}

void Voiced::at (int mode, int second, int circuit, int inner)
{
    ways_[static_cast<std::size_t> (mode)][static_cast<std::size_t> (second)] = { circuit, inner };
}

void Voiced::prepare (double rate, int maxBlock)
{
    fade_ = std::max (2, static_cast<int> (std::lround (kFade * rate)));
    unheard_ = static_cast<int> (std::lround (kUnheard * rate));
    quietEnough_ = static_cast<int> (std::lround (4.0 * rate));
    longest_ = static_cast<int> (std::lround (10.0 * rate));
    end_ = static_cast<int> (std::lround (3.0 * rate));
    for (auto& c : circuits_) c.sound->prepare (rate, maxBlock);
    if (circuits_.size() > 1)
        for (auto* v : { &dryL_, &dryR_, &outL_, &outR_ }) v->assign (static_cast<std::size_t> (maxBlock), 0.0f);
    reset();
}

Voiced::Way Voiced::way() const noexcept
{
    const auto w = ways_[static_cast<std::size_t> (s_.place[0])][static_cast<std::size_t> (s_.place[1])];
    return w.circuit >= 0 ? w : Way { 0, 0 };
}

void Voiced::follow() noexcept
{
    const auto w = way();
    s_.wanted = w.circuit;
    auto& c = circuits_[static_cast<std::size_t> (w.circuit)];
    if (c.modeParam >= 0 && c.modes > 1)
        c.sound->setParam (c.modeParam, static_cast<float> (w.inner) / static_cast<float> (c.modes - 1));
}

void Voiced::setParam (int index, float v) noexcept
{
    if (index >= kMaxKnobs)
    {
        const int menu = index - kMaxKnobs;
        if (menu >= info_.numMenus) return;
        s_.place[static_cast<std::size_t> (menu)] = menuPlace (info_.menus[static_cast<std::size_t> (menu)], v);
        follow();
        return;
    }
    if (index < info_.numKnobs)
        for (auto& c : circuits_) c.sound->setParam (index, v);
}

void Voiced::reset() noexcept
{
    follow();
    for (auto& c : circuits_) c.sound->hurry (s_.hurried);
    circuits_[static_cast<std::size_t> (s_.wanted)].sound->reset();
    s_.now = s_.wanted;
    s_.next = -1;
    s_.at = 0;
    s_.feed.fill (0);
    s_.runs.fill (false);
    s_.quiet.fill (0);
    s_.age.fill (0);
    s_.feed[static_cast<std::size_t> (s_.now)] = 1;
    s_.runs[static_cast<std::size_t> (s_.now)] = true;
}

void Voiced::hurry (bool on) noexcept
{
    s_.hurried = on;
    for (auto& c : circuits_) c.sound->hurry (on);
}

bool Voiced::copy (const Processor& other, bool slowly) noexcept
{
    const auto& o = static_cast<const Voiced&> (other);
    for (std::size_t i = 0; i < circuits_.size(); ++i) // the others start from silence anyway
        if (circuits_.size() == 1 || o.s_.runs[i] || static_cast<int> (i) == o.s_.now || static_cast<int> (i) == o.s_.next)
        {
            const auto& from = *o.circuits_[i].sound;
            if (! (slowly && slow_[i] != nullptr ? slow_[i]->startCopyFrom (from) : circuits_[i].sound->copyStateFrom (from))) return false;
        }
    s_ = o.s_;
    return true;
}

void Voiced::finishCopy() noexcept
{
    for (auto* s : slow_) if (s != nullptr) s->finishCopy();
}

void Voiced::process (float* l, float* r, int n, const Context& c) noexcept
{
    const bool still = s_.wanted == s_.now && s_.next < 0;
    if (! info_.tail)
    {
        if (still) circuits_[static_cast<std::size_t> (s_.now)].sound->process (l, r, n, c);
        else       processFading (l, r, n, c);
        return;
    }
    const auto now = static_cast<std::size_t> (s_.now);
    if (still && s_.feed[now] >= 1 && s_.age[now] == 0 && std::count (s_.runs.begin(), s_.runs.end(), true) == 1)
        circuits_[now].sound->process (l, r, n, c);
    else
        processRinging (l, r, n, c);
}

static Context later (const Context& c, int offset) noexcept
{
    auto out = c;
    out.clean += offset;
    if (c.playing) out.beat += offset * c.bpm / (60.0 * c.sampleRate);
    return out;
}

void Voiced::processFading (float* l, float* r, int n, const Context& context) noexcept
{
    for (int done = 0; done < n;)
    {
        const auto c = later (context, done);
        if (s_.next < 0)
        {
            if (s_.wanted == s_.now)
            {
                circuits_[static_cast<std::size_t> (s_.now)].sound->process (l + done, r + done, n - done, c);
                return;
            }
            s_.next = s_.wanted;
            auto& next = *circuits_[static_cast<std::size_t> (s_.next)].sound;
            next.reset();
            next.hurry (true);
            s_.at = 0;
            s_.ab = s_.aa = s_.bb = 0;
        }
        const int run = std::min (n - done, (s_.at < unheard_ ? unheard_ : fade_) - s_.at);
        float *a = l + done, *b = r + done, *newL = outL_.data(), *newR = outR_.data();
        std::copy_n (a, run, newL);
        std::copy_n (b, run, newR);
        circuits_[static_cast<std::size_t> (s_.now)].sound->process (a, b, run, c);
        auto& next = *circuits_[static_cast<std::size_t> (s_.next)].sound;
        next.process (newL, newR, run, c);
        for (int i = 0; i < run; ++i)
        {
            const double x = static_cast<double> (a[i]) + static_cast<double> (b[i]), y = static_cast<double> (newL[i]) + static_cast<double> (newR[i]);
            s_.ab += x * y;
            s_.aa += x * x;
            s_.bb += y * y;
            const int along = s_.at + i + 1 - unheard_;
            if (along <= 0) continue;
            const auto alike = s_.aa * s_.bb > 1e-16 ? static_cast<float> (std::clamp (s_.ab / std::sqrt (s_.aa * s_.bb), -0.5, 1.0)) : 1.0f;
            const float in = 0.5f - 0.5f * std::cos (std::numbers::pi_v<float> * static_cast<float> (along) / static_cast<float> (fade_ + 1 - unheard_));
            const float out = 1.0f - in, even = 1.0f / std::sqrt (in * in + out * out + 2.0f * alike * in * out);
            a[i] = even * (out * a[i] + in * newL[i]);
            b[i] = even * (out * b[i] + in * newR[i]);
        }
        done += run;
        if ((s_.at += run) == unheard_) next.hurry (s_.hurried);
        if (s_.at >= fade_)
        {
            s_.now = s_.next;
            s_.next = -1;
        }
    }
}

void Voiced::processRinging (float* l, float* r, int n, const Context& c) noexcept
{
    if (s_.wanted != s_.now)
    {
        s_.now = s_.wanted;
        const auto w = static_cast<std::size_t> (s_.now);
        if (! s_.runs[w])
        {
            circuits_[w].sound->reset();
            s_.runs[w] = true;
            s_.feed[w] = 0;
            s_.age[w] = 0;
        }
        s_.quiet[w] = 0;
    }
    std::copy_n (l, n, dryL_.data());
    std::copy_n (r, n, dryR_.data());
    std::fill_n (l, n, 0.0f);
    std::fill_n (r, n, 0.0f);
    const float step = 1.0f / static_cast<float> (fade_);

    // The one that is chosen gets what the others leave, so that the untouched sound is whole at every moment.
    std::array<float, kMaxModes> start = s_.feed;
    const auto feedAt = [&] (std::size_t k, int i) { return std::max (0.0f, start[k] - step * static_cast<float> (i + 1)); };
    for (std::size_t k = 0; k < circuits_.size(); ++k)
    {
        if (! s_.runs[k]) continue;
        const bool chosen = static_cast<int> (k) == s_.now;
        for (int i = 0; i < n; ++i)
        {
            float feed = 0;
            if (! chosen) feed = feedAt (k, i);
            else
            {
                feed = 1;
                for (std::size_t j = 0; j < circuits_.size(); ++j) if (j != k && s_.runs[j]) feed -= feedAt (j, i);
            }
            outL_[static_cast<std::size_t> (i)] = feed * dryL_[static_cast<std::size_t> (i)];
            outR_[static_cast<std::size_t> (i)] = feed * dryR_[static_cast<std::size_t> (i)];
        }
        circuits_[k].sound->process (outL_.data(), outR_.data(), n, c);
        for (int i = 0; i < n; ++i)
        {
            const auto j = static_cast<std::size_t> (i);
            // Chosen again while it is being turned down, it comes back within 20 ms.
            s_.age[k] = chosen ? std::max (0, std::min (s_.age[k], longest_ + end_) - (s_.age[k] > longest_ ? 1 + end_ / fade_ : s_.age[k])) : std::min (s_.age[k] + 1, longest_ + end_);
            const float level = s_.age[k] <= longest_ ? 1.0f : 1.0f - static_cast<float> (s_.age[k] - longest_) / static_cast<float> (end_);
            l[i] += level * outL_[j];
            r[i] += level * outR_[j];
            s_.quiet[k] = std::max (std::abs (outL_[j]), std::abs (outR_[j])) < kSilence ? s_.quiet[k] + 1 : 0;
        }
    }
    float others = 0;
    for (std::size_t k = 0; k < circuits_.size(); ++k)
        if (s_.runs[k] && static_cast<int> (k) != s_.now)
        {
            s_.feed[k] = feedAt (k, n - 1);
            others += s_.feed[k];
        }
    s_.feed[static_cast<std::size_t> (s_.now)] = 1.0f - others;
    for (std::size_t k = 0; k < circuits_.size(); ++k)
        if (static_cast<int> (k) != s_.now && s_.runs[k] && s_.feed[k] <= 0 && (s_.quiet[k] >= quietEnough_ || s_.age[k] >= longest_ + end_))
        {
            s_.runs[k] = false;
            s_.feed[k] = 0;
        }
}

} // namespace poljin
