#include "CaptureData.h"
#include <NAM/get_dsp.h>
#include <NAM/linear.h>
#include <NAM/lstm.h>
#include <NAM/wavenet/model.h>
#include <tkt/DenormalGuard.h>
#include <tkt/Rng.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>

namespace poljin {

namespace {

using json = nlohmann::json;

/** Thrown only within readCapture(): the sentence for the user. */
struct Refused { const char* why; };
constexpr const char *kDamaged = "This file is not an amp capture, or it is damaged.", *kUnknown = "This kind of capture can't be played here.",
                     *kTooBig = "This capture is too big to be played live.", *kNoSound = "This capture gives no sound.";
void require (bool good, const char* why = kDamaged) { if (! good) throw Refused { why }; }

/** The library trusts its files: it reads as many numbers as the shape asks for, whether they are there or not. So the shape is read here
    first, within limits, all that it needs is counted, and the library only sees a copy that holds what was checked. */
constexpr int kMostChannels = 64, kMostLayers = 64, kMostNesting = 16;
constexpr std::int64_t kMostWeights = 100000, kMostMemory = 96000, kMostHistory = 4000000;
constexpr double kMostWork = 2.0e9; ///< weights times memory: what it takes to settle
/** What it takes to play, in weights a second, with all that isn't a weight counted as so many of them (Shape::rest). Measured on the machine
    of OwnampTests.cpp, "cost": 1e9 are 9.5 % of a core there, so this is a third of one. While a board is loaded two of them play, and
    the other half of the margin is for computers that are slower. The usual capture, 16 wide at 48 kHz, takes a fourth of it. */
constexpr double kMostASecond = 3.6e9;
constexpr double kPerLayer = 240, kPerCurve = 70, kPerCell = 380; ///< a layer; a channel that goes through an exact exponential; an LSTM cell

const json& at (const json& j, const char* key)
{
    require (j.is_object());
    const auto i = j.find (key);
    require (i != j.end());
    return *i;
}

int whole (const json& j, int least, int most, const char* why = kTooBig)
{
    require (j.is_number_integer());
    if (j.is_number_unsigned()) require (j.get<std::uint64_t>() <= static_cast<std::uint64_t> (most), why);
    const auto v = j.get<std::int64_t>();
    require (v >= least);
    require (v <= most, why);
    return static_cast<int> (v);
}
int whole (const json& j, const char* key, int least, int most) { return whole (at (j, key), least, most); }
int wholeOr (const json& j, const char* key, int least, int most, int usual) { return j.contains (key) && ! j[key].is_null() ? whole (j, key, least, most) : usual; }
bool yes (const json& j) { require (j.is_boolean()); return j.get<bool>(); }
bool isSet (const json& j, const char* key) { return j.contains (key) && ! j[key].is_null(); }

double finite (const json& j, double limit)
{
    require (j.is_number());
    const double v = j.get<double>();
    require (std::isfinite (v) && std::abs (v) <= limit);
    return v;
}

struct Shape { json config; std::int64_t weights = 0, memory = 0, history = 0; double rest = 0; };

/** As Conv1D and Conv1x1 count them. */
std::int64_t convolution (int in, int out, int kernel, bool bias, int groups)
{
    require (in % groups == 0 && out % groups == 0);
    const std::int64_t w = groups == in && in == out ? in : static_cast<std::int64_t> (in / groups) * (out / groups) * groups;
    return w * kernel + (bias ? out : 0);
}

json activation (const json& j, int channels)
{
    static const std::vector<std::string> known { "Tanh", "Hardtanh", "Fasttanh", "ReLU", "LeakyReLU", "PReLU", "Sigmoid", "SiLU", "Hardswish", "LeakyHardtanh", "LeakyHardTanh", "Softsign" };
    const auto& name = j.is_object() ? at (j, "type") : j;
    require (name.is_string());
    const auto type = name.get<std::string>();
    require (std::find (known.begin(), known.end(), type) != known.end(), kUnknown);
    json out { { "type", type == "Tanh" ? "Fasttanh" : type } }; // within 0.0005 of it and three times as fast, all in all
    if (! j.is_object()) return out;
    for (const char* key : { "negative_slope", "min_val", "max_val", "min_slope", "max_slope" })
        if (isSet (j, key)) out[key] = finite (j[key], 1000);
    if (isSet (j, "negative_slopes"))
    {
        const auto& slopes = j["negative_slopes"];
        require (slopes.is_array() && slopes.size() == static_cast<std::size_t> (channels));
        for (const auto& s : slopes) out["negative_slopes"].push_back (finite (s, 1000));
    }
    return out;
}

/** One for each layer, or the same for all. */
const json& each (const json& j, std::size_t layer, std::size_t layers)
{
    if (! j.is_array()) return j;
    require (j.size() == layers);
    return j[layer];
}

Shape waveNet (const json& c)
{
    Shape s;
    require (! isSet (c, "condition_dsp") && ! isSet (c, "head"), kUnknown);
    require (wholeOr (c, "in_channels", 1, 1000, 1) == 1, kUnknown);
    const auto& arrays = at (c, "layers");
    require (arrays.is_array() && ! arrays.empty());
    require (arrays.size() <= 8, kTooBig);
    int channelsBefore = 1, headBefore = 0;
    for (const auto& a : arrays)
    {
        require (a.is_object());
        for (const char* film : { "conv_pre_film", "conv_post_film", "input_mixin_pre_film", "input_mixin_post_film", "activation_pre_film", "activation_post_film", "layer1x1_post_film", "head1x1_post_film" })
            if (isSet (a, film) && ! (a[film].is_boolean() && ! a[film].get<bool>())) require (a[film].is_object() && isSet (a[film], "active") && ! yes (a[film]["active"]), kUnknown);

        const int input = whole (a, "input_size", 1, kMostChannels), channels = whole (a, "channels", 1, kMostChannels);
        const int bottleneck = wholeOr (a, "bottleneck", 1, kMostChannels, channels);
        const int groups = wholeOr (a, "groups_input", 1, kMostChannels, 1);
        require (whole (a, "condition_size", 1, kMostChannels) == 1 && wholeOr (a, "groups_input_mixin", 1, kMostChannels, 1) == 1, kUnknown);
        require (input == channelsBefore && (headBefore == 0 || headBefore == channels));

        int inward = 1, headOut = 0, headGroups = 1;
        bool hasInward = true;
        if (isSet (a, "layer1x1")) { hasInward = yes (at (a["layer1x1"], "active")); inward = whole (a["layer1x1"], "groups", 1, kMostChannels); }
        if (isSet (a, "head1x1") && yes (at (a["head1x1"], "active"))) { headOut = whole (a["head1x1"], "out_channels", 1, kMostChannels); headGroups = whole (a["head1x1"], "groups", 1, kMostChannels); }
        require (hasInward || bottleneck == channels);
        const int toHead = headOut > 0 ? headOut : bottleneck;
        require (headBefore == 0 || headBefore == toHead);

        const bool nested = isSet (a, "head");
        const auto& head = nested ? a["head"] : a;
        const int headSize = whole (head, nested ? "out_channels" : "head_size", 1, kMostChannels), headKernel = nested ? whole (head, "kernel_size", 1, 256) : 1;
        const int headDilation = nested ? wholeOr (head, "head_dilation", 1, 4096, 1) : 1;
        const bool headBias = yes (at (head, nested ? "bias" : "head_bias"));

        const auto& dilations = at (a, "dilations");
        require (dilations.is_array() && ! dilations.empty());
        require (dilations.size() <= kMostLayers, kTooBig);
        require (isSet (a, "kernel_size") != isSet (a, "kernel_sizes"));
        const auto& kernels = at (a, isSet (a, "kernel_size") ? "kernel_size" : "kernel_sizes");
        const auto& activations = at (a, "activation");
        json out { { "input_size", input }, { "condition_size", 1 }, { "channels", channels }, { "bottleneck", bottleneck }, { "groups_input", groups }, { "groups_input_mixin", 1 },
                   { "layer1x1", { { "active", hasInward }, { "groups", inward } } }, { "head1x1", { { "active", headOut > 0 }, { "out_channels", std::max (1, headOut) }, { "groups", headGroups } } },
                   { "head", { { "out_channels", headSize }, { "kernel_size", headKernel }, { "head_dilation", headDilation }, { "bias", headBias } } } };
        s.weights += convolution (input, channels, 1, false, 1);
        const auto remember = [&s] (int channels_, std::int64_t samples) { s.memory += samples; s.history += channels_ * samples; };
        bool gates = false;
        json seconds = json::array();
        for (std::size_t i = 0; i < dilations.size(); ++i)
        {
            const int dilation = whole (dilations[i], 1, 65536), kernel = whole (each (kernels, i, dilations.size()), 1, 256);
            std::string mode = isSet (a, "gating_mode") ? each (a["gating_mode"], i, dilations.size()).get<std::string>()
                             : isSet (a, "gated") && yes (a["gated"]) ? "gated" : "none";
            require (mode == "none" || mode == "gated" || mode == "blended", kUnknown);
            const bool gate = mode != "none";
            json second;
            if (gate) second = activation (isSet (a, "secondary_activation") ? each (a["secondary_activation"], i, dilations.size()) : json ("Sigmoid"), bottleneck);
            gates = gates || gate;
            seconds.push_back (std::move (second));
            out["dilations"].push_back (dilation);
            out["kernel_sizes"].push_back (kernel);
            out["gating_mode"].push_back (std::move (mode));
            out["activation"].push_back (activation (each (activations, i, dilations.size()), bottleneck));
            const int inside = gate ? 2 * bottleneck : bottleneck;
            const auto exact = [] (const json& j) { return j.is_object() && (j["type"] == "Sigmoid" || j["type"] == "SiLU"); };
            s.rest += kPerLayer + kPerCurve * bottleneck * (exact (out["activation"].back()) + exact (seconds.back()));
            s.weights += convolution (channels, inside, kernel, true, groups) + convolution (1, inside, 1, false, 1);
            if (hasInward) s.weights += convolution (bottleneck, channels, 1, true, inward);
            if (headOut > 0) s.weights += convolution (bottleneck, headOut, 1, true, headGroups);
            remember (channels, static_cast<std::int64_t> (kernel - 1) * dilation);
        }
        if (gates) out["secondary_activation"] = std::move (seconds);
        s.weights += convolution (toHead, headSize, headKernel, headBias, 1);
        remember (toHead, static_cast<std::int64_t> (headKernel - 1) * headDilation);
        s.config["layers"].push_back (std::move (out));
        channelsBefore = channels;
        headBefore = headSize;
    }
    require (headBefore == 1, kUnknown); // one output
    s.weights += 1;
    s.config["head_scale"] = finite (at (c, "head_scale"), 1.0e6);
    return s;
}

Shape lstm (const json& c, double rate)
{
    const int layers = whole (c, "num_layers", 1, 8), hidden = whole (c, "hidden_size", 1, 256);
    require (whole (c, "input_size", 1, 1000) == 1 && wholeOr (c, "in_channels", 1, 1000, 1) == 1 && wholeOr (c, "out_channels", 1, 1000, 1) == 1, kUnknown);
    Shape s;
    s.config = { { "num_layers", layers }, { "hidden_size", hidden }, { "input_size", 1 } };
    for (std::int64_t i = 0, h = hidden; i < layers; ++i) s.weights += 4 * h * ((i == 0 ? 1 : h) + h) + 4 * h + 2 * h;
    s.weights += hidden + 1;
    s.rest = kPerCell * layers * hidden;
    s.memory = static_cast<std::int64_t> (0.5 * rate); // it never forgets quite, but this is what the library settles it with
    return s;
}

Shape linear (const json& c)
{
    require (wholeOr (c, "in_channels", 1, 1000, 1) == 1 && wholeOr (c, "out_channels", 1, 1000, 1) == 1, kUnknown);
    const int length = whole (c, "receptive_field", 1, static_cast<int> (kMostMemory));
    const bool bias = yes (at (c, "bias"));
    Shape s;
    s.config = { { "receptive_field", length }, { "bias", bias } };
    s.weights = length + (bias ? 1 : 0);
    s.memory = length;
    return s;
}

class Checked final : public Capture
{
public:
    enum class Kind { WaveNet, Lstm, Linear };

    explicit Checked (const json& file)
    {
        const auto* model = &file;
        const auto kindOf = [] (const json& j) { const auto& a = at (j, "architecture"); require (a.is_string()); return a.get<std::string>(); };
        const auto version = [] (const json& j)
        {
            const auto& v = at (j, "version");
            require (v.is_string());
            const auto s = v.get<std::string>();
            // 0.5.0 to 0.7.x
            require (s.size() >= 5 && s.size() < 16 && s.find_first_not_of ("0123456789.") == std::string::npos);
            require (s.rfind ("0.", 0) == 0 && s[3] == '.' && s[2] <= '7', "This capture is in a newer format than this version of Poljin can play.");
            require (s[2] >= '5', "This capture is in a format that is too old.");
        };
        version (file);
        if (kindOf (file) == "SlimmableContainer") // several sizes of the same amp: the best
        {
            const auto& sizes = at (at (file, "config"), "submodels");
            require (sizes.is_array() && ! sizes.empty() && sizes.size() <= 32);
            double most = -1;
            for (const auto& one : sizes) if (const double size = finite (at (one, "max_value"), 1.0e6); size > most) { most = size; model = &at (one, "model"); }
            version (*model);
        }
        rate = isSet (*model, "sample_rate") ? finite ((*model)["sample_rate"], 1.0e9) : isSet (file, "sample_rate") ? finite (file["sample_rate"], 1.0e9) : 48000;
        require (rate >= 16000 && rate <= 192000 && rate == std::floor (rate), "This capture has a sample rate that can't be played.");

        const auto architecture = kindOf (*model);
        const auto& config = at (*model, "config");
        require (config.is_object());
        Shape shape;
        if      (architecture == "WaveNet") { kind_ = Kind::WaveNet; shape = waveNet (config); }
        else if (architecture == "LSTM")    { kind_ = Kind::Lstm;    shape = lstm (config, rate); }
        else if (architecture == "Linear")  { kind_ = Kind::Linear;  shape = linear (config); }
        else throw Refused { kUnknown };
        const auto work = kind_ == Kind::Linear ? 0.0 : static_cast<double> (shape.weights) * static_cast<double> (shape.memory);
        require (shape.weights <= kMostWeights && shape.memory <= kMostMemory && shape.history <= kMostHistory && work <= kMostWork, kTooBig);
        require (kind_ == Kind::Linear || (static_cast<double> (shape.weights) + shape.rest) * rate <= kMostASecond, kTooBig); // a long echo is played in parts, and costs little
        config_ = std::move (shape.config);
        memory = static_cast<int> (shape.memory) + 1;

        const auto& weights = at (*model, "weights");
        require (weights.is_array() && static_cast<std::int64_t> (weights.size()) == shape.weights);
        weights_.reserve (weights.size());
        for (const auto& w : weights) weights_.push_back (static_cast<float> (finite (w, 1.0e6)));

        std::optional<double> loudness; // rms of what it gives for a guitar, in dB
        for (const auto* from : { &file, model })
            if (isSet (*from, "metadata") && (*from)["metadata"].is_object() && isSet ((*from)["metadata"], "loudness") && (*from)["metadata"]["loudness"].is_number())
                loudness = (*from)["metadata"]["loudness"].get<double>();
        level (loudness);
    }

    std::unique_ptr<nam::DSP> make (int block) const noexcept override
    {
        try
        {
            std::unique_ptr<nam::DSP> dsp;
            switch (kind_)
            {
                case Kind::WaveNet: dsp = nam::wavenet::create_config (config_, rate)->create (weights_, rate); break;
                case Kind::Lstm:    dsp = nam::lstm::create_config (config_, rate)->create (weights_, rate); break;
                case Kind::Linear:  dsp = nam::linear::create_config (config_, rate)->create (weights_, rate); break;
            }
            const tkt::DenormalGuard guard;
            dsp->Reset (rate, block);
            return dsp;
        }
        catch (...) { return nullptr; }
    }

private:
    /** What its file says about its loudness, unless that is far from what is heard: a wrong number must not hurt anybody's ears. */
    void level (std::optional<double> said)
    {
        // Through the other amps, with their knobs in the middle, the same guitar comes out at this level: speakerLevel() and rms. OwnampTests.cpp measures it.
        static constexpr double kHeard = -21.0, kRms = -18.0, kTrust = 9;
        static constexpr int kBlock = 128;
        const auto dsp = make (kBlock);
        require (dsp != nullptr, "There is not enough memory for this capture.");
        const tkt::DenormalGuard guard;
        std::array<float, 8> silence {}, rests {};
        auto *none = silence.data(), *settled = rests.data();
        dsp->process (&none, &settled, static_cast<int> (silence.size()));
        still = rests.back();
        auto x = testGuitar (1.5, rate), y = x;
        for (std::size_t i = 0; i < x.size(); i += kBlock)
        {
            auto *in = x.data() + i, *out = y.data() + i;
            dsp->process (&in, &out, static_cast<int> (std::min<std::size_t> (kBlock, x.size() - i)));
        }
        require (std::all_of (y.begin(), y.end(), [] (float v) { return std::isfinite (v) && std::abs (v) < 1.0e6f; }), "This capture is damaged: its sound grows without end.");
        for (auto& v : y) v -= still;
        const double heard = speakerLevel (y.data(), y.size(), rate);
        require (heard > -90, kNoSound);
        double by = kHeard - heard;
        if (said && std::isfinite (*said) && std::abs (kRms - *said - by) <= kTrust) by = kRms - *said;
        gain = std::pow (10.0, by / 20);
    }

    Kind kind_ {};
    json config_;
    std::vector<float> weights_;
};

/** Text that opens more brackets than any capture does would only be there to exhaust something. */
bool isFlat (std::string_view text) noexcept
{
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const char c = text[i];
        if (quoted) { if (c == '\\') ++i; else if (c == '"') quoted = false; }
        else if (c == '"') quoted = true;
        else if (c == '[' || c == '{') { if (++depth > kMostNesting) return false; }
        else if (c == ']' || c == '}') --depth;
    }
    return true;
}

} // namespace

std::shared_ptr<const Capture> readCapture (std::string_view bytes, std::string& why) noexcept
{
    try
    {
        try
        {
            require (bytes.size() <= kLargestCapture, "This file is too large for an amp capture.");
            require (isFlat (bytes));
            const auto file = json::parse (bytes, nullptr, false);
            require (file.is_object());
            return std::make_shared<const Checked> (file);
        }
        catch (const Refused& r) { why = r.why; }
        catch (const std::bad_alloc&) { why = "There is not enough memory for this capture."; }
        catch (const std::exception&) { why = kDamaged; }
    }
    catch (...) {}
    return nullptr;
}

//==============================================================================
std::vector<float> testGuitar (double seconds, double rate)
{
    std::vector<float> out (static_cast<std::size_t> (seconds * rate));
    tkt::Rng rng (3);
    const std::vector<std::vector<int>> strokes { { 40 }, { 52, 59, 64 }, { 67 }, { 45, 52, 57, 61, 64 } };
    const auto length = out.size() / strokes.size();
    for (std::size_t s = 0; s < strokes.size(); ++s)
        for (const int note : strokes[s])
        {
            std::vector<float> line (static_cast<std::size_t> (rate / (440.0 * std::pow (2.0, (note - 69) / 12.0))));
            const float soft = static_cast<float> (1 - std::exp (-2 * std::numbers::pi * 3000 / rate));
            float v = 0;
            for (auto& x : line) x = v += soft * (rng.bipolar() - v);
            std::size_t at = 0;
            for (std::size_t i = s * length; i < std::min (out.size(), (s + 1) * length); ++i)
            {
                const std::size_t next = (at + 1) % line.size();
                out[i] += line[at];
                line[at] = 0.998f * (0.5f * line[at] + 0.5f * line[next]);
                at = next;
            }
        }
    double sum = 0;
    for (const float v : out) sum += static_cast<double> (v) * static_cast<double> (v);
    const auto by = static_cast<float> (std::pow (10.0, -18.0 / 20) / std::sqrt (sum / static_cast<double> (out.size()) + 1e-20));
    for (auto& v : out) v *= by;
    return out;
}

double speakerLevel (const float* x, std::size_t count, double rate) noexcept
{
    const auto step = [rate] (double hz) { return 1 - std::exp (-2 * std::numbers::pi * hz / rate); };
    const double low = step (100), high = step (4000);
    double under = 0, a = 0, b = 0, sum = 1e-20;
    for (std::size_t i = 0; i < count; ++i)
    {
        under += low * (static_cast<double> (x[i]) - under);
        a += high * (static_cast<double> (x[i]) - under - a);
        b += high * (a - b);
        sum += b * b;
    }
    return 10 * std::log10 (sum / static_cast<double> (std::max<std::size_t> (1, count)));
}

} // namespace poljin
