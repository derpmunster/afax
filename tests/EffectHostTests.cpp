#include "EffectHost.h"
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <random>
#include <thread>

using namespace afax;

namespace
{
    /** Test double that records lifecycle violations. */
    struct ProbeEffect final : Effect
    {
        using Effect::Effect;

        std::atomic<bool> isReady { false };
        std::atomic<bool> inProcess { false };
        static inline std::atomic<int> violations { 0 };
        static inline std::atomic<int> liveAllocations { 0 };
        std::vector<float> memory;

        void prepare (const juce::dsp::ProcessSpec&) override
        {
            if (inProcess.load())
                ++violations;
            memory.assign (4096, 0.0f);
            ++liveAllocations;
            isReady = true;
        }

        void release() override
        {
            if (inProcess.load())
                ++violations;
            isReady = false;
            memory = {};
            --liveAllocations;
        }

        void reset() override {}

        void process (const ProcessContext& c) override
        {
            inProcess = true;
            if (! isReady.load() || memory.empty())
                ++violations;
            c.main.applyGain (1.0f);
            inProcess = false;
        }
    };

    std::vector<std::unique_ptr<Effect>> makeProbes()
    {
        std::vector<std::unique_ptr<Effect>> v;
        for (int i = 0; i < numEffects; ++i)
            v.push_back (std::make_unique<ProbeEffect> (static_cast<EffectId> (i)));
        return v;
    }
} // namespace

TEST_CASE ("EffectHost never processes an unprepared effect under concurrent switching", "[host][threads]")
{
    ProbeEffect::violations = 0;
    ProbeEffect::liveAllocations = 0;

    EffectHost host (makeProbes());
    host.prepareToPlay ({ 48000.0, 64, 2 }, 0);

    std::atomic<int> target { 0 };
    std::atomic<bool> running { true };

    std::thread service ([&]
    {
        while (running.load())
        {
            host.service (target.load());
            std::this_thread::yield();
        }
    });

    juce::AudioBuffer<float> buf (2, 64), scratch (2, 64);
    std::mt19937 rng (7);
    for (int block = 0; block < 60000; ++block)
    {
        if (block % 37 == 0)
            target = (int) (rng() % (unsigned) numEffects);
        host.process ({ buf, nullptr }, target.load(), false, scratch);
    }

    running = false;
    service.join();

    CHECK (ProbeEffect::violations.load() == 0);

    // Once things settle, exactly one effect holds memory.
    for (int k = 0; k < 2000; ++k)
    {
        host.process ({ buf, nullptr }, target.load(), false, scratch);
        host.service (target.load());
    }
    CHECK (host.getNumPrepared() == 1);
    CHECK (ProbeEffect::liveAllocations.load() == 1);
    CHECK (host.getActiveIndex() == target.load());

    host.releaseAll();
    CHECK (ProbeEffect::liveAllocations.load() == 0);
}
