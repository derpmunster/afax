#pragma once
#include "Look.h"
#include "engine/Pedals.h"
#include <functional>
#include <optional>

/** What draws the window. Controls and tiles say what they show and where, a style draws it, so another look moves
    nothing. This one is the plain look; the sketches in tools/looks are the others. Window thread only. */
namespace poljin::ui {

enum class Stand { Bar, Pedal, Amp, Cabinet };

/** What a control stands on. */
struct Ground
{
    Stand on = Stand::Bar;
    std::optional<poljin::PedalType> pedal {};
    bool lit = true;            ///< the pedal, amp or cabinet is switched on
};

struct KnobView
{
    Ground ground;
    juce::Rectangle<float> area, ring, nameArea;
    juce::String value, name;
    float nameSize = 13, part = 0, rest = 0; ///< both 0 to 1; the ring fills from the rest
    bool hasRest = false, dim = false, busy = false, keys = false;
};

struct MenuView
{
    Ground ground;
    juce::Rectangle<float> area;
    juce::String caption, text; ///< the caption, one letter or nothing, stands in front
    int places = 1, place = 0;
    bool list = false;          ///< a click opens a list; otherwise it goes to the next place
    bool dim = false, over = false, down = false, keys = false;
};

struct LevelView
{
    Ground ground;
    juce::Rectangle<float> area, nameArea, track, valueArea;
    juce::String name, value;
    float part = 0;
    bool dim = false, over = false, keys = false;
};

struct TileView
{
    Ground ground;
    juce::Rectangle<float> area, header, nameArea, kindArea, picture; ///< the last three lie in the header, the picture below the words
    juce::String name, kind;    ///< the amp and the cabinet have a menu where the kind would be
    juce::Point<int> at;        ///< on the board
    bool chosen = false, keys = false, lifted = false;
    std::function<float (std::string_view)> value; ///< of one of its knobs, 0 to 1
};

struct SpeakerView
{
    Ground ground;
    juce::Rectangle<float> area, travel; ///< the middle of a microphone stays in `travel`
    juce::Point<float> mic[2];
    juce::String words;         ///< instead of the speaker
    bool openBack = false, dim = false, secondDim = false;
};

struct CardView
{
    poljin::PedalType type {};
    juce::Rectangle<float> area;
    int left = 0;               ///< how many of the two are still on the shelf
    bool over = false, chosen = false, keys = false;
};

struct BoardView
{
    juce::Rectangle<float> area, shelf, shelfTitle;
    juce::Path signal;          ///< from the string to the output, behind the tiles
    juce::Point<float> input, output;
    std::optional<juce::Rectangle<float>> landing;
    bool overShelf = false;     ///< a pedal is held over it
    juce::Rectangle<float> row[2]; ///< where tiles can stand
};

struct TunerView
{
    juce::Rectangle<float> area;
    bool playing = false;       ///< false: nothing is heard, and the rest means nothing
    juce::String note, words, silence; ///< "A#", "12 cents flat", and what the output does meanwhile
    int octave = 0;
    float cents = 0;            ///< -50 to 50
    bool inTune = false;
};

struct StepView
{
    juce::Rectangle<float> area;
    juce::String title, words;
    std::optional<float> progress {}; ///< 0 to 1, while it listens
};

class Style
{
public:
    enum class Ink { Strong, Normal, Quiet };

    virtual ~Style() = default;

    virtual void bar (juce::Graphics&, juce::Rectangle<float>);
    virtual void strip (juce::Graphics&, juce::Rectangle<float>); ///< above the bar, only in the app
    virtual void board (juce::Graphics&, const BoardView&);
    virtual void tile (juce::Graphics&, const TileView&);
    virtual void tileFrame (juce::Graphics&, const TileView&); ///< over everything on it
    virtual void card (juce::Graphics&, const CardView&);
    virtual void knob (juce::Graphics&, const KnobView&);
    virtual void lamp (juce::Graphics&, const Ground&, juce::Rectangle<float>, bool on, bool over, bool keys);
    virtual void menu (juce::Graphics&, const MenuView&);
    virtual void level (juce::Graphics&, const LevelView&);
    virtual void speaker (juce::Graphics&, const SpeakerView&);
    virtual void mic (juce::Graphics&, const Ground&, juce::Rectangle<float>, int number, bool dim, bool busy, bool keys);
    virtual void button (juce::Graphics&, juce::Rectangle<float>, const juce::String&, bool enabled, bool over, bool down, bool keys);
    virtual void tuner (juce::Graphics&, const TunerView&);
    virtual void step (juce::Graphics&, const StepView&);
    /** Words that lie on the board itself or on the shelf's title line. */
    virtual juce::Colour ink (Ink) const;
};

Style& style() noexcept;
/** For the sketches and tests. Nothing brings the plain one back. The style has to outlive the window. */
void useStyle (Style*) noexcept;

} // namespace poljin::ui
