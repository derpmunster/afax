// Takatalvi's tests/board_tests.cpp at 38f3e2b, for Poljin's copy of its board.
#include "AllocationCounter.h"
#include "Test.h"
#include "TestPedals.h"
#include "engine/Board.h"
#include "engine/BoardFile.h"
#include "engine/BoardText.h"
#include "engine/Engine.h"
#include "measure/Measure.h"
#include <tkt/Rng.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <set>

using namespace poljin;
namespace measure = tkt::measure;
using tkt::Rng;
namespace {
constexpr int kRate = 48000;

BoardOrder order (std::string_view text)
{
    std::string why;
    const auto b = parseBoard (text, why);
    if (! b) throw std::runtime_error (why);
    return *b;
}

/** A buzzing tone of 100 Hz with an even level: every 10 ms of it are alike, and it has no strokes that a
    click could hide behind or be taken for. */
std::vector<float> buzz (double seconds, int harmonics = 12)
{
    std::vector<float> x (static_cast<std::size_t> (seconds * kRate));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        double v = 0;
        for (int k = 1; k <= harmonics; ++k) v += std::sin (2 * std::numbers::pi * 100 * k * static_cast<double> (i) / kRate + 0.7 * k * k) / k;
        x[i] = static_cast<float> (0.12 * v * std::min (1.0, static_cast<double> (i) / 4800)); // no hard start, which a delay would repeat
    }
    return x;
}

struct Change { std::size_t at; BoardOrder order; };

/** One take through a board of its own. */
std::vector<float> through (const std::vector<float>& x, std::string_view first, const std::vector<Change>& changes = {}, int block = 64, Board::Times times = {})
{
    const PedalValues values;
    Board board (1, values);
    board.setFactory (testpedal::make);
    board.setTimes (times);
    board.setOrder (order (first));
    board.prepare (kRate, 2048);
    auto l = x, r = x;
    auto change = changes.begin();
    for (std::size_t at = 0; at < x.size();)
    {
        for (; change != changes.end() && change->at <= at; ++change) board.setOrder (change->order);
        const auto n = static_cast<std::size_t> (board.longestRun (static_cast<int> (std::min (x.size(), (at / static_cast<std::size_t> (block) + 1) * static_cast<std::size_t> (block)) - at)));
        Context c;
        c.clean = x.data() + at;
        board.begin();
        board.before (0, l.data() + at, r.data() + at, static_cast<int> (n), c);
        board.after (l.data() + at, r.data() + at, static_cast<int> (n), c);
        board.end (static_cast<int> (n));
        at += n;
    }
    CHECK (l == r);
    return l;
}

double level (const std::vector<float>& x, std::size_t at, std::size_t n) { return measure::rmsDb (measure::Signal (x).subspan (at, n)); }
double difference (const std::vector<float>& a, const std::vector<float>& b, std::size_t from, std::size_t to)
{
    std::vector<float> d;
    for (auto i = from; i < to; ++i) d.push_back (a[i] - b[i]);
    return measure::rmsDb (d) - level (b, from, to - from);
}

BoardOrder randomOrder (Rng& rng, const std::vector<PedalType>& types, int most = kMaxOnBoard)
{
    std::vector<PedalId> shelf;
    for (const auto t : types) for (int copy : { 1, 2 }) shelf.push_back ({ t, copy });
    BoardOrder b;
    const int count = static_cast<int> (rng.uniform() * static_cast<float> (std::min (most, static_cast<int> (shelf.size())) + 1));
    for (int i = 0; i < count; ++i)
    {
        const auto k = static_cast<std::size_t> (rng.uniform() * static_cast<float> (shelf.size()));
        b.pedals[static_cast<std::size_t> (b.count++)] = shelf[k];
        shelf.erase (shelf.begin() + static_cast<std::ptrdiff_t> (k));
    }
    b.beforeAmp = static_cast<int> (rng.uniform() * static_cast<float> (count + 1));
    return b;
}

const std::vector<PedalType> dry { PedalType::Routa, PedalType::Paine, PedalType::Pakkanen, PedalType::Avanto, PedalType::Napa, PedalType::Isku };
const std::vector<PedalType> hard { PedalType::Routa, PedalType::Paine, PedalType::Pakkanen, PedalType::Avanto, PedalType::Napa, PedalType::Kaiku, PedalType::Usva, PedalType::Isku };
}

TEST ("board", "the text of a board: there and back, and what is wrong with a bad one")
{
    Rng rng (1);
    std::vector<PedalType> all;
    for (const auto& p : pedalTable()) all.push_back (p.type);
    std::string why;
    for (int i = 0; i < 1000; ++i)
    {
        const auto b = randomOrder (rng, all);
        CHECK (isValid (b) && parseBoard (boardText (b), why) == b);
    }
    CHECK (boardText (order ("routa.1 pakkanen.1 | kaiku.1")) == "routa.1 pakkanen.1 | kaiku.1");
    CHECK (boardText (order ("kaiku.2|")) == "kaiku.2 |" && boardText (order ("|usva.1")) == "| usva.1");
    CHECK (boardText (order (" | ")).empty() && order ("") == BoardOrder {});
    for (const auto* bad : { "routa.1", "routa.1 | | kaiku.1", "routa | ", "routa.3 |", "routa.1 kaiku.1 | routa.1", "fuzz.1 |",
                             "routa.1 routa.2 paine.1 paine.2 isku.1 isku.2 ahjo.1 ahjo.2 halla.1 halla.2 railo.1 railo.2 kide.1 |" })
    {
        CHECK (! parseBoard (bad, why));
        std::cout << "    " << bad << ": " << why << "\n";
    }
    auto twice = order ("routa.1 kaiku.1 |");
    twice.pedals[1] = twice.pedals[0];
    CHECK (! isValid (twice));
    CHECK (boardText (without (order ("routa.1 kaiku.1 | usva.1"), { PedalType::Kaiku, 1 })) == "routa.1 | usva.1");
}

TEST ("board", "a reorder that makes no difference cannot be heard")
{
    const auto x = buzz (4);
    // A filter that remembers does not give the same for a sound that is faded in as for the sound with the
    // fade after it. So where a delay moves past one, 20 ms of the next repeat are a little different. Where one
    // delay moves past another, the untouched sound that goes through both is a little too much for as long.
    struct Case { const char *name, *from, *to; double most; };
    for (const auto& c : { Case { "two ringing filters change places", "avanto.1 napa.1 |", "napa.1 avanto.1 |", -70 },
                           Case { "a delay moves past a ringing filter", "kaiku.1 avanto.1 |", "avanto.1 kaiku.1 |", -38 },
                           Case { "and the other way", "avanto.1 kaiku.1 |", "kaiku.1 avanto.1 |", -38 },
                           Case { "two delays change places", "kaiku.1 usva.1 |", "usva.1 kaiku.1 |", -48 },
                           Case { "three delays turn round", "kaiku.1 usva.1 kaiku.2 |", "kaiku.2 usva.1 kaiku.1 |", -42 },
                           Case { "an open gate goes to the end", "routa.1 avanto.1 kaiku.1 |", "avanto.1 kaiku.1 routa.1 |", -70 } })
    {
        const auto steady = through (x, c.from), heard = through (x, c.from, { { 96000, order (c.to) } });
        CHECK_NEAR (std::string (c.name) + ", difference in dB", difference (heard, steady, 96000, x.size()), -200, 200 + c.most);
    }
}

TEST ("board", "pedals that remember have settled before they are heard")
{
    // The level never leaves the room between the old order and the new one by more than this. A newly added
    // compressor starts from nothing and is the hardest. A shorter time in advance would not do: the last line.
    const auto x = buzz (4);
    const auto outside = [&] (const char* from, const char* to, Board::Times times)
    {
        const std::size_t at = 96000;
        const auto a = through (x, from), b = through (x, to), heard = through (x, from, { { at, order (to) } }, 64, times);
        double worst = 0;
        for (std::size_t i = at - 960; i < at + 24000; i += 96)
        {
            const double l = level (heard, i, 480), p = level (a, i, 480), q = level (b, i, 480);
            worst = std::max ({ worst, l - std::max (p, q), std::min (p, q) - l });
        }
        for (const auto& c : measure::clicks (heard, kRate)) { ++failures(); std::cout << "    click at " << c.seconds << " s, " << c.stepDb << " dB\n"; }
        return worst;
    };
    CHECK_NEAR ("a compressor and a filter change places, dB outside", outside ("paine.1 avanto.1 |", "avanto.1 paine.1 |", {}), 0, 0.2);
    CHECK_NEAR ("a compressor and a drive", outside ("paine.1 pakkanen.1 |", "pakkanen.1 paine.1 |", {}), 0, 0.2);
    CHECK_NEAR ("a gate, a drive and a compressor", outside ("pakkanen.1 paine.1 |", "routa.1 paine.1 pakkanen.1 |", {}), 0, 0.5);
    CHECK_NEAR ("a compressor is added", outside ("avanto.1 |", "avanto.1 paine.1 |", {}), 0, 1);
    CHECK_NEAR ("everything is taken away", outside ("pakkanen.1 paine.1 avanto.1 |", "", {}), 0, 0.2);
    Board::Times hasty;
    hasty.warm = 0;
    CHECK (outside ("avanto.1 |", "avanto.1 paine.1 |", hasty) > 1);
}

TEST ("board", "echoes that ring do not break off, change or jump")
{
    // Sound for one second, and then only the echoes. The change comes while they ring.
    auto x = buzz (5);
    for (std::size_t i = 48000; i < x.size(); ++i) x[i] = i < 48480 ? x[i] * (1 - static_cast<float> (i - 48000) / 480) : 0;
    const std::size_t at = 60000;
    struct Case { const char *name, *from, *to; double most = -60; };
    for (const auto& c : { Case { "the delay is taken off the board", "avanto.1 kaiku.1 |", "avanto.1 |" },
                           Case { "it moves past a drive", "kaiku.1 pakkanen.1 |", "pakkanen.1 kaiku.1 |" },
                           Case { "both delays change places", "kaiku.1 usva.1 |", "usva.1 kaiku.1 |" },
                           Case { "the first of three goes, past a drive", "kaiku.1 pakkanen.1 usva.1 kaiku.2 |", "pakkanen.1 usva.1 kaiku.2 kaiku.1 |", -45 },
                           Case { "something is put before it", "kaiku.1 pakkanen.1 |", "paine.1 kaiku.1 pakkanen.1 |" } })
    {
        const auto steady = through (x, c.from), heard = through (x, c.from, { { at, order (c.to) } });
        CHECK_NEAR (std::string (c.name) + ", difference in the echoes in dB", difference (heard, steady, at, x.size()), -200, 200 + c.most);
    }

    // From before the amp to behind it: what rings goes through the amp as before, and then also through the
    // delay in its new place, as it would with two delays on the floor. It is never less than it was.
    {
        const auto steady = through (x, "kaiku.1 |"), heard = through (x, "kaiku.1 |", { { at, order ("| kaiku.1") } });
        double least = 99, most = -99;
        for (std::size_t from = at; from + 24000 <= x.size(); from += 24000)
        {
            const double by = level (heard, from, 24000) - level (steady, from, 24000);
            least = std::min (least, by);
            most = std::max (most, by);
        }
        CHECK_NEAR ("it goes behind the amp, the least level of the echoes against before, in dB", least, 0, 0.5);
        std::cout << "    and the most: " << most << " dB\n";
    }

    // There and back while the first echoes still ring, as someone does who tries things out.
    std::vector<Change> dither;
    for (std::size_t i = 0; i < 12; ++i) dither.push_back ({ at + 4800 * i, order (i % 2 == 0 ? "avanto.1 kaiku.1 |" : "kaiku.1 avanto.1 |") });
    const auto steady = through (x, "kaiku.1 avanto.1 |"), heard = through (x, "kaiku.1 avanto.1 |", dither);
    CHECK_NEAR ("a delay and a filter change places 12 times, difference in dB", difference (heard, steady, at, x.size()), -200, 170);
}

TEST ("board", "a frozen reverb keeps its sound when it is moved, and a ghost ends some day")
{
    PedalValues values;
    values.at (PedalId { PedalType::Usva, 1 }.index(), menuIndex (0)) = menuValue (1);
    struct Hold final : testpedal::Base<Hold> // hears for a second, and then says the last 10 ms for ever
    {
        void prepare (double, int) override {}
        void reset() noexcept override { at = 0; }
        void process (float* l, float* r, int n, const Context&) noexcept override
        {
            for (int i = 0; i < n; ++i, ++at)
            {
                auto& v = loop[at % loop.size()];
                if (at < 48000) v = l[i]; else r[i] = l[i] += v;
            }
        }
        std::array<float, 480> loop {};
        std::size_t at = 0;
    };
    Board board (1, values);
    board.setFactory ([] (PedalType t) -> std::unique_ptr<Processor> { return t == PedalType::Usva ? std::make_unique<Hold>() : testpedal::make (t); });
    board.setOrder (order ("usva.1 avanto.1 |"));
    board.prepare (kRate, 480);
    const auto x = buzz (1);
    std::vector<float> l (480), r (480), silence (480);
    const auto play = [&] (double seconds, bool sound)
    {
        for (int i = 0; i < static_cast<int> (seconds * 100); ++i)
        {
            for (std::size_t k = 0; k < 480; ++k) l[k] = r[k] = sound ? x[(static_cast<std::size_t> (i) * 480 + k) % x.size()] : 0;
            Context c;
            c.clean = silence.data();
            board.begin();
            board.before (0, l.data(), r.data(), 480, c);
            board.end (480);
        }
        return measure::rmsDb (l);
    };
    play (1.1, true);
    const double held = play (1, false);
    board.setOrder (order ("avanto.1 usva.1 |"));
    const double moved = play (30, false);
    std::cout << "    held " << held << " dBFS, half a minute after it was moved " << moved << " dBFS\n";
    CHECK (moved > held - 14); // the filter's 12 dB are now before it
    board.setOrder (order ("avanto.1 |"));
    CHECK (play (5, false) > moved - 1);
    CHECK (play (10, false) < -150);
}

TEST ("board", "a switch neither clicks nor cuts echoes off, and a pedal that is off is not there at all")
{
    const auto x = buzz (4);
    for (const auto* name : { "paine.1 |", "avanto.1 |", "pakkanen.1 |", "kaiku.1 |" })
    {
        PedalValues values;
        Board board (1, values);
        board.setFactory (testpedal::make);
        board.setOrder (order (name));
        board.prepare (kRate, 64);
        const int pedal = order (name).pedals[0].index();
        auto l = x, r = x;
        for (std::size_t at = 0; at < x.size(); at += 64)
        {
            const bool on = at / 9600 % 2 == 0 && at < 130000;
            if (values.isOn (pedal) != on)
            {
                values.on (pedal) = on;
                board.switched (pedal, on);
            }
            Context c;
            c.clean = x.data() + at;
            board.begin();
            board.before (0, l.data() + at, r.data() + at, 64, c);
            board.end (64);
        }
        const auto on = through (x, name);
        double worst = 0;
        for (std::size_t i = 9600; i + 480 < 130000; i += 96)
        {
            const double a = level (l, i, 480), p = level (on, i, 480), q = level (x, i, 480);
            if (name[0] != 'k') worst = std::max ({ worst, a - std::max (p, q), std::min (p, q) - a });
        }
        CHECK_NEAR (std::string (name) + " pressed every 200 ms, clicks", static_cast<double> (measure::clicks (l, kRate).size()), 0, 0);
        if (name[0] == 'k')
        {
            // What a delay would give that only ever hears the sound while it is on.
            auto in = x;
            float turn = 1;
            for (std::size_t i = 0; i < in.size(); ++i)
            {
                turn = std::clamp (turn + (i / 9600 % 2 == 0 && i < 129984 ? 1.0f : -1.0f) / 960, 0.0f, 1.0f);
                in[i] *= turn;
            }
            auto wet = in, right = in;
            testpedal::Echo echo;
            echo.prepare (kRate, 0);
            echo.process (wet.data(), right.data(), static_cast<int> (wet.size()), {});
            for (std::size_t i = 0; i < in.size(); ++i) wet[i] += x[i] - in[i];
            CHECK_NEAR ("    difference to the echoes of what it heard while it was on, in dB", difference (l, wet, 0, l.size()), -200, 120);
        }
        else
        {
            CHECK_NEAR ("    dB outside the room between on and off", worst, 0, 1);
            CHECK (std::equal (l.begin() + 144000, l.end(), x.begin() + 144000));
        }
    }
}

TEST ("board", "the same at every block size")
{
    const auto x = buzz (6);
    std::vector<Change> changes;
    Rng rng (8);
    for (std::size_t at = 2048; at < x.size(); at += 2048 * (1 + static_cast<std::size_t> (rng.uniform() * 6)))
        changes.push_back ({ at, randomOrder (rng, hard, 8) });
    const auto steady = through (x, "kaiku.1 paine.1 |", changes, 2048);
    for (const int block : { 16, 32, 64, 128, 512, 1024 })
    {
        const auto heard = through (x, "kaiku.1 paine.1 |", changes, block);
        CHECK_NEAR (std::to_string (block) + " samples, " + std::to_string (changes.size()) + " changes, samples that differ",
                    static_cast<double> (std::inner_product (heard.begin(), heard.end(), steady.begin(), 0, std::plus<>(), std::not_equal_to<>())), 0, 0);
    }
}

TEST ("board", "a thousand random reorders while it plays: no allocation, no click, no jump in level")
{
    // Once with pedals that settle, for the level: the moment before a change and 90 ms after it say between
    // what it has to stay. And once with delays, whose echoes of earlier orders come and go by themselves.
    for (const bool delays : { false, true })
    {
    PedalValues values;
    Board board (2, values);
    board.setFactory (testpedal::make);
    board.prepare (kRate, 256);
    const auto x = buzz (10);
    Rng rng (3);
    std::vector<float> before, after;
    std::vector<std::size_t> changes;
    int allocations = 0, takesDiffer = 0;
    std::array<std::array<float, 256>, 6> b;
    const auto run = [&] (std::size_t samples)
    {
        for (std::size_t done = 0; done < samples;)
        {
            const auto n = std::min<std::size_t> (samples - done, 16 + static_cast<std::size_t> (rng.uniform() * 240));
            const auto* in = x.data() + 48000 + before.size() % 48000;
            for (auto& v : b) std::copy_n (in, n, v.begin());
            {
                const AllocationCounter counter;
                Context c;
                c.clean = in;
                board.begin();
                board.before (0, b[0].data(), b[1].data(), static_cast<int> (n), c);
                board.before (1, b[2].data(), b[3].data(), static_cast<int> (n), c);
                board.after (b[4].data(), b[5].data(), static_cast<int> (n), c);
                board.end (static_cast<int> (n));
                allocations += counter.count();
            }
            takesDiffer += ! std::equal (b[0].begin(), b[0].begin() + static_cast<std::ptrdiff_t> (n), b[2].begin());
            before.insert (before.end(), b[0].begin(), b[0].begin() + static_cast<std::ptrdiff_t> (n));
            after.insert (after.end(), b[4].begin(), b[4].begin() + static_cast<std::ptrdiff_t> (n));
            done += n;
        }
    };
    run (4800);
    for (int i = 0; i < 1000; ++i)
    {
        board.setOrder (randomOrder (rng, delays ? hard : dry, 8));
        changes.push_back (before.size());
        run (4800);
    }
    CHECK_NEAR ("allocations and frees on the audio thread", allocations, 0, 0);
    CHECK (! board.isChanging() && takesDiffer == 0);

    int clicks = 0, bad = 0;
    double worst = 0;
    std::vector<double> all;
    for (const auto* signal : { &before, &after })
    {
        clicks += static_cast<int> (measure::clicks (*signal, kRate).size());
        for (const float v : *signal) bad += ! std::isfinite (v);
        for (const auto at : changes)
        {
            // From 10 ms before the change to 100 ms after it, 10 ms at a time, which is one period.
            const double p = level (*signal, at - 480, 480), q = level (*signal, at + 4320, 480);
            double out = 0;
            for (std::size_t i = at; i < at + 4320; i += 120)
                out = std::max ({ out, level (*signal, i, 480) - std::max (p, q), std::min (p, q) - level (*signal, i, 480) });
            all.push_back (out);
            worst = std::max (worst, out);
        }
    }
    std::sort (all.begin(), all.end());
    CHECK_NEAR (delays ? "with delays, clicks in 200 s" : "clicks in 200 s", clicks, 0, 0);
    CHECK (bad == 0);
    if (delays) continue;
    std::cout << "    level outside the room between before and after: middle " << all[all.size() / 2] << " dB, 99 of 100 under " << all[all.size() * 99 / 100] << " dB\n";
    CHECK_NEAR ("the worst of 2000", worst, 0, 1.5);
    }
}

TEST ("board", "after many quick changes the last one plays")
{
    const auto x = buzz (4);
    Rng rng (12);
    const std::vector<PedalType> linear { PedalType::Avanto, PedalType::Napa, PedalType::Paine, PedalType::Pakkanen };
    std::vector<Change> changes;
    for (std::size_t i = 0; i < 300; ++i) changes.push_back ({ 48000 + 64 * i, randomOrder (rng, linear) }); // 1.3 ms apart
    changes.push_back ({ 48000 + 64 * 300, order ("avanto.1 paine.1 napa.2 |") });
    const auto heard = through (x, "", changes), steady = through (x, "avanto.1 paine.1 napa.2 |");
    CHECK_NEAR ("difference to the last one alone, from half a second later, in dB", difference (heard, steady, 48000 + 19200 + 24000, x.size()), -200, 140);
    CHECK (measure::clicks (heard, kRate).empty());
}

TEST ("board", "every real pedal can be made the twin of another, without allocating")
{
    for (const auto& info : pedalTable())
    {
        const auto a = makePedal (info.type), b = makePedal (info.type);
        const auto x = buzz (4);
        auto l = x, r = x;
        for (auto* p : { a.get(), b.get() }) p->prepare (kRate, 64);
        const auto play = [&] (Processor& p, std::vector<float>& left, std::vector<float>& right, std::size_t from, std::size_t to)
        {
            for (auto at = from; at < to; at += 64)
            {
                Context c;
                c.clean = x.data() + at;
                c.playing = true;
                c.beat = static_cast<double> (at) / 24000;
                p.process (left.data() + at, right.data() + at, 64, c);
            }
        };
        for (int k = 0; k < info.numKnobs; ++k) a->setParam (k, 0.1f + 0.15f * static_cast<float> (k)); // still on their way when it is copied
        play (*a, l, r, 0, 95936);
        a->setParam (0, 0.9f);
        play (*a, l, r, 95936, 96000);
        int allocations = 0;
        bool copied = false;
        double micros = 1e9;
        for (int i = 0; i < 5; ++i)
        {
            const auto start = std::chrono::steady_clock::now();
            const AllocationCounter counter;
            copied = b->copyStateFrom (*a);
            allocations += counter.count();
            micros = std::min (micros, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - start).count());
        }
        auto l2 = l, r2 = r;
        play (*a, l, r, 96000, x.size());
        play (*b, l2, r2, 96000, x.size());
        std::cout << "    " << info.name << ": " << (copied ? "copied in " + std::to_string (micros) + " us" : "cannot be copied") << (l == l2 && r == r2 ? "" : ", but does not go on the same") << "\n";
        CHECK (copied && allocations == 0 && l == l2 && r == r2);
    }
}

//============================================================================== ready boards
static BoardFile boardFile (std::string_view text)
{
    std::string why;
    const auto b = parseBoardFile (text, why);
    if (! b) throw std::runtime_error (why);
    return *b;
}

TEST ("board", "the file of a ready board: there and back, and what is wrong with a bad one")
{
    const std::string head = "poljin board 1\nname = A\ncategory = Clean\nboard = pakkanen.1 | usva.1\n";
    const auto b = boardFile ("\xEF\xBB\xBFpoljin board 1\r\n# made by hand\r\nname = J\xC3\xA4\xC3\xA4 # 2 = \"x/y\"\r\ncategory = Own ones\r\ntags = one,  two words\r\nfor = This\r\nboard = pakkanen.1 | usva.1 # both\r\n"
                              "quick = space: ped_usva_1_blend +0.4 # more\r\n\r\n  ped_usva_1_mode=2  # Plate\r\namp_gain = 0.3\r\noutput_gain = -3.25\r\namp_bass = 0.5\r\n");
    CHECK (b.name == "J\xC3\xA4\xC3\xA4 # 2 = \"x/y\"" && b.category == "Own ones" && b.use == "This" && b.tags == (std::vector<std::string> { "one", "two words" }));
    CHECK (b.order == order ("pakkanen.1 | usva.1") && b.quick && (*b.quick)[4].size() == 1);
    // In the order of the tables, and a default isn't kept
    CHECK (b.values == (std::vector<std::pair<std::string, float>> { { "output_gain", -3.25f }, { "amp_gain", 0.3f }, { "ped_usva_1_mode", 2.0f } }));
    CHECK (boardFile (boardFileText (b)) == b);
    std::cout << boardFileText (b);

    Rng rng (6);
    std::vector<PedalType> all;
    for (const auto& p : pedalTable()) all.push_back (p.type);
    for (int i = 0; i < 300; ++i)
    {
        BoardFile any { "Name", "Pop", "", {}, randomOrder (rng, all), {}, {} };
        if (i % 3 == 0) any.quick = usualQuick (any.order);
        for (const auto& p : paramTable()) // the user's own amp can't be in a file
            if (! keptByBoards (p.id) && ! p.id.starts_with ("quick_") && rng.uniform() < 0.5f)
                if (const float v = p.kind == ParamInfo::Kind::Menu ? std::floor (rng.uniform() * static_cast<float> (p.param == ParamId::AmpModel ? kNumAmps : menuCount (p.param))) : p.kind == ParamInfo::Kind::Switch ? std::round (rng.uniform()) : std::round (1000 * (p.min + (p.max - p.min) * rng.uniform())) / 1000; v != p.def)
                    any.values.emplace_back (p.id, v);
        for (const auto& p : pedalParams())
            if (stands (any.order, p.pedal) && p.kind == PedalParam::Kind::Knob && rng.uniform() < 0.5f)
                if (const float v = std::round (1000 * rng.uniform()) / 1000; v != p.def) any.values.emplace_back (p.id, v);
        CHECK (boardFile (boardFileText (any)) == any);
    }

    std::string why;
    for (const std::string& bad : { std::string(), std::string ("hello"), std::string ("poljin board 2\nname = A\n"), std::string ("poljin board 1\nname = A\nboard = |\n"), std::string ("poljin board 1\nname = A\ncategory = B\n"),
                                    std::string ("poljin board 1\nname =  \ncategory = B\nboard = |\n"), std::string ("poljin board 1\nname = A\ncategory = B\nboard = fuzz.1 |\n"),
                                    head + "name = B\n", head + "amp_gain\n", head + "amp_gian = 0.3\n", head + "color = red\n", head + "amp_gain = 0.3\namp_gain = 0.4\n", head + "amp_gain = loud\n", head + "amp_gain =\n", head + "amp_gain = 1.2\n",
                                    head + "output_gain = 13\n", head + "amp_model = 7\n", head + "amp_model = 1.5\n", head + "ped_usva_1_mode = 6\n", head + "ped_usva_1_on = 2\n", head + "ped_kaiku_1_blend = 0.4\n", head + "ped_usva_2_blend = 0.4\n",
                                    head + "input_gain = 3\n", head + "tuner = 1\n", head + "bypass = 0\n", head + "quick_space = 0.7\n", head + "quick = space: ped_usva_1_mode +0.4\n", head + "tags = a,,b\n" })
    {
        why.clear();
        CHECK (! parseBoardFile (bad, why) && why.starts_with ("line "));
        std::cout << "    " << why << "\n";
    }
    CHECK (parseBoardFile (head + "quick_space = 0.7\n", why, true).has_value());
}

TEST ("board", "a board of any name has a file that every system takes")
{
    std::set<std::string> files;
    for (const std::string name : { "A/B", "A:B", "a:b", "CON", "con", "nul.txt", "..", ".", " ", "J\xC3\xA4rvi", "Jarvi", "<>:\"/\\|?*", "\xF0\x9F\x8E\xB8", "end.", "end", "A long name that goes on and on, much longer than any player would ever make it, and on" })
    {
        const auto file = boardFileName (name);
        CHECK (file.size() < 80 && file.ends_with (".board"));
        auto lower = file;
        for (auto& c : lower) { CHECK ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.'); if (c >= 'A' && c <= 'Z') c = static_cast<char> (c + 32); }
        CHECK (files.insert (lower).second);
    }
    CHECK (boardFileName ("Glass Morning").starts_with ("Glass Morning-"));
}

TEST ("board", "every ready board in content/boards can be loaded")
{
    std::set<std::string> names;
    int count = 0;
    for (const auto& file : std::filesystem::directory_iterator (std::string (POLJIN_CONTENT) + "/boards"))
    {
        CHECK (file.path().extension() == ".board");
        std::ifstream in (file.path(), std::ios::binary);
        const std::string text (std::istreambuf_iterator<char> (in), {});
        std::string why;
        const auto b = parseBoardFile (text, why);
        if (! b) std::cout << "    " << file.path().filename().string() << ", " << why << "\n";
        CHECK (b.has_value());
        if (! b) continue;
        ++count;
        const auto& known = boardCategories();
        CHECK (std::find (known.begin(), known.end(), b->category) != known.end());
        CHECK (names.insert (b->name).second && ! b->tags.empty() && ! b->use.empty());
        Engine e;
        e.setBoard (b->order);
        e.setQuick (b->quick);
        for (const auto& [id, v] : b->values)
        {
            if (const int k = findPedalParam (id); k >= 0) { e.setPedalParam (k, v); continue; }
            for (const auto& p : paramTable())
                if (p.id == id)
                {
                    e.setParam (p.param, v);
                    // Not one that only another stands in for, and not a cabinet that only one player has.
                    if (p.kind == ParamInfo::Kind::Menu) CHECK (menuReady (p.param, static_cast<int> (v)) && ! (p.param == ParamId::CabModel && static_cast<int> (v) == static_cast<int> (CabinetKind::Own)));
                }
        }
        e.prepare (kRate, 256);
        auto l = buzz (3), r = l;
        for (std::size_t at = 0; at < l.size(); at += 256) e.process (l.data() + at, r.data() + at, static_cast<int> (std::min<std::size_t> (256, l.size() - at)), {});
        const double loud = level (l, l.size() / 2, l.size() / 2);
        std::cout << "    " << b->category << ": " << b->name << ", " << loud << " dBFS\n";
        CHECK (loud > -40 && loud < 0);
    }
    CHECK (count >= 5);
}
