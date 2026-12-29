#pragma once

#include "UndoHistory.h"
#include "effects/EffectRegistry.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** What a preset is for. Saved in user presets by name, so the order may change but the names may not. */
enum class PresetPurpose { none, transform, character, fit, fix };

/** A built-in starting point. Values are plain (display) units, keyed by the parameter
    name inside the effect ("threshold", "b3gain"), "mix" for the global Mix, or one of
    ParamIDs::movement for Motion ("motion", "motion_depth"). */
struct FactoryPreset
{
    EffectId effect;
    const char* name;
    std::vector<std::pair<const char*, float>> values;
    PresetPurpose purpose = PresetPurpose::none; // none: worked out from the name
};

const std::vector<FactoryPreset>& getFactoryPresets();
const std::vector<FactoryPreset>& getStartHerePresets(); // part of the list above
const std::vector<FactoryPreset>& getMovementPresets();  // so is this
const std::vector<FactoryPreset>& getFinishPresets();    // and this
const std::vector<FactoryPreset>& getPeikkoPresets();    // and this
const std::vector<FactoryPreset>& getTakakonttiPresets(); // and this
const std::vector<FactoryPreset>& getViritysPresets();    // and this
const std::vector<FactoryPreset>& getClassicPresets();    // and this
const std::vector<FactoryPreset>& getHallPresets();       // and this
const std::vector<FactoryPreset>& getLampPresets();       // and this
const std::vector<FactoryPreset>& getEchoMachinePresets(); // and this
const std::vector<FactoryPreset>& getTuiskePresets();     // and this
const std::vector<FactoryPreset>& getHellaPresets();      // and this
const std::vector<FactoryPreset>& getPortsariPresets();   // and this
const std::vector<FactoryPreset>& getHanuriPresets();     // and this
const std::vector<FactoryPreset>& getMajakkaPresets();    // and this

/** Every factory preset is named "<Category>: <name>", with the category from this
    list. Frozen in v0.5.0: add categories only when nothing here fits. */
const juce::StringArray& presetCategories();

juce::String purposeName (PresetPurpose); // "Transform"..., empty for none
PresetPurpose purposeFromName (const juce::String&);

/** Factory presets whose name has changed. Projects, stacks and favorites saved with the old
    name still find them, and so does a search for it. */
struct RenamedPreset { EffectId effect; const char* before; const char* now; };
inline constexpr RenamedPreset renamedPresets[] { { EffectId::riiverbi, "Keys: Upright Piano Parlour", "Keys: Upright Piano Parlor" }, // 1.1 and older
                                                  { EffectId::feisseri, "Rhythmic: Centre in Random Steps", "Rhythmic: Center in Random Steps" } };

/** Today's name of a preset that may have been saved under an older one. */
juce::String currentPresetName (EffectId, const juce::String& savedName);

/** What belongs to the song and the singer, not to the sound: factory presets leave it alone unless they set it themselves. */
bool keptByFactoryPresets (const juce::String& paramId);

/** Settings that didn't exist when a project or a user's preset was saved take their default,
    except the ones in this list, which keep the old sound: projects from before v0.5.0 had no
    Auto Gain on MultiKompro or Suodatin, those from before v0.6.0 none on Väpättäjä or Piu-Pau,
    and Löyly had no Character Depth before v0.7.0. */
struct LegacyDefault { const char* id; float value; };
inline constexpr LegacyDefault legacyDefaults[] { { "moltibandi.autogain", 0.0f }, { "suodatin.autogain", 0.0f }, { "flainsari.autogain", 0.0f },
                                                  { "feisseri.autogain", 0.0f }, { "loyly.chardepth", 0.0f },
                                                  { "viritys.strict", 1.0f } }; // notes outside the key never got through before v1.4.0

/** Lists, loads and saves presets for one effect at a time.

    Loading a preset resets every parameter of its effect to the default, applies the
    preset's values, sets Mix and Amount (100 % unless the preset says otherwise) and turns
    Motion off or on as the preset has it. Input and Output gain are left alone. A load is one undo step. User presets are XML files
    (.afaxpreset) in Documents/AfAX/Presets/<effect>/. */
class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState&, UndoHistory&, std::vector<std::unique_ptr<Effect>>&);

    struct Entry
    {
        enum class Kind { init, factory, user };
        juce::String name;
        juce::String nameBefore; // the old name of a renamed factory preset, or empty
        Kind kind = Kind::init;
        int factoryIndex = -1;
        juce::File file;
        juce::String source; // a category from presetCategories(), or empty
        PresetPurpose purpose = PresetPurpose::none;
        bool favourite = false;

        bool isStartHere() const { return source == "Start Here"; }
    };

    /** Default, then Start Here, then the other factory presets by category, then the user's own. */
    std::vector<Entry> getEntries (EffectId) const;
    bool load (const Entry&);
    bool loadFactory (EffectId, const juce::String& name); // false when there is none of that name
    void loadDefault (EffectId);
    bool saveUser (EffectId, const juce::String& name, PresetPurpose = PresetPurpose::none, const juce::String& source = {});

    /** Adds the preset to the favourites or takes it out. Shared by every instance. */
    bool toggleFavourite (EffectId, const Entry&);

    juce::File getUserFolder (EffectId) const;
    void setUserRoot (const juce::File& root) { userRoot = root; }

    /** Name of the last loaded or saved preset; safe from any thread. */
    juce::String getCurrentName() const;
    void setCurrentName (const juce::String&);

    static constexpr const char* fileExtension = ".afaxpreset";
    static constexpr const char* defaultName = "Default";

private:
    juce::File getFavouritesFile() const { return userRoot.getChildFile ("Favourites.txt"); }

    using Values = std::vector<std::pair<juce::String, float>>; // full parameter ID -> plain value
    void apply (EffectId, const Values&, const juce::String& name, Effect::Sound, bool isFactory);

    juce::AudioProcessorValueTreeState& state;
    UndoHistory& undo;
    std::vector<std::unique_ptr<Effect>>& effects;
    juce::File userRoot;
    juce::CriticalSection nameLock;
    juce::String currentName { defaultName };
};

} // namespace afax
