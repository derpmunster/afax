#include "AllocationCounter.h"
#include "Test.h"
#include "Tools.h"
#include "engine/BoardFile.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <atomic>
#include <thread>

using namespace poljin;
using namespace testtools;
namespace measure = tkt::measure;

/** Engine::load(): a whole other board comes in place of the one that plays. */

namespace {

constexpr double kRate = 48000;
constexpr int kHop = 480, kWindow = 5;    // 10 and 50 ms

std::vector<BoardFile> readyBoards()
{
    std::vector<std::filesystem::path> paths;
    for (const auto& f : std::filesystem::directory_iterator (std::filesystem::path (POLJIN_CONTENT) / "boards"))
        if (f.path().extension() == kBoardFileEnd) paths.push_back (f.path());
    std::sort (paths.begin(), paths.end());
    std::vector<BoardFile> out;
    for (const auto& p : paths)
    {
        std::ifstream in (p, std::ios::binary);
        std::string why;
        if (auto b = parseBoardFile (std::string (std::istreambuf_iterator<char> (in), {}), why)) out.push_back (std::move (*b));
        else { ++failures(); std::cout << "    " << p << ": " << why << "\n"; }
    }
    return out;
}

void load (Engine& e, const BoardFile& b) { e.load (b.order, b.quick, settingsOf (b)); }

/** At -18 dBFS rms, as the input step sets it. */
Buffer played (double seconds)
{
    auto x = guitar (seconds);
    const auto by = static_cast<float> (std::pow (10.0, (-18 - rmsDb (x)) / 20));
    for (auto& v : x) v *= by;
    return x;
}

/** The power of each 10 ms. */
std::vector<double> powers (const Stereo& s)
{
    std::vector<double> out (s.l.size() / kHop, 0.0);
    for (std::size_t i = 0; i < out.size() * kHop; ++i)
        out[i / kHop] += (static_cast<double> (s.l[i]) * static_cast<double> (s.l[i]) + static_cast<double> (s.r[i]) * static_cast<double> (s.r[i])) / kHop;
    return out;
}

double window (const std::vector<double>& p, std::size_t at)
{
    double sum = 1e-12;
    for (std::size_t i = at; i < std::min (p.size(), at + kWindow); ++i) sum += p[i] / kWindow;
    return sum;
}

double db (double power) { return 10 * std::log10 (power); }

struct Verdict { double over = -99, overAt = 0; int hole = 0; int clicks = 0; };

/** Around the change, against both boards as they are when nothing changes. `later` is the new board when it began a second before the change:
    what wobbles then stands where it stands in a loaded one. Within 80 ms either way, because an echo doesn't. */
Verdict judge (const Stereo& heard, const Stereo& before, const Stereo& after, const Stereo& later, double changedAt)
{
    const auto p = powers (heard), a = powers (before), b = powers (after), c = powers (later);
    const auto from = static_cast<std::size_t> (changedAt * 100), to = std::min (p.size() - kWindow, from + 100);
    Verdict v;
    int low = 0;
    for (auto i = from; i < to; ++i)
    {
        double most = 0, least = 1e9;
        for (auto j = i - 8; j <= std::min (i + 8, p.size() - kWindow); ++j)
        {
            most = std::max ({ most, window (a, j), window (b, j), window (c, j) });
            least = std::min ({ least, window (a, j), window (b, j), window (c, j) });
        }
        if (const double over = db (window (p, i) / most); most > 1e-6 && over > v.over) { v.over = over; v.overAt = static_cast<double> (i) / 100 - changedAt; }
        low = p[i] < 0.25 * least && least > 1e-6 ? low + 1 : 0;
        v.hole = std::max (v.hole, 10 * low);
    }
    const auto part = [&] (const Stereo& s) { return Buffer (s.l.begin() + static_cast<std::ptrdiff_t> ((changedAt - 0.05) * kRate), s.l.begin() + static_cast<std::ptrdiff_t> ((changedAt + 0.4) * kRate)); };
    v.clicks = static_cast<int> (measure::clicks (part (heard), kRate).size()) - static_cast<int> (std::max (measure::clicks (part (before), kRate).size(), measure::clicks (part (after), kRate).size()));
    return v;
}

} // namespace

TEST ("load", "from any ready board to any other: never louder than the louder of the two, no hole, no click")
{
    const auto boards = readyBoards();
    const auto in = played (3.0);
    std::map<std::size_t, Stereo> alone;
    const auto aloneOf = [&] (std::size_t i) -> const Stereo&
    {
        if (const auto at = alone.find (i); at != alone.end()) return at->second;
        Engine e;
        load (e, boards[i]);
        e.prepare (kRate, 256);
        return alone[i] = play (e, in);
    };
    const char* all = std::getenv ("POLJIN_LOADS"); // so many pairs instead of a few
    const int pairs = all != nullptr ? std::atoi (all) : 40;
    tkt::Rng rng (11);
    double worst = -99;
    int holes = 0, clicks = 0, loud = 0;
    for (int k = 0; k < pairs; ++k)
    {
        const auto pick = [&] { return static_cast<std::size_t> (rng.next() % boards.size()); };
        const auto a = pick(), b = pick();
        if (a == b) continue;
        const int at = 256 * (190 + static_cast<int> (rng.next() % 150)); // 1 to 1.8 s
        Engine e;
        load (e, boards[a]);
        e.prepare (kRate, 256);
        Stereo out { in, in };
        for (int i = 0; i < static_cast<int> (in.size()); i += 256)
        {
            if (i == at) load (e, boards[b]);
            const auto n = std::min (256, static_cast<int> (in.size()) - i);
            e.process (out.l.data() + i, out.r.data() + i, n, { 120, i * 120 / (60 * kRate), true });
        }
        Engine late;
        load (late, boards[b]);
        late.prepare (kRate, 256);
        Stereo later { in, in };
        const int begin = at - static_cast<int> (Engine::kRehearsal * kRate);
        std::fill_n (later.l.begin(), begin, 0.0f);
        std::fill_n (later.r.begin(), begin, 0.0f);
        for (int i = begin; i < static_cast<int> (in.size()); i += 256)
            late.process (later.l.data() + i, later.r.data() + i, std::min (256, static_cast<int> (in.size()) - i), { 120, i * 120 / (60 * kRate), true });
        const auto v = judge (out, aloneOf (a), aloneOf (b), later, at / kRate);
        worst = std::max (worst, v.over);
        loud += v.over > 1.5;
        holes += v.hole > 50;
        clicks += std::max (0, v.clicks);
        if (v.over > 1.5 || v.hole > 50 || v.clicks > 0)
        {
            if (std::getenv ("POLJIN_CURVES") != nullptr)
            {
                const auto x = powers (out), y = powers (aloneOf (a)), z = powers (aloneOf (b)), w = powers (later);
                for (std::size_t i = static_cast<std::size_t> (at / 480 - 3); i < static_cast<std::size_t> (at / 480 + 60); i += 3)
                    std::cout << "      " << static_cast<double> (i) / 100 - at / kRate << "  heard " << db (window (x, i)) << "  before " << db (window (y, i)) << "  after " << db (window (z, i)) << "  later " << db (window (w, i)) << "\n";
            }
            std::cout << "    " << boards[a].name << " to " << boards[b].name << " at " << at / kRate << " s: " << v.over << " dB over after " << v.overAt << " s, hole of " << v.hole << " ms, " << v.clicks << " clicks\n";
        }
    }
    std::cout << "    " << pairs << " changes, " << loud << " too loud, " << holes << " holes, " << clicks << " clicks\n";
    CHECK (worst > -90);
    CHECK_NEAR ("the loudest moment over the louder board, dB", std::max (0.0, worst), 0, 1.5);
    CHECK_NEAR ("holes", holes, 0, 0);
    CHECK_NEAR ("clicks", clicks, 0, 0);
}

TEST ("load", "echoes of the board before ring on, and a board loaded into silence is that board")
{
    std::string why;
    auto echo = *parseBoardFile ("poljin board 1\nname = a\ncategory = Clean\nboard = | kaiku.1\ncab_on = 0\namp_on = 0\nped_kaiku_1_mode = 1\nped_kaiku_1_time = 0.4\nped_kaiku_1_repeats = 0.5\nped_kaiku_1_blend = 0.6\n", why);
    auto dry = *parseBoardFile ("poljin board 1\nname = b\ncategory = Clean\nboard = |\ncab_on = 0\namp_on = 0\noutput_gain = -6\n", why);
    Buffer in (96000, 0.0f);
    for (std::size_t i = 0; i < 4800; ++i) in[i] = 0.2f * std::sin (0.05f * static_cast<float> (i)) * std::min (1.0f, static_cast<float> (4800 - i) / 480.0f);
    Engine changed, stays;
    for (auto* e : { &changed, &stays }) { load (*e, echo); e->prepare (kRate, 64); }
    Stereo a { in, in }, b { in, in };
    for (int i = 0; i < 96000; i += 64)
    {
        if (i == 6400) load (changed, dry);
        changed.process (a.l.data() + i, a.r.data() + i, 64, {});
        stays.process (b.l.data() + i, b.r.data() + i, 64, {});
    }
    CHECK (changed.ringing() == 1 && ! changed.isChanging());
    double most = 0, apart = 0;
    for (std::size_t i = 16000; i < a.l.size(); ++i)
    {
        most = std::max (most, std::abs (static_cast<double> (b.l[i])));
        apart = std::max (apart, std::abs (static_cast<double> (a.l[i]) - static_cast<double> (b.l[i])));
    }
    CHECK (most > 0.02);
    CHECK_NEAR ("the echoes, against those of a board that stayed", apart / most, 0, 0.02);

    // Nothing was played yet: the loaded board is the same as one that was there from the start, to the last bit.
    Engine first, second;
    load (first, readyBoards().front());
    first.prepare (kRate, 256);
    load (second, echo);
    second.prepare (kRate, 256);
    load (second, readyBoards().front());
    second.reset();
    const auto x = played (0.6);
    const auto p = play (first, x), q = play (second, x);
    CHECK (p.l == q.l && p.r == q.r);
}

TEST ("load", "many boards in a hurry: no allocation while it plays, never endless, and the last one stays")
{
    const auto boards = readyBoards();
    const auto in = played (12);
    for (const int block : { 32, 480 })
    {
        Engine e;
        e.prepare (kRate, block);
        tkt::Rng rng (5);
        Stereo out { in, in };
        int allocated = 0;
        double slowest = 0, longestLoad = 0;
        std::size_t last = 0;
        int most = 0, next = 9600, loads = 0;
        for (int i = 0; i + block <= static_cast<int> (in.size()); i += block)
        {
            if (i >= next && i < 9 * 48000)
            {
                // Sometimes the next one comes before the change is over, and sometimes before it has begun
                last = rng.next() % boards.size();
                const auto start = std::chrono::steady_clock::now();
                load (e, boards[last]);
                longestLoad = std::max (longestLoad, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count());
                next = i + static_cast<int> (rng.next() % 24000);
                ++loads;
            }
            if (rng.next() % 50 == 0) e.collect();
            const AllocationCounter counter;
            const auto start = std::chrono::steady_clock::now();
            e.process (out.l.data() + i, out.r.data() + i, block, { 120, i / 24000.0, true });
            allocated += counter.count();
            slowest = std::max (slowest, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count());
            most = std::max (most, e.ringing());
        }
        CHECK (allocated == 0);
        CHECK (std::all_of (out.l.begin(), out.l.end(), [] (float v) { return std::isfinite (v) && std::abs (v) < 4; }));
        CHECK (e.board() == tidy (boards[last].order) && ! e.isChanging());
        std::cout << "    " << loads << " loads in blocks of " << block << ": at most " << most << " boards ringing, loading took at most " << longestLoad
                  << " ms, the slowest block " << slowest << " ms of " << 1000 * block / kRate << "\n";
    }
}

TEST ("load", "the size of the blocks makes no difference, and knobs turned after a load belong to the new board")
{
    const auto boards = readyBoards();
    const auto in = played (2.4);
    const auto run = [&] (int block)
    {
        Engine e;
        load (e, boards[3]);
        e.prepare (kRate, 4800);
        Stereo out { in, in };
        for (int i = 0; i < static_cast<int> (in.size()); i += block)
        {
            if (i == 48000) { load (e, boards[40]); e.arrive(); e.setParam (ParamId::Output, -12); }
            if (i == 52800) e.setParam (ParamId::AmpTreble, 0.8f);
            e.process (out.l.data() + i, out.r.data() + i, block, { 120, i / 24000.0, true });
        }
        return out;
    };
    const auto a = run (4800), b = run (32), c = run (600);
    CHECK (a.l == b.l && a.l == c.l && a.r == b.r);
}

static tkt::Impulse cabinetOf (std::uint64_t seed)
{
    tkt::Impulse i;
    i.rate = 48000;
    tkt::Rng rng (seed);
    for (int k = 0; k < 2400; ++k) i.l.push_back (0.2f * rng.bipolar() * std::exp (-static_cast<float> (k) / 200.0f));
    i.r = i.l;
    return i;
}

TEST ("load", "the parts of a board come in one after the other, at the same moments in blocks of any size, also with a cabinet of the user's")
{
    const auto boards = readyBoards();
    const auto in = played (2.4);
    const auto run = [&] (int block)
    {
        Engine e;
        load (e, boards[7]);
        e.prepare (96000, 4800);
        Stereo out { in, in };
        for (int i = 0; i < static_cast<int> (in.size()); i += block)
        {
            if (i == 48000)
            {
                e.setOwnCabinet (cabinetOf (1));
                auto s = settingsOf (boards[22]);
                s.params[static_cast<std::size_t> (ParamId::CabModel)] = static_cast<float> (kNumCabinets - 1);
                e.load (boards[22].order, boards[22].quick, s);
            }
            e.process (out.l.data() + i, out.r.data() + i, std::min (block, static_cast<int> (in.size()) - i), { 120, i / 48000.0, true });
        }
        return out;
    };
    const auto a = run (4800), b = run (32), c = run (100);
    CHECK (a.l == b.l && a.l == c.l && a.r == b.r && a.r == c.r);
    CHECK (rmsDb (Buffer (a.l.begin() + 80000, a.l.end())) > -60);
}

TEST ("load", "a reset in the middle of a load leaves nothing behind: what the user loads later still arrives")
{
    const auto in = played (0.8);
    const auto withOwn = []
    {
        Settings s;
        s.params[static_cast<std::size_t> (ParamId::CabModel)] = static_cast<float> (kNumCabinets - 1);
        return s;
    };
    for (const int blocks : { 1, 5, 60 }) // while the parts come in, and after
    {
        Engine e, fresh;
        e.load (board ("routa.1 pakkanen.1 | kaiku.1"), std::nullopt, withOwn());
        e.setOwnCabinet (cabinetOf (1));
        e.prepare (kRate, 64);
        play (e, Buffer (in.begin(), in.begin() + 9600), 64);
        e.load (board ("paine.1 | usva.1"), std::nullopt, withOwn());
        play (e, Buffer (in.begin(), in.begin() + 64 * blocks), 64);
        e.reset();
        for (const int seed : { 2, 3 })
        {
            e.setOwnCabinet (cabinetOf (static_cast<std::uint64_t> (seed)));
            play (e, Buffer (in.begin(), in.begin() + 9600), 64);
        }
        e.reset();
        fresh.load (board ("paine.1 | usva.1"), std::nullopt, withOwn());
        fresh.setOwnCabinet (cabinetOf (3));
        fresh.prepare (kRate, 64);
        const auto a = play (e, in, 64), b = play (fresh, in, 64);
        CHECK (a.l == b.l && a.r == b.r);
    }
}

TEST ("load", "from another thread while it plays")
{
    const auto boards = readyBoards();
    Engine e;
    e.prepare (kRate, 256);
    std::atomic<bool> stop { false };
    std::atomic<int> allocations { 0 }, wild { 0 };
    std::thread audio ([&]
    {
        const auto in = played (3.6);
        Buffer l (256), r (256);
        for (std::size_t at = 0; ! stop; at = (at + 256) % (in.size() - 256))
        {
            std::copy_n (in.begin() + static_cast<std::ptrdiff_t> (at), 256, l.begin());
            r = l;
            {
                const AllocationCounter counter;
                e.arrive();
                e.setParam (ParamId::AmpBass, 0.3f + static_cast<float> (at % 7) * 0.05f);
                e.process (l.data(), r.data(), 256, {});
                allocations += counter.count();
            }
            for (const float v : l) wild += ! (std::abs (v) < 1000);
            std::this_thread::yield();
        }
    });
    tkt::Rng rng (4);
    for (int i = 0; i < 60; ++i)
    {
        const auto& b = boards[rng.next() % boards.size()];
        load (e, b);
        if (i % 3 == 0) e.setBoard (boards[rng.next() % boards.size()].order);
        if (i % 4 == 0) e.collect();
        std::this_thread::sleep_for (std::chrono::milliseconds (i % 5 * 30));
    }
    stop = true;
    audio.join();
    CHECK_NEAR ("allocations and frees on the audio thread", allocations, 0, 0);
    CHECK_NEAR ("samples out of all bounds", wild, 0, 0);
}
