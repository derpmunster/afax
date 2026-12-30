// Copied from github.com/derpmunster/takatalvi, core/src/tone/Convolver.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include "../strings/F4.h"
#include "D2.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <numbers>
#include <vector>

/** A long filter without latency whose work is spread evenly over the samples. */
namespace tkt::tone {

/** Memory that begins where four floats can be loaded at once. */
template <typename T>
struct InFours
{
    using value_type = T;
    InFours() = default;
    template <typename U> InFours (const InFours<U>&) noexcept {}
    T* allocate (std::size_t n) { return static_cast<T*> (::operator new (n * sizeof (T), std::align_val_t { 16 })); }
    void deallocate (T* p, std::size_t) noexcept { ::operator delete (p, std::align_val_t { 16 }); }
    template <typename U> bool operator== (const InFours<U>&) const noexcept { return true; }
};

/** Complex numbers, n real parts and then n imaginary parts. n is a multiple of four. */
class Spectrum
{
public:
    void resize (std::size_t n) { x_.assign (2 * n, 0.0f); }
    void clear() noexcept { std::fill (x_.begin(), x_.end(), 0.0f); }
    std::size_t size() const noexcept { return x_.size() / 2; }
    float* re() noexcept { return x_.data(); }
    float* im() noexcept { return x_.data() + size(); }
    const float* re() const noexcept { return x_.data(); }
    const float* im() const noexcept { return x_.data() + size(); }

private:
    std::vector<float, InFours<float>> x_;
};

/** The Fourier transform of a power of two from 8 up, cut into stages, so that a caller can do it piece by piece.
    There, the frequencies come out in bit-reversed order, and back takes them so. Every stage is n / 2 butterflies,
    and any run of them that starts and ends at a multiple of four can be done at a time. */
class Fourier
{
public:
    void prepare (std::size_t n)
    {
        n_ = n;
        stages_ = 0;
        for (auto k = n; k > 1; k /= 2) ++stages_;
        turn_.resize (n);
        for (std::size_t half = 1; half < n; half *= 2)
            for (std::size_t j = 0; j < half; ++j)
            {
                const double w = std::numbers::pi * static_cast<double> (j) / static_cast<double> (half);
                turn_.re()[half + j] = static_cast<float> (std::cos (w));
                turn_.im()[half + j] = static_cast<float> (-std::sin (w));
            }
    }
    std::size_t size() const noexcept { return n_; }
    /** The last two stages of the way there, and the first two of the way back, are done in one. */
    int stages() const noexcept { return stages_ - 1; }
    std::size_t place (std::size_t frequency) const noexcept
    {
        std::size_t r = 0;
        for (auto k = n_; k > 1; k /= 2) { r = 2 * r + frequency % 2; frequency /= 2; }
        return r;
    }

    void there (Spectrum& s, int stage, std::size_t from, std::size_t to) const noexcept
    {
        if (stage == stages() - 1) { smallThere (s, 2 * from, 2 * to); return; }
        const auto half = n_ >> (stage + 1);
        run (from, to, half, [&] (float* ar, float* ai, float* br, float* bi, const float* wr, const float* wi)
        {
            const F4 xr = F4::load (ar), xi = F4::load (ai), yr = F4::load (br), yi = F4::load (bi);
            const F4 dr = xr - yr, di = xi - yi, cr = F4::load (wr), ci = F4::load (wi);
            (xr + yr).store (ar);
            (xi + yi).store (ai);
            (dr * cr - di * ci).store (br);
            (dr * ci + di * cr).store (bi);
        }, s);
    }
    /** Not divided by n. */
    void back (Spectrum& s, int stage, std::size_t from, std::size_t to) const noexcept
    {
        if (stage == 0) { smallBack (s, 2 * from, 2 * to); return; }
        const auto half = std::size_t { 2 } << stage;
        run (from, to, half, [&] (float* ar, float* ai, float* br, float* bi, const float* wr, const float* wi)
        {
            const F4 xr = F4::load (ar), xi = F4::load (ai), yr = F4::load (br), yi = F4::load (bi), cr = F4::load (wr), ci = F4::load (wi);
            const F4 tr = yr * cr + yi * ci, ti = yi * cr - yr * ci;
            (xr + tr).store (ar);
            (xi + ti).store (ai);
            (xr - tr).store (br);
            (xi - ti).store (bi);
        }, s);
    }
    void there (Spectrum& s) const noexcept { for (int k = 0; k < stages(); ++k) there (s, k, 0, n_ / 2); }

private:
    template <typename Butterfly>
    void run (std::size_t from, std::size_t to, std::size_t half, Butterfly&& four, Spectrum& s) const noexcept
    {
        float *re = s.re(), *im = s.im();
        const float *wr = turn_.re() + half, *wi = turn_.im() + half;
        for (auto k = from; k < to; k += 4)
        {
            const auto j = k & (half - 1), a = 2 * (k - j) + j, b = a + half;
            four (re + a, im + a, re + b, im + b, wr + j, wi + j);
        }
    }
    static void smallThere (Spectrum& s, std::size_t from, std::size_t to) noexcept
    {
        float *re = s.re(), *im = s.im();
        for (auto k = from; k < to; k += 4)
        {
            float *r = re + k, *i = im + k;
            const float ar = r[0] + r[2], ai = i[0] + i[2], br = r[1] + r[3], bi = i[1] + i[3];
            const float cr = r[0] - r[2], ci = i[0] - i[2], dr = i[1] - i[3], di = r[3] - r[1]; // the last one turned by -90 degrees
            r[0] = ar + br; i[0] = ai + bi;
            r[1] = ar - br; i[1] = ai - bi;
            r[2] = cr + dr; i[2] = ci + di;
            r[3] = cr - dr; i[3] = ci - di;
        }
    }
    static void smallBack (Spectrum& s, std::size_t from, std::size_t to) noexcept
    {
        float *re = s.re(), *im = s.im();
        for (auto k = from; k < to; k += 4)
        {
            float *r = re + k, *i = im + k;
            const float ar = r[0] + r[1], ai = i[0] + i[1], br = r[0] - r[1], bi = i[0] - i[1];
            const float cr = r[2] + r[3], ci = i[2] + i[3], dr = i[3] - i[2], di = r[2] - r[3]; // and by +90 degrees
            r[0] = ar + cr; i[0] = ai + ci;
            r[2] = ar - cr; i[2] = ai - ci;
            r[1] = br + dr; i[1] = bi + di;
            r[3] = br - dr; i[3] = bi - di;
        }
    }

    std::size_t n_ = 0;
    int stages_ = 0;
    Spectrum turn_;
};

/** Left and right, each through its own filter. Left is the real part and right the imaginary part of one signal, so
    one transform does both. With a filter for the middle, (l + r) / 2, and one for the difference, (l - r) / 2:

        out = in * middle + conjugate (in * difference)

    The first taps are multiplied out sample by sample. The rest is cut into parts of 64, 512 and 4096 taps. A part of
    length B starts 2 B samples late, which leaves B samples to gather its input and B more to work it out. That work
    is a list of small steps, and every 16 samples the same share of it is done: no block is dearer than another,
    and as the samples are counted, the result does not depend on the blocks. */
class Convolver
{
public:
    /** The same length for both. Without `r` both sides go through `l`. */
    void prepare (const std::vector<double>& l, const std::vector<double>& r)
    {
        const auto length = l.size();
        head_.assign (kHead, D2 (0.0));
        for (std::size_t i = 0; i < std::min (kHead, length); ++i) head_[kHead - 1 - i] = D2 (l[i], r.empty() ? l[i] : r[i]);
        recent_.assign (2 * kHead, D2 (0.0));

        rows_.clear();
        for (std::size_t block = kHead / 2; 2 * block < length && block <= kLongest; block *= kStep)
        {
            const auto end = block == kLongest ? length : std::min (length, 2 * block * kStep);
            rows_.emplace_back();
            rows_.back().prepare (l, r, block, end);
        }
        const auto longest = rows_.empty() ? kHead : 4 * rows_.back().block();
        past_.resize (longest);
        clear();
    }
    void clear() noexcept
    {
        std::fill (recent_.begin(), recent_.end(), D2 (0.0));
        past_.clear();
        for (auto& row : rows_) row.clear();
        at_ = 0;
    }
    D2 operator() (D2 in) noexcept
    {
        const auto mask = past_.size() - 1;
        if (at_ % kGrid == 0)
            for (auto& row : rows_) row.work (past_, at_);
        past_.re()[at_ & mask] = static_cast<float> (in.left());
        past_.im()[at_ & mask] = static_cast<float> (in.right());

        // Each sample is kept twice, so that the last kHead of them are in one piece.
        const auto place = at_ % kHead;
        recent_[place] = recent_[place + kHead] = in;
        const D2 *x = recent_.data() + place + 1, *h = head_.data();
        D2 a (0.0), b (0.0), c (0.0), d (0.0);
        for (std::size_t i = 0; i < kHead; i += 4)
        {
            a = a + x[i] * h[i];
            b = b + x[i + 1] * h[i + 1];
            c = c + x[i + 2] * h[i + 2];
            d = d + x[i + 3] * h[i + 3];
        }
        D2 y = (a + b) + (c + d);
        for (const auto& row : rows_) y = y + row.at (at_);
        ++at_;
        return y;
    }

private:
    static constexpr std::size_t kHead = 128, kStep = 8, kLongest = 4096, kGrid = 16, kPiece = 128;

    /** All parts of one length. */
    class Row
    {
    public:
        void prepare (const std::vector<double>& l, const std::vector<double>& r, std::size_t block, std::size_t end)
        {
            block_ = block;
            const auto n = 2 * block;
            fourier_.prepare (n);
            parts_ = (end - 2 * block + block - 1) / block;
            sides_ = r.empty() ? 1 : 2;
            filter_.assign (sides_ * parts_, {});
            for (std::size_t side = 0; side < sides_; ++side)
                for (std::size_t p = 0; p < parts_; ++p)
                {
                    auto& f = filter_[side * parts_ + p];
                    f.resize (n);
                    for (std::size_t i = 0, k = 2 * block + p * block; i < block && k < end; ++i, ++k)
                    {
                        const double x = sides_ == 1 ? l[k] : side == 0 ? 0.5 * (l[k] + r[k]) : 0.5 * (l[k] - r[k]);
                        f.re()[i] = static_cast<float> (x / static_cast<double> (n));
                    }
                    fourier_.there (f);
                }
            heard_.assign (parts_, {});
            for (auto& s : heard_) s.resize (n);
            sum_.assign (sides_, {});
            for (auto& s : sum_) s.resize (n);
            for (auto& o : out_) o.resize (block);

            // The work of one block, in pieces of about the same size.
            steps_.clear();
            const auto pieces = [&] (Kind kind, std::size_t which, std::size_t count)
            {
                const auto piece = std::min (count, kPiece);
                for (std::size_t from = 0; from < count; from += piece) steps_.push_back ({ kind, which, from, from + piece });
            };
            pieces (Kind::Load, 0, n);
            for (int k = 0; k < fourier_.stages(); ++k) pieces (Kind::There, static_cast<std::size_t> (k), n / 2);
            for (std::size_t from = 0; from < n; from += kPiece)
                for (std::size_t p = 0; p < sides_ * parts_; ++p) steps_.push_back ({ Kind::Multiply, p, from, std::min (n, from + kPiece) });
            for (std::size_t side = 0; side < sides_; ++side)
                for (int k = 0; k < fourier_.stages(); ++k) pieces (side == 0 ? Kind::Back : Kind::BackDifference, static_cast<std::size_t> (k), n / 2);
            pieces (Kind::Store, 0, block);
            clear();
        }
        void clear() noexcept
        {
            for (auto& s : heard_) s.clear();
            for (auto& o : out_) o.clear();
            newest_ = done_ = 0;
            side_ = 0;
        }
        std::size_t block() const noexcept { return block_; }

        /** Every kGrid samples, before the sample `now` is there. */
        void work (const Spectrum& past, std::uint64_t now) noexcept
        {
            const auto place = now % block_;
            if (place == 0)
            {
                side_ = 1 - side_; // what was worked out during the last block is heard from here on
                done_ = 0;
                newest_ = newest_ == 0 ? parts_ - 1 : newest_ - 1;
                start_ = now - 2 * block_;
            }
            const auto due = static_cast<std::size_t> ((steps_.size() * (place + kGrid) + block_ - 1) / block_);
            for (; done_ < std::min (due, steps_.size()); ++done_) step (steps_[done_], past);
        }
        D2 at (std::uint64_t now) const noexcept
        {
            const auto& o = out_[side_];
            const auto i = now % block_;
            return { static_cast<double> (o.re()[i]), static_cast<double> (o.im()[i]) };
        }

    private:
        enum class Kind { Load, There, Multiply, Back, BackDifference, Store };
        struct Step { Kind kind; std::size_t which, from, to; };

        void step (const Step& s, const Spectrum& past) noexcept
        {
            auto& fresh = heard_[newest_];
            switch (s.kind)
            {
                case Kind::Load:
                {
                    const auto mask = past.size() - 1;
                    for (auto i = s.from; i < s.to; ++i)
                    {
                        const auto k = static_cast<std::size_t> (start_ + i) & mask;
                        fresh.re()[i] = past.re()[k];
                        fresh.im()[i] = past.im()[k];
                    }
                    break;
                }
                case Kind::There: fourier_.there (fresh, static_cast<int> (s.which), s.from, s.to); break;
                case Kind::Multiply:
                {
                    const auto p = s.which % parts_, side = s.which / parts_;
                    const auto& x = heard_[newest_ + p < parts_ ? newest_ + p : newest_ + p - parts_];
                    if (p == 0) multiply<true> (sum_[side], x, filter_[s.which], s.from, s.to);
                    else multiply<false> (sum_[side], x, filter_[s.which], s.from, s.to);
                    break;
                }
                case Kind::Back: fourier_.back (sum_[0], static_cast<int> (s.which), s.from, s.to); break;
                case Kind::BackDifference: fourier_.back (sum_[1], static_cast<int> (s.which), s.from, s.to); break;
                case Kind::Store:
                {
                    // Of the two blocks that went in, only the later one comes out whole.
                    auto& o = out_[1 - side_];
                    for (auto i = s.from; i < s.to; ++i)
                    {
                        float re = sum_[0].re()[block_ + i], im = sum_[0].im()[block_ + i];
                        if (sides_ == 2) { re += sum_[1].re()[block_ + i]; im -= sum_[1].im()[block_ + i]; }
                        o.re()[i] = re;
                        o.im()[i] = im;
                    }
                    break;
                }
            }
        }
        template <bool First>
        static void multiply (Spectrum& to, const Spectrum& x, const Spectrum& h, std::size_t from, std::size_t end) noexcept
        {
            for (auto i = from; i < end; i += 4)
            {
                const F4 xr = F4::load (x.re() + i), xi = F4::load (x.im() + i), hr = F4::load (h.re() + i), hi = F4::load (h.im() + i);
                const F4 re = xr * hr - xi * hi, im = xr * hi + xi * hr;
                (First ? re : F4::load (to.re() + i) + re).store (to.re() + i);
                (First ? im : F4::load (to.im() + i) + im).store (to.im() + i);
            }
        }

        std::size_t block_ = 0, parts_ = 0, sides_ = 1, newest_ = 0, done_ = 0, side_ = 0;
        std::uint64_t start_ = 0;
        Fourier fourier_;
        std::vector<Spectrum> filter_, heard_, sum_;
        std::array<Spectrum, 2> out_;
        std::vector<Step> steps_;
    };

    std::vector<D2> head_, recent_;
    Spectrum past_;
    std::vector<Row> rows_;
    std::uint64_t at_ = 0;
};

} // namespace tkt::tone
