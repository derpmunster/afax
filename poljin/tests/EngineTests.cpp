#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include <tkt/Pedals.h>
#include <atomic>
#include <chrono>
#include <set>
#include <thread>

using namespace poljin;
using namespace testtools;
namespace measure = tkt::measure;

static BoardOrder anyBoard (tkt::Rng& rng)
{
    std::vector<PedalId> shelf;
    for (const auto& p : pedalTable()) for (const int copy : { 1, 2 }) shelf.push_back ({ p.type, copy });
    BoardOrder b;
    b.count = static_cast<int> (rng.uniform() * (kMaxOnBoard + 1));
    for (int i = 0; i < b.count; ++i)
    {
        const auto k = static_cast<std::size_t> (rng.uniform() * static_cast<float> (shelf.size()));
        b.pedals[static_cast<std::size_t> (i)] = shelf[k];
        shelf.erase (shelf.begin() + static_cast<std::ptrdiff_t> (k));
    }
    b.beforeAmp = static_cast<int> (rng.uniform() * static_cast<float> (b.count + 1));
    return b;
}

/** Turns something, as a host or a hand would. */
static void turnSomething (Engine& e, tkt::Rng& rng)
{
    const auto draw = [&] (float min, float max) { return min + (max - min) * rng.uniform(); };
    if (rng.uniform() < 0.8f)
    {
        const auto k = static_cast<std::size_t> (rng.uniform() * static_cast<float> (pedalParams().size()));
        const auto kind = pedalParams()[k].kind;
        e.setPedalParam (static_cast<int> (k), kind == PedalParam::Kind::Menu ? std::floor (draw (0, kMaxModes)) : kind == PedalParam::Kind::On ? std::round (draw (0, 1.4f)) : draw (0, 1));
    }
    else
    {
        const auto& p = paramTable()[static_cast<std::size_t> (rng.uniform() * static_cast<float> (kNumParams))];
        e.setParam (p.param, draw (p.min, p.max));
    }
}

TEST ("engine", "every ID is there once, and in letters that every host can keep")
{
    std::set<std::string> ids;
    const auto add = [&] (std::string_view id)
    {
        CHECK (ids.insert (std::string (id)).second);
        for (const char c : id) CHECK ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
    };
    for (const auto& p : paramTable()) add (p.id);
    for (const auto& p : pedalParams()) add (p.id);
    std::cout << "    " << ids.size() << " parameters\n";
    CHECK (findPedalParam ("ped_kaiku_2_time") >= 0 && findPedalParam ("ped_kaiku_3_time") < 0);
}

TEST ("engine", "a pedal in one of Takatalvi's modes gives Takatalvi's samples")
{
    const auto x = guitar (6);
    for (int t = 0; t < tkt::kNumPedalTypes; ++t)
    {
        const auto& old = tkt::pedalInfo (static_cast<tkt::PedalType> (t));
        const auto& info = pedalInfo (static_cast<PedalType> (t));
        CHECK (old.id == info.id && old.name == info.name && old.numKnobs == info.numKnobs);
        for (int k = 0; k < old.numKnobs; ++k)
        {
            const auto& a = old.knobs[static_cast<std::size_t> (k)];
            const auto& b = info.knobs[static_cast<std::size_t> (k)];
            CHECK (a.id == b.id && a.def == b.def);
        }
        for (int mode = 0; mode < std::max (1, old.numModes); ++mode)
        {
            const auto a = tkt::makePedal (static_cast<tkt::PedalType> (t));
            const auto b = makePedal (static_cast<PedalType> (t));
            a->prepare (48000, 128);
            b->prepare (48000, 128);
            if (old.numModes > 0)
            {
                CHECK (old.modes[static_cast<std::size_t> (mode)] == info.menus[0].places[static_cast<std::size_t> (mode)]);
                a->setParam (old.numKnobs, static_cast<float> (mode) / static_cast<float> (old.numModes - 1));
                b->setParam (menuIndex (0), menuValue (mode));
            }
            a->reset();
            b->reset();
            auto al = x, ar = x, bl = x, br = x;
            tkt::Rng rng (static_cast<std::uint64_t> (10 * t + mode));
            for (std::size_t at = 0; at + 128 <= x.size(); at += 128)
            {
                if (at % 12800 == 0 && at > 0)
                {
                    const int k = static_cast<int> (rng.uniform() * static_cast<float> (old.numKnobs));
                    const float v = rng.uniform();
                    a->setParam (k, v);
                    b->setParam (k, v);
                }
                Context c;
                c.clean = x.data() + at;
                c.playing = true;
                c.beat = static_cast<double> (at) / 24000;
                a->process (al.data() + at, ar.data() + at, 128, c);
                b->process (bl.data() + at, br.data() + at, 128, c);
            }
            const bool same = al == bl && ar == br;
            if (! same) std::cout << "    " << info.name << " mode " << mode << " differs\n";
            CHECK (same);
        }
    }
}

TEST ("engine", "at its default a pedal is as loud as what goes in, and has no latency")
{
    // A plucked string by a formula is not a guitar, so the room here is wider than the target; the bench measures on recordings.
    const auto x = guitar (12);
    for (const auto& info : pedalTable())
        for (int m = 0; m < std::max (1, info.numMenus > 0 ? info.menus[0].count : 1); ++m)
        {
            Engine e;
            e.setParam (ParamId::AmpOn, 0);
            e.setParam (ParamId::CabOn, 0);
            e.setBoard (board (std::string (info.id) + ".1 |"));
            if (m > 0) e.setPedalParam (findPedalParam ("ped_" + std::string (info.id) + "_1_mode"), static_cast<float> (m));
            e.prepare (48000, 256);
            const auto out = play (e, x);
            double power = 0;
            for (const auto* side : { &out.l, &out.r }) power += std::pow (10, rmsDb (*side) / 10) / 2;
            CHECK_NEAR (std::string (info.name) + " " + std::string (info.numMenus > 0 ? info.menus[0].places[static_cast<std::size_t> (m)] : ""), 10 * std::log10 (power) - rmsDb (x), 0, 2.5);
        }
}

TEST ("engine", "every amp is equally late, also when the amp is off, and the empty board is a wire")
{
    Engine e;
    e.prepare (48000, 256);
    const int late = e.latencySamples();
    std::cout << "    latency: " << late << " samples at 48 kHz\n";
    e.setParam (ParamId::AmpOn, 0);
    e.setParam (ParamId::CabOn, 0);
    e.reset();
    const auto x = guitar (2);
    const auto out = play (e, x);
    int differ = 0;
    for (std::size_t i = static_cast<std::size_t> (late); i < x.size(); ++i) differ += out.l[i] != x[i - static_cast<std::size_t> (late)];
    CHECK_NEAR ("samples that differ", differ, 0, 0);
    for (int a = 0; a < kNumAmps; ++a)
    {
        const auto amp = makeAmp (static_cast<AmpKind> (a));
        amp->prepare (48000, 256);
        CHECK (amp->latencySamples() == late);
    }
}

TEST ("engine", "the same at every block size, whatever is turned")
{
    const auto x = guitar (8);
    const auto render = [&] (int block)
    {
        Engine e;
        e.setBoard (board ("routa.1 pakkanen.1 avanto.1 | revontuli.1 kaiku.1 usva.1"));
        e.prepare (48000, 1024);
        Stereo out { x, x };
        tkt::Rng rng (4);
        for (std::size_t at = 0; at < x.size(); at += static_cast<std::size_t> (block))
        {
            if (at % 4096 == 0) turnSomething (e, rng);
            const auto n = std::min (x.size() - at, static_cast<std::size_t> (block));
            e.process (out.l.data() + at, out.r.data() + at, static_cast<int> (n), { 120, static_cast<double> (at) / 24000, true });
        }
        return out;
    };
    const auto steady = render (1024);
    for (const int block : { 16, 64, 512 })
    {
        const auto heard = render (block);
        double most = 0;
        for (std::size_t i = 0; i < x.size(); ++i) most = std::max (most, static_cast<double> (std::abs (heard.l[i] - steady.l[i])));
        CHECK_NEAR (std::to_string (block) + " samples: largest difference", most, 0, 1e-5);
    }
}

TEST ("engine", "anything at any time, at every rate: no allocation, no wild number")
{
    for (const int rate : { 44100, 48000, 88200, 96000, 192000 })
    {
        Engine e;
        e.prepare (rate, 512);
        tkt::Rng rng (static_cast<std::uint64_t> (rate));
        Buffer l (4096), r (4096);
        double peak = 0;
        int bad = 0, allocations = 0, next = 0;
        for (int done = 0; done < 12 * rate;)
        {
            if (done >= next)
            {
                e.setBoard (anyBoard (rng));
                e.collect();
                next = done + static_cast<int> (static_cast<float> (rate) * 0.4f * rng.uniform());
            }
            const int n = 1 + static_cast<int> (rng.uniform() * (rng.uniform() < 0.1f ? 4095 : 512));
            const float loud = rng.uniform() < 0.05f ? 4.0f : rng.uniform() < 0.2f ? 0.0f : 0.1f;
            for (int i = 0; i < n; ++i) l[static_cast<std::size_t> (i)] = r[static_cast<std::size_t> (i)] = loud * rng.bipolar();
            if (rng.uniform() < 0.01f) l[0] = std::numeric_limits<float>::infinity();
            {
                const AllocationCounter counter;
                turnSomething (e, rng);
                e.process (l.data(), r.data(), n, { 60.0 + 100.0 * static_cast<double> (rng.uniform()), 0, rng.uniform() < 0.5f });
                allocations += counter.count();
            }
            for (int i = 0; i < n; ++i)
                for (const float v : { l[static_cast<std::size_t> (i)], r[static_cast<std::size_t> (i)] })
                    if (! std::isfinite (v)) ++bad; else peak = std::max (peak, std::abs (static_cast<double> (v)));
            done += n;
        }
        std::cout << "    " << rate << " Hz: peak " << 20 * std::log10 (peak) << " dBFS, " << bad << " bad samples, " << allocations << " allocations\n";
        CHECK (bad == 0 && allocations == 0 && peak < 1000);
    }
}

TEST ("engine", "boards and cabinets from another thread while it plays")
{
    Engine e;
    e.prepare (48000, 256);
    std::atomic<bool> stop { false };
    std::atomic<int> allocations { 0 }, wild { 0 };
    std::atomic<long> blocks { 0 };
    std::thread audio ([&]
    {
        tkt::Rng rng (2);
        Buffer l (256), r (256);
        while (! stop)
        {
            for (std::size_t i = 0; i < l.size(); ++i) l[i] = r[i] = 0.1f * rng.bipolar();
            {
                const AllocationCounter counter;
                turnSomething (e, rng);
                e.process (l.data(), r.data(), 256, {});
                allocations += counter.count();
            }
            for (const float v : l) wild += ! (std::abs (v) < 1000);
            if (++blocks % 32 == 0) std::this_thread::yield();
        }
    });
    tkt::Rng rng (9);
    const auto last = board ("routa.1 paine.2 | kaiku.1 usva.2");
    for (int i = 0; i < 400; ++i)
    {
        e.setBoard (anyBoard (rng));
        if (i % 4 == 0)
        {
            tkt::Impulse own;
            if (i % 12 != 0) for (int k = 0; k < 2000; ++k) own.l.push_back (rng.bipolar() * std::exp (-0.004f * static_cast<float> (k)));
            e.setOwnCabinet (own);
        }
        if (i % 5 == 0) e.collect();
        if (i % 7 == 0) std::this_thread::sleep_for (std::chrono::milliseconds (i % 20));
    }
    e.setBoard (last);
    const long from = blocks;
    while (blocks < from + 200) std::this_thread::sleep_for (std::chrono::milliseconds (1));
    stop = true;
    audio.join();
    CHECK_NEAR ("allocations and frees on the audio thread", allocations, 0, 0);
    CHECK_NEAR ("samples out of all bounds", wild, 0, 0);
    CHECK (e.board() == last);
}
