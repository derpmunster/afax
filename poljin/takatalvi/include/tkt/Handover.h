// Copied from github.com/derpmunster/takatalvi, core/include/tkt/Handover.h at 38f3e2b. Don't edit: see poljin/takatalvi/README.md.
#pragma once
#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>

namespace tkt {

/** Hands things that are made elsewhere to the audio thread, which never waits and never frees.

    The box holds one: when several come before the audio thread looks, it finds the last. What it has finished
    with it marks, and the next give() or collect() on the other side frees it. */
template <typename T>
class Handover
{
public:
    // Any thread but the audio thread, one at a time.
    void give (T&& thing)
    {
        if (auto* unseen = box_.exchange (nullptr, std::memory_order_acq_rel))
            std::erase_if (all_, [unseen] (const auto& i) { return i.get() == unseen; });
        collect();
        all_.push_back (std::make_unique<Item> (std::move (thing)));
        box_.store (all_.back().get(), std::memory_order_release);
    }
    void collect() { std::erase_if (all_, [] (const auto& i) { return i->finished.load (std::memory_order_acquire); }); }
    int size() const noexcept { return static_cast<int> (all_.size()); }

    // Audio thread.
    bool hasNews() const noexcept { return box_.load (std::memory_order_relaxed) != nullptr; }
    /** The last thing given, or nullptr if there is none since the last time. */
    T* take() noexcept { return hasNews() ? box_.exchange (nullptr, std::memory_order_acq_rel) : nullptr; }
    /** Not to be touched on this thread again. nullptr is fine. */
    static void finish (T* thing) noexcept
    {
        if (thing != nullptr) static_cast<Item*> (thing)->finished.store (true, std::memory_order_release);
    }

private:
    struct Item : T
    {
        explicit Item (T&& t) : T (std::move (t)) {}
        std::atomic<bool> finished { false };
    };
    std::vector<std::unique_ptr<Item>> all_;
    std::atomic<Item*> box_ { nullptr };
};

} // namespace tkt
