#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "engine/BoardFile.h"
#include <iterator>
#include <fstream>
#include <filesystem>
#include <tkt/Pedals.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <limits>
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

/** A real pedal that can only be copied at once. */
struct AtOnce final : Processor
{
    explicit AtOnce (PedalType t) : p (makePedal (t)) {}
    void prepare (double rate, int block) override { p->prepare (rate, block); }
    void reset() noexcept override { p->reset(); }
    void setParam (int k, float v) noexcept override { p->setParam (k, v); }
    void process (float* l, float* r, int n, const Context& c) noexcept override { p->process (l, r, n, c); }
    int latencySamples() const noexcept override { return 0; }
    void hurry (bool on) noexcept override { p->hurry (on); }
    bool copyStateFrom (const Processor& o) noexcept override { return p->copyStateFrom (*static_cast<const AtOnce&> (o).p); }
    std::unique_ptr<Processor> p;
};

TEST ("engine", "a memory that is copied a little at a time sounds as one that is copied at once")
{
    for (const int rate : { 48000, 192000 })
        for (const int block : { 64, 2048 })
        {
            const auto x = guitar (4, rate);
            const auto render = [&] (bool slowly)
            {
                Engine e;
                if (! slowly) e.setPedalFactory ([] (PedalType t) -> std::unique_ptr<Processor> { return std::make_unique<AtOnce> (t); });
                e.setParam (ParamId::AmpOn, 0);
                e.setParam (ParamId::CabOn, 0);
                e.setBoard (board ("| kaiku.1 usva.1 napa.1"));
                e.setPedalParam (findPedalParam ("ped_kaiku_1_voice"), 1);
                e.setPedalParam (findPedalParam ("ped_usva_1_mode"), 2);
                e.setPedalParam (findPedalParam ("ped_usva_1_decay"), 0.8f);
                e.prepare (rate, block);
                Stereo out { x, x };
                tkt::Rng rng (3);
                const char* orders[] { "| napa.1 kaiku.1 usva.1", "| usva.1 napa.1 kaiku.1", "| kaiku.1 usva.1 napa.1", "kaiku.1 | napa.1 usva.1", "| usva.1 avanto.1", "| kaiku.1 usva.1" };
                const std::string knobs[] { "ped_usva_1_size", "ped_usva_1_delay", "ped_kaiku_1_time", "ped_kaiku_1_drift", "ped_usva_1_decay" };
                for (std::size_t at = 0; at < x.size(); at += static_cast<std::size_t> (block))
                {
                    if (at > 0 && at % (3 * 8192) == 0) e.setBoard (board (orders[at / (3 * 8192) % 6]));
                    if (at % 4096 == 0) e.setPedalParam (findPedalParam (knobs[static_cast<std::size_t> (rng.uniform() * 5)]), rng.uniform());
                    if (at % 65536 == 32768) e.setPedalParam (findPedalParam ("ped_kaiku_1_voice"), static_cast<float> (at / 65536 % 2));
                    const auto n = std::min (x.size() - at, static_cast<std::size_t> (block));
                    e.process (out.l.data() + at, out.r.data() + at, static_cast<int> (n), { 120, static_cast<double> (at) / (0.5 * rate), true });
                }
                return out;
            };
            const auto a = render (true), b = render (false);
            CHECK (a.l == b.l && a.r == b.r);
            CHECK (rmsDb (a.l) > -60);
        }
}

TEST ("engine", "emptied a little at a time it is as new")
{
    const auto x = guitar (3);
    const auto set = [&] (Engine& e)
    {
        e.setParam (ParamId::AmpOn, 0); // the amps and cabinets are not quite as new after a reset()
        e.setParam (ParamId::CabOn, 0);
        e.setBoard (board ("pakkanen.1 | kaiku.1 usva.1 kaiku.2 usva.2"));
        e.setPedalParam (findPedalParam ("ped_kaiku_1_voice"), 1);
        e.setPedalParam (findPedalParam ("ped_usva_1_mode"), 2);
        e.prepare (48000, 64);
    };
    Engine a, b;
    set (a);
    set (b);
    testtools::play (a, x, 64);
    int blocks = 1;
    {
        const AllocationCounter counter;
        while (! a.resetSome (64)) ++blocks;
        a.reset();
        CHECK (counter.count() == 0);
    }
    CHECK_NEAR ("blocks of 64 samples, with four tails on the board", blocks, 3, 2);
    const auto one = testtools::play (a, x, 64), two = testtools::play (b, x, 64);
    CHECK (one.l == two.l && one.r == two.r);
}

TEST ("engine", "the longest block after a reorder and when a bypass ends")
{
    // Prints. It fails only at four times the target, because the machines that build this are shared and slow.
    using Clock = std::chrono::steady_clock;
    for (const int rate : { 96000, 192000 })
    {
        const double lasts = 64.0 / rate;
        const auto x = guitar (4, rate);
        Engine e;
        e.setParam (ParamId::AmpOn, 0);
        e.setParam (ParamId::CabOn, 0);
        e.setBoard (board ("| kaiku.1 usva.1 napa.1"));
        e.setPedalParam (findPedalParam ("ped_kaiku_1_voice"), 1);
        e.setPedalParam (findPedalParam ("ped_usva_1_mode"), 2);
        e.prepare (rate, 64);
        Buffer l (64), r (64);
        std::size_t at = 0;
        const auto one = [&]
        {
            std::copy_n (x.begin() + static_cast<std::ptrdiff_t> (at), 64, l.begin());
            std::copy_n (l.begin(), 64, r.begin());
            const auto start = Clock::now();
            e.process (l.data(), r.data(), 64, {});
            at = (at + 64) % (x.size() - 64);
            return 100 * std::chrono::duration<double> (Clock::now() - start).count() / lasts;
        };
        for (int k = 0; k < 3 * rate / 64; ++k) one();
        std::vector<double> usual, worst, calm;
        std::vector<std::vector<double>> each (static_cast<std::size_t> (rate / 10 / 64)); // the same block of every reorder
        for (int k = 0; k < 4000; ++k) usual.push_back (one());
        for (int k = 0; k < 7; ++k)
        {
            e.setBoard (board (k % 2 == 0 ? "| usva.1 kaiku.1 napa.1" : "| kaiku.1 usva.1 napa.1"));
            double most = 0;
            for (auto& block : each) { block.push_back (one()); most = std::max (most, block.back()); }
            worst.push_back (most);
            e.collect();
            for (int i = 0; i < 11 * rate / 64; ++i) one(); // until the echoes of the place before have rung out
            most = 0;
            for (int i = 0; i < rate / 10 / 64; ++i) most = std::max (most, one());
            calm.push_back (most);
        }
        std::sort (usual.begin(), usual.end());
        std::sort (worst.begin(), worst.end());
        std::sort (calm.begin(), calm.end());
        // What the machine does beside this hits another block every time. What the code does hits the same.
        double own = 0;
        for (auto& block : each) { std::sort (block.begin(), block.end()); own = std::max (own, block[3]); }
        std::cout << "    " << rate << " Hz, Tape and Plate, % of a block of 64 samples: usual " << usual[2000] << "; after a reorder " << own << " (target 60; the longest block, each taken as the middle of seven reorders). The longest of a single reorder: least " << worst[0] << ", middle " << worst[3] << ", most " << worst[6] << ". Of as many blocks without one: middle " << calm[3] << ", most " << calm[6] << "\n";
        CHECK (own < 4 * 60);

        for (const char* pedals : { "| kaiku.1 usva.1", "| kaiku.2 usva.2" }) // the second is Takatalvi's own delay and reverb, whose memory is emptied in one piece
        {
            e.setBoard (board (pedals));
            std::vector<double> whole, some, last;
            for (int k = 0; k < 10; ++k)
            {
                for (int i = 0; i < 3 * rate / 64; ++i) one();
                e.collect();
                const auto timed = [&] (auto&& f) { const auto start = Clock::now(); f(); return 100 * std::chrono::duration<double> (Clock::now() - start).count() / lasts; };
                if (k % 2 == 0) { whole.push_back (timed ([&] { e.reset(); })); continue; }
                double most = 0;
                for (bool done = false; ! done;) most = std::max (most, timed ([&] { done = e.resetSome (64); }));
                some.push_back (most);
                last.push_back (timed ([&] { e.reset(); }) + one());
            }
            for (auto* v : { &whole, &some, &last }) std::sort (v->begin(), v->end());
            std::cout << "      " << pedals << ", emptied at once " << whole[2] << "; a little at a time, the longest block " << some[2] << ", and the first that plays " << last[2] << "\n";
            CHECK (last[2] < 4 * 60);
        }
    }
}

//============================================================================== the quick knobs
static QuickMap quickMap (std::string_view text)
{
    std::string why;
    const auto map = parseQuick (text, why);
    if (! map) throw std::runtime_error (why);
    return *map;
}

/** What the map says, worked out here once more, so that the engine isn't checked against itself. */
static float byHand (float own, const QuickMap& map, std::string_view id, const std::array<float, 5>& quick)
{
    double sum = 0;
    for (std::size_t q = 0; q < map.size(); ++q)
        for (const auto& t : map[q]) if (t.id == id) sum += static_cast<double> (t.amount) * 2 * (static_cast<double> (quick[q]) - 0.5);
    return static_cast<float> (std::clamp (static_cast<double> (own) + sum, 0.0, 1.0));
}

TEST ("engine", "quick knobs: the text of a map, there and back, and what is wrong with a bad one")
{
    const std::string text = "drive: ped_pakkanen_1_drive +0.4, amp_gain +0.2; space: ped_usva_1_blend -0.55";
    const auto map = quickMap (text);
    CHECK (map[0].size() == 2 && map[0][1] == (QuickTarget { "amp_gain", 0.2f }) && map[4].size() == 1 && map[4][0].amount == -0.55f && map[1].empty());
    CHECK (quickText (map) == text);
    CHECK (quickText (QuickMap {}).empty() && quickMap ("") == QuickMap {} && quickMap ("  ") == QuickMap {});
    CHECK (quickMap ("space:ped_usva_1_blend 0.5;drive:amp_gain -1") == quickMap (" drive : amp_gain  -1.0 ; space : ped_usva_1_blend +0.5 "));

    std::vector<std::string> ids;
    std::string why;
    for (const auto& p : pedalParams()) if (canBeQuick (p.id, why)) ids.push_back (p.id);
    for (const auto& p : paramTable()) if (canBeQuick (p.id, why)) ids.emplace_back (p.id);
    tkt::Rng rng (5);
    for (int i = 0; i < 1000; ++i)
    {
        QuickMap any;
        for (auto& all : any)
            for (int k = 0; k < static_cast<int> (rng.uniform() * 7); ++k)
                if (const auto& id = ids[static_cast<std::size_t> (rng.uniform() * static_cast<float> (ids.size()))]; std::none_of (all.begin(), all.end(), [&] (const auto& t) { return t.id == id; }))
                    all.push_back ({ id, std::round (2000 * rng.uniform() - 1000) / 1000 });
        CHECK (quickMap (quickText (any)) == any);
    }
    for (const auto& p : pedalParams())
        CHECK (canBeQuick (p.id, why) == (p.kind == PedalParam::Kind::Knob && ! p.id.ends_with ("_level")));

    for (const auto* bad : { "ped_usva_1_blend +0.5", "treble: amp_gain +0.1", "drive: amp_gain +0.1; drive: amp_bass +0.1", "drive:", "drive: amp_gain", "drive: amp_gain +a", "drive: amp_gain +0.1,, amp_bass +0.1",
                             "drive: ped_usva_3_blend +0.5", "drive: ped_pakkanen_1_mode +0.5", "drive: ped_pakkanen_1_on +0.5", "drive: ped_pakkanen_1_level +0.5", "drive: input_gain +0.5", "drive: output_gain +0.5",
                             "drive: amp_model +0.5", "drive: bypass +0.5", "drive: quick_space +0.5", "drive: amp_gain +1.01", "drive: amp_gain -1.5", "drive: amp_gain nan", "drive: amp_gain +0.1, amp_gain +0.2", "drive: amp_gain +0.1 +0.2",
                             "body: amp_gain +0.1, amp_bass +0.1, amp_middle +0.1, amp_treble +0.1, amp_presence +0.1, amp_master +0.1, amp_sag +0.1" })
    {
        why.clear();
        CHECK (! parseQuick (bad, why) && ! why.empty());
        std::cout << "    " << bad << ": " << why << "\n";
    }
    QuickMap broken;
    broken[0].push_back ({ "amp_gain", std::numeric_limits<float>::quiet_NaN() });
    CHECK (! isValid (broken, why));
}

TEST ("engine", "quick knobs: the usual map of every board")
{
    tkt::Rng rng (8);
    std::string why;
    const auto check = [&] (const BoardOrder& b)
    {
        const auto map = usualQuick (b);
        CHECK (isValid (map, why));
        CHECK (quickMap (quickText (map)) == map);
        for (const auto& all : map)
            for (const auto& t : all)
            {
                const int k = findPedalParam (t.id);
                CHECK (k < 0 ? t.id.starts_with ("amp_") : stands (b, pedalParams()[static_cast<std::size_t> (k)].pedal));
                // Both ways it can be heard, and one of the two ends isn't the other one. The Master is there against the loudness only.
                if (t.id == "amp_master") { CHECK (t.amount < 0 && t.amount >= -0.05f && (&all == &map[0] || &all == &map[2])); continue; }
                const float own = k >= 0 ? pedalParams()[static_cast<std::size_t> (k)].def : 0.5f;
                CHECK (std::clamp (own + std::abs (t.amount), 0.0f, 1.0f) - std::clamp (own - std::abs (t.amount), 0.0f, 1.0f) >= 0.25f);
            }
        return map;
    };
    for (int i = 0; i < 1000; ++i) check (anyBoard (rng));

    const auto moves = [&] (std::string_view pedal, std::size_t q)
    {
        const auto map = check (board (std::string (pedal) + ".2 |"));
        return std::any_of (map[q].begin(), map[q].end(), [&] (const auto& t) { return t.id.starts_with ("ped_" + std::string (pedal) + "_2_"); });
    };
    for (const auto* p : { "pakkanen", "ahjo", "halla" }) CHECK (moves (p, 0) && moves (p, 1) && moves (p, 2) && ! moves (p, 3) && ! moves (p, 4));
    for (const auto* p : { "tuisku", "revontuli", "avanto" }) CHECK (moves (p, 3) && ! moves (p, 0));
    for (const auto* p : { "kaiku", "usva", "kaamos", "jarvenjaa" }) CHECK (moves (p, 4) && ! moves (p, 3));
    // With more pedals than there is room for, each still gets its first one.
    const auto wide = check (board ("| kaiku.1 kaiku.2 usva.1 usva.2 kaamos.1 jarvenjaa.1"));
    CHECK (wide[4].size() == kMostTargets && wide[4][5].id == "ped_jarvenjaa_1_blend");
    std::cout << "    " << quickText (check (board ("pakkanen.1 | tuisku.1 kaiku.1 usva.1"))) << "\n";
}

TEST ("engine", "quick knobs: Drive and Bite change the character of every ready board and hardly its loudness")
{
    // tools/boards/check.py holds them to 5 and 4 LU on recorded guitar. Here four chords are made of sines whose highs lie as a guitar's do,
    // which guitar() doesn't try, so there is some room.
    Buffer x (76800);
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        static constexpr std::array roots { 82.41, 146.83, 110.0, 196.0 };
        const double t = static_cast<double> (i % 19200) / 48000, root = roots[i / 19200];
        double y = 0;
        for (const double q : { 1.0, 1.4983, 2.0, 2.5198 })
            for (int h = 1; h <= 14; ++h) y += std::sin (2 * 3.14159265358979 * h * root * q * t + h * h) / (h * h) * std::exp (-t * 3 * (1 + 0.35 * h));
        x[i] = static_cast<float> (y * std::min (1.0, t / 0.001));
    }
    const double by = std::pow (10, (-18 - rmsDb (x)) / 20);
    for (auto& v : x) v *= static_cast<float> (by);
    std::array<std::pair<double, std::string>, 2> worst;
    int boards = 0;
    for (const auto& file : std::filesystem::directory_iterator (std::filesystem::path (POLJIN_CONTENT) / "boards"))
    {
        if (file.path().extension() != ".board") continue;
        std::ifstream in (file.path(), std::ios::binary);
        std::string why;
        const auto b = parseBoardFile (std::string (std::istreambuf_iterator<char> (in), {}), why);
        CHECK (b.has_value());
        if (! b) continue;
        ++boards;
        const auto loud = [&] (ParamId quick, float end)
        {
            Engine e;
            e.setBoard (b->order, b->quick);
            const auto wanted = [&] (std::string_view which, float def) { for (const auto& [name, v] : b->values) if (name == which) return v; return def; };
            for (const auto& p : paramTable()) if (! keptByBoards (p.id)) e.setParam (p.param, wanted (p.id, p.def));
            for (std::size_t k = 0; k < pedalParams().size(); ++k) e.setPedalParam (static_cast<int> (k), wanted (pedalParams()[k].id, pedalParams()[k].def));
            e.setParam (quick, end);
            e.prepare (48000, 256);
            const auto y = play (e, x);
            const std::vector<tkt::measure::Signal> both { y.l, y.r };
            return tkt::measure::loudness (both, 48000).value_or (-99);
        };
        const double rest = loud (ParamId::QuickDrive, 0.5f);
        for (std::size_t q = 0; q < worst.size(); ++q)
        {
            const auto id = q == 0 ? ParamId::QuickDrive : ParamId::QuickBite;
            const double a = loud (id, 0), c = loud (id, 1), range = std::max ({ a, c, rest }) - std::min ({ a, c, rest });
            if (range > worst[q].first) worst[q] = { range, file.path().stem().string() };
        }
    }
    std::cout << "    " << boards << " boards, from end to end at most: Drive " << worst[0].first << " LU (" << worst[0].second << "), Bite " << worst[1].first << " LU (" << worst[1].second << ")\n";
    CHECK (boards > 100);
    CHECK (worst[0].first < 7);
    CHECK (worst[1].first < 6);
}

TEST ("engine", "quick knobs: at rest they change nothing, and else they are as if the knobs were turned by hand, to the last bit")
{
    const auto x = guitar (6);
    const auto map = quickMap ("drive: ped_pakkanen_1_drive +0.375, amp_gain +0.25; body: amp_bass +0.5, ped_pakkanen_1_tight -0.25; bite: amp_treble -0.5, ped_pakkanen_1_drive -0.125;"
                               "motion: ped_revontuli_1_blend +1, cab_position +0.375; space: ped_kaiku_1_blend +0.5, ped_kaiku_1_repeats +0.25, ped_usva_1_blend -0.5");
    const std::string ids[] { "ped_pakkanen_1_drive", "amp_gain", "amp_bass", "ped_pakkanen_1_tight", "amp_treble", "ped_revontuli_1_blend", "cab_position", "ped_kaiku_1_blend", "ped_kaiku_1_repeats", "ped_usva_1_blend" };
    const auto put = [] (Engine& e, std::string_view id, float v)
    {
        if (const int k = findPedalParam (id); k >= 0) { e.setPedalParam (k, v); return; }
        for (const auto& p : paramTable()) if (p.id == id) e.setParam (p.param, v);
    };
    // Eighths and the like, so that the sums here and there are the same number.
    const auto grid = [] (tkt::Rng& rng) { return std::floor (rng.uniform() * 9) / 8; };
    enum class How { Rest, NoMap, Quick, Hand };
    const auto render = [&] (How how, int block)
    {
        Engine e;
        e.setBoard (board ("pakkanen.1 | revontuli.1 kaiku.1 usva.1"));
        e.setQuick (how == How::NoMap || how == How::Hand ? QuickMap {} : map);
        e.prepare (48000, 512);
        Stereo out { x, x };
        tkt::Rng rng (11);
        std::array<float, 5> quick { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
        std::array<float, std::size (ids)> own;
        for (std::size_t i = 0; i < own.size(); ++i) own[i] = 0.5f;
        for (std::size_t at = 0; at < x.size(); at += static_cast<std::size_t> (block))
        {
            if (at % 2048 == 0)
            {
                // Both are automated: a knob, a quick knob, or the two at once.
                const auto i = static_cast<std::size_t> (rng.uniform() * static_cast<float> (own.size()));
                const auto q = static_cast<std::size_t> (rng.uniform() * 5);
                own[i] = grid (rng);
                const float turned = grid (rng);
                if (how == How::Quick || how == How::Hand) quick[q] = turned;
                for (std::size_t k = 0; k < own.size(); ++k) put (e, ids[k], how == How::Hand ? byHand (own[k], map, ids[k], quick) : own[k]);
                if (how != How::Hand) for (std::size_t k = 0; k < 5; ++k) e.setParam (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + static_cast<int> (k)), quick[k]);
            }
            if (at == 2 * 48128) e.setBoard (board ("pakkanen.1 | kaiku.1 revontuli.1 usva.1"));
            const auto n = std::min (x.size() - at, static_cast<std::size_t> (block));
            e.process (out.l.data() + at, out.r.data() + at, static_cast<int> (n), { 120, static_cast<double> (at) / 24000, true });
        }
        return out;
    };
    const auto rest = render (How::Rest, 256), none = render (How::NoMap, 256), quick = render (How::Quick, 256), hand = render (How::Hand, 256);
    CHECK (rest.l == none.l && rest.r == none.r);
    CHECK (quick.l == hand.l && quick.r == hand.r);
    CHECK (quick.l != none.l);
    for (const int block : { 16, 64, 512 })
    {
        const auto other = render (How::Quick, block);
        double most = 0;
        for (std::size_t i = 0; i < x.size(); ++i) most = std::max (most, static_cast<double> (std::abs (other.l[i] - quick.l[i])));
        CHECK_NEAR (std::to_string (block) + " samples: largest difference", most, 0, 1e-5);
    }
}

TEST ("engine", "quick knobs: what is not on the board or is off isn't moved, and pedals bring their part along")
{
    const auto x = guitar (3);
    const auto all = [] (Engine& e, float v) { for (int q = 0; q < kNumQuick; ++q) e.setParam (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + q), v); };
    CHECK (quickPlan (quickMap ("space: ped_usva_1_blend +0.5, ped_kaiku_1_blend +0.5, amp_gain +0.1"), board ("| kaiku.1")).targets.size() == 2);
    {
        // Switched off, a pedal is a wire, whatever the quick knobs do
        Engine a, b;
        for (auto* e : { &a, &b })
        {
            e->setBoard (board ("ahjo.1 | usva.1"));
            e->setQuick (quickMap ("drive: ped_ahjo_1_gain +0.5; space: ped_usva_1_blend +0.5"));
            for (const auto* id : { "ped_ahjo_1_on", "ped_usva_1_on" }) e->setPedalParam (findPedalParam (id), 0);
            e->prepare (48000, 256);
        }
        all (b, 1);
        const auto one = play (a, x), two = play (b, x);
        CHECK (one.l == two.l && one.r == two.r);
    }
    {
        // A pedal that comes later is moved from its first sample on, by the usual map and by one of the project's own.
        for (const bool own : { false, true })
        {
            Engine quick, hand;
            const auto after = board ("| usva.1");
            const auto map = own ? quickMap ("space: ped_usva_1_blend +0.25") : usualQuick (after);
            for (auto* e : { &quick, &hand }) { e->setParam (ParamId::AmpOn, 0); e->setParam (ParamId::CabOn, 0); e->prepare (48000, 256); }
            quick.setQuick (own ? std::optional (map) : std::nullopt);
            hand.setQuick (QuickMap {});
            quick.setParam (ParamId::QuickSpace, 1);
            for (const auto* id : { "ped_usva_1_blend", "ped_usva_1_decay" })
            {
                const int k = findPedalParam (id);
                hand.setPedalParam (k, byHand (pedalParams()[static_cast<std::size_t> (k)].def, map, id, { 0.5f, 0.5f, 0.5f, 0.5f, 1.0f }));
            }
            play (quick, x);
            play (hand, x);
            quick.setBoard (after);
            hand.setBoard (after);
            auto one = play (quick, x), two = play (hand, x);
            // The new reverb glides to its place before it is heard, so not to the last bit
            for (std::size_t i = 0; i < x.size(); ++i) one.l[i] -= two.l[i];
            CHECK_NEAR (own ? "own map: difference, dB" : "usual map: difference, dB", rmsDb (one.l) - rmsDb (two.l), -200, 140);
        }
    }
}

TEST ("engine", "a pedal that leaves the board goes as it was, whatever its knobs do meanwhile")
{
    // A ready board resets the pedals of the board before while they are still heard.
    const auto x = guitar (6);
    const auto render = [&] (bool turned)
    {
        Engine e;
        e.setBoard (board ("halla.1 ahjo.1 | kaiku.1 napa.1 usva.1"));
        e.setPedalParam (findPedalParam ("ped_ahjo_1_on"), 0);
        e.setPedalParam (findPedalParam ("ped_kaiku_1_repeats"), 0.8f);
        e.setPedalParam (findPedalParam ("ped_halla_1_level"), 0.2f);
        e.setQuick (quickMap ("space: ped_kaiku_1_blend +0.4"));
        e.setParam (ParamId::QuickSpace, 1);
        e.prepare (48000, 64);
        Stereo out { x, x };
        for (std::size_t at = 0; at < x.size(); at += 64)
        {
            if (at == 96000) e.setBoard (board ("| napa.1"));
            if (at == 96000 + 1280 && turned)
            {
                e.setPedalParam (findPedalParam ("ped_ahjo_1_on"), 1);
                e.setPedalParam (findPedalParam ("ped_kaiku_1_repeats"), 0.35f);
                e.setPedalParam (findPedalParam ("ped_kaiku_1_voice"), 1);
                e.setPedalParam (findPedalParam ("ped_halla_1_level"), 1.0f);
                e.setParam (ParamId::QuickSpace, 0.5f);
            }
            if (at == 144000) e.setBoard (board ("napa.1 | isku.1")); // and its echoes ring on through another change
            e.process (out.l.data() + at, out.r.data() + at, static_cast<int> (std::min<std::size_t> (64, x.size() - at)), { 120, static_cast<double> (at) / 24000, true });
        }
        return out;
    };
    const auto a = render (false), b = render (true);
    CHECK (a.l == b.l && a.r == b.r);
}

TEST ("engine", "quick maps from another thread while it plays")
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
                e.setParam (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + static_cast<int> (rng.uniform() * 5)), rng.uniform());
                e.process (l.data(), r.data(), 256, {});
                allocations += counter.count();
            }
            for (const float v : l) wild += ! (std::abs (v) < 1000);
            if (++blocks % 32 == 0) std::this_thread::yield();
        }
    });
    tkt::Rng rng (3);
    for (int i = 0; i < 600; ++i)
    {
        const auto b = anyBoard (rng);
        if (i % 3 != 0) e.setBoard (b);
        e.setQuick (i % 2 == 0 ? std::optional (usualQuick (anyBoard (rng))) : i % 5 == 0 ? std::optional (QuickMap {}) : std::nullopt);
        if (i % 5 == 0) e.collect();
        if (i % 9 == 0) std::this_thread::sleep_for (std::chrono::milliseconds (i % 7));
    }
    stop = true;
    audio.join();
    CHECK_NEAR ("allocations and frees on the audio thread", allocations, 0, 0);
    CHECK_NEAR ("samples out of all bounds", wild, 0, 0);
}

TEST ("engine", "quick knobs: how much the usual map does at both ends (prints)")
{
    const auto x = guitar (8);
    for (const auto& info : pedalTable())
        for (int m = 0; m < std::max (1, info.numMenus > 0 ? info.menus[0].count : 1); ++m)
        {
            const auto stand = board (std::string (info.id) + ".1 |");
            const auto map = usualQuick (stand);
            for (std::size_t q = 0; q < map.size(); ++q)
            {
                if (std::none_of (map[q].begin(), map[q].end(), [] (const auto& t) { return t.id.starts_with ("ped_"); })) continue;
                std::array<Stereo, 3> out;
                for (std::size_t end = 0; end < 3; ++end)
                {
                    Engine e;
                    e.setParam (ParamId::AmpOn, 0);
                    e.setParam (ParamId::CabOn, 0);
                    e.setBoard (stand);
                    if (m > 0) e.setPedalParam (findPedalParam ("ped_" + std::string (info.id) + "_1_mode"), static_cast<float> (m));
                    e.setParam (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + static_cast<int> (q)), static_cast<float> (end) / 2);
                    e.prepare (48000, 256);
                    out[end] = play (e, x);
                }
                const double level = rmsDb (out[1].l);
                double apart = 0;
                for (std::size_t i = 0; i < x.size(); ++i) apart += std::pow (static_cast<double> (out[2].l[i] - out[0].l[i]), 2);
                const double low = rmsDb (out[0].l) - level, high = rmsDb (out[2].l) - level;
                std::cout << "    " << info.name << " " << (info.numMenus > 0 ? info.menus[0].places[static_cast<std::size_t> (m)] : "") << ", " << paramInfo (static_cast<ParamId> (static_cast<int> (ParamId::QuickDrive) + static_cast<int> (q))).name
                          << ": level " << low << " and " << high << " dB, the ends differ by " << 10 * std::log10 (apart / static_cast<double> (x.size()) + 1e-20) - level << " dB\n";
                CHECK (std::abs (low) < 9 && std::abs (high) < 9);
            }
        }
}
