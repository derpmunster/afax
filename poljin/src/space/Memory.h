#pragma once
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace poljin {

/** The last values of `Width` channels side by side, for delays. Clearing it takes no time, and neither does becoming the
    twin of another one, see SlowTwin.

    What was there before clear() is still in it. So for as long as a reader could get to that, or to what is still lying in
    the other one, it has to read with care, which costs two comparisons. plain() says when that is over. */
template <typename T, int Width>
class Memory
{
public:
    /** Allocates. `reach`: how far back anyone will read. `maxBlock`: how far ahead the one it is copied from may be. */
    void prepare (int reach, int maxBlock, double rate)
    {
        std::size_t size = 16;
        while (size < static_cast<std::size_t> (reach) + static_cast<std::size_t> (maxBlock) + 8) size *= 2;
        data_.assign (size * Width, T {});
        mask_ = static_cast<std::int64_t> (size) - 1;
        reach_ = reach;
        perSample_ = 1 / (kCopySeconds * rate);
        written_ = 0;
        clear();
    }
    void clear() noexcept { start_ = written_; from_ = nullptr; }

    void push (const T* x) noexcept
    {
        std::copy_n (x, Width, data_.begin() + static_cast<std::ptrdiff_t> ((written_ & mask_) * Width));
        ++written_;
    }
    /** Another value in place of the last one. */
    void amend (const T* x) noexcept { --written_; push (x); }
    bool plain() const noexcept { return from_ == nullptr && written_ - start_ >= reach_; }
    /** The value `back` pushes ago; 1 is the last. Silence before clear(). */
    template <bool Careful>
    T at (int channel, std::int64_t back) const noexcept
    {
        const auto when = written_ - back;
        const auto place = static_cast<std::size_t> ((when & mask_) * Width + channel);
        if constexpr (Careful)
        {
            if (when < start_) return T {};
            if (from_ != nullptr && when >= next_ && when < end_) return from_[place];
        }
        return data_[place];
    }

    /** Makes the next assignment one that goes on slowly. */
    void copySlowly() noexcept { slowly_ = true; }
    Memory() = default;
    Memory (const Memory&) = default;
    /** Allocates nothing if both were prepared alike, and copies only what can still be read. */
    Memory& operator= (const Memory& o)
    {
        if (this == &o) return *this;
        const bool slowly = std::exchange (slowly_, false);
        if (data_.size() != o.data_.size()) data_.assign (o.data_.size(), T {});
        mask_ = o.mask_;
        reach_ = o.reach_;
        written_ = o.written_;
        start_ = o.start_;
        perSample_ = o.perSample_;
        next_ = std::max (start_, written_ - reach_);
        end_ = written_;
        whole_ = end_ - next_;
        from_ = o.data_.data();
        if (o.from_ != nullptr) // a twin of one that isn't whole yet
        {
            for (auto when = next_; when < end_; ++when)
                for (int k = 0; k < Width; ++k) data_[static_cast<std::size_t> ((when & mask_) * Width + k)] = o.template at<true> (k, written_ - when);
            from_ = nullptr;
        }
        else if (! slowly) finishCopy();
        return *this;
    }
    /** Before every `n` samples. The oldest goes first: the other one will write over it first. */
    void goOnCopying (int n) noexcept
    {
        // Never slower than the other one writes, or a short memory would be written over before it is copied.
        if (from_ != nullptr) copy (n + 1 + static_cast<std::int64_t> (std::min (1.0, n * perSample_) * static_cast<double> (whole_)));
    }
    void finishCopy() noexcept { if (from_ != nullptr) copy (end_ - next_); }

private:
    static constexpr double kCopySeconds = 0.050; // well within a change of the board, which takes 70 ms

    void copy (std::int64_t frames) noexcept
    {
        const auto to = std::min (end_, next_ + frames);
        while (next_ < to)
        {
            const auto place = next_ & mask_, run = std::min (to - next_, mask_ + 1 - place);
            std::copy_n (from_ + place * Width, run * Width, data_.begin() + place * Width);
            next_ += run;
        }
        if (next_ >= end_) from_ = nullptr;
    }

    std::vector<T> data_;
    std::int64_t mask_ = 0, reach_ = 0, written_ = 0, start_ = 0;
    // While it is copied: from next_ to end_ it is still in the other one
    const T* from_ = nullptr;
    std::int64_t next_ = 0, end_ = 0, whole_ = 0;
    double perSample_ = 1;
    bool slowly_ = false;
};

} // namespace poljin
