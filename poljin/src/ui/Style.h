#pragma once
#include "Look.h"
#include "engine/Pedals.h"
#include <functional>
#include <optional>

/** How the window looks: painted metal boxes on a board of planks. Controls and tiles say what they show and where, and the
    functions in `draw` paint it. Nothing here knows of a parameter. Window thread only. */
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
    Still* print = nullptr;     ///< keeps the picture; only a pedal has one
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
    Still* print = nullptr;
};

struct BoardView
{
    juce::Rectangle<float> area, shelf;
    float divider = 0;          ///< between the quick knobs and the shelf
    juce::Path signal;          ///< from the string to the output, behind the tiles
    juce::Point<float> input, output;
    std::optional<juce::Rectangle<float>> landing;
    bool overShelf = false;     ///< a pedal is held over it
    Still* wood = nullptr;
};

struct TunerView
{
    juce::Rectangle<float> area;
    bool playing = false;       ///< false: nothing is heard, and the rest means nothing
    juce::String note, words, silence; ///< "A#", "12 cents flat", and what the output does meanwhile
    int octave = 0;
    float cents = 0;            ///< -50 to 50
    bool inTune = false;
    Still* wood = nullptr;
};

struct StepView
{
    juce::Rectangle<float> area;
    juce::String title, words;
    std::optional<float> progress {}; ///< 0 to 1, while it listens
};

/** The name of the board in the bar. */
struct NameView
{
    juce::Rectangle<float> area;
    juce::String name;
    bool edited = false;        ///< something isn't as it was when the board was loaded
    bool open = false, over = false, down = false, keys = false;
};

/** One line in a list: a ready board, or a category, which has only a name. */
struct RowView
{
    juce::Rectangle<float> area;
    juce::String name, use, where;
    bool heard = false;         ///< it is the board that was loaded last
    bool chosen = false, keys = false;
};

enum class Mark { Left, Right, Undo, Redo };

/** The paint of what a control stands on. */
struct Paint { juce::Colour coat, print, words, cap, capWords, well; };
Paint paintOf (const Ground&);

namespace draw {
void bar (juce::Graphics&, juce::Rectangle<float>);
void strip (juce::Graphics&, juce::Rectangle<float>); ///< above the bar, only in the app
void board (juce::Graphics&, const BoardView&);
void plate (juce::Graphics&, juce::Rectangle<float> middleOf, const juce::String&, float size); ///< words that lie on the wood
void tile (juce::Graphics&, const TileView&);
void tileFrame (juce::Graphics&, const TileView&); ///< over everything on it
void card (juce::Graphics&, const CardView&);
void knob (juce::Graphics&, const KnobView&);
void lamp (juce::Graphics&, const Ground&, juce::Rectangle<float>, bool on, bool over, bool keys);
void menu (juce::Graphics&, const MenuView&);
void level (juce::Graphics&, const LevelView&);
void speaker (juce::Graphics&, const SpeakerView&);
void mic (juce::Graphics&, juce::Rectangle<float>, int number, bool dim, bool busy, bool keys);
void button (juce::Graphics&, juce::Rectangle<float>, const juce::String&, bool enabled, bool over, bool down, bool keys);
/** A button with a drawing instead of a word. */
void mark (juce::Graphics&, juce::Rectangle<float>, Mark, bool enabled, bool over, bool down, bool keys);
/** One of the versions 1 to 4. `here` is the one that is heard, and an empty one is not `used`. */
void version (juce::Graphics&, juce::Rectangle<float>, int number, bool here, bool used, bool over, bool keys);
void boardName (juce::Graphics&, const NameView&);
void row (juce::Graphics&, const RowView&);
void sheet (juce::Graphics&, juce::Rectangle<float>); ///< what lies over the board with something to read or to choose
void tuner (juce::Graphics&, const TunerView&);
juce::Rectangle<int> tunerStrip (juce::Rectangle<float> area); ///< all that moves while a note stays the same
void step (juce::Graphics&, const StepView&);
} // namespace draw

} // namespace poljin::ui
