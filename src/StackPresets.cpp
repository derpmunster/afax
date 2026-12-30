#include "StackPresets.h"

namespace afax
{

const std::vector<StackPreset>& getStackPresets()
{
    using E = EffectId;
    // Built from factory presets, so every step starts from a sound that is already tuned. "out_gain" on the
    // last step makes the whole stack as loud as what goes in (tools/PresetCheck.cpp --stacks).
    static const std::vector<StackPreset> presets {
        { "Vocal: Quick Polish", "vocal",
          {
            { E::iikuu, "Vocal: Warm and Close" },
            { E::presoori, "Vocal: Leveler", { { "out_gain", 0.4f } } } } },
        { "Vocal: Clean and Upfront", "vocal",
          {
            { E::iikuu, "Vocal: Clean and Present" },
            { E::diiassari, "Start Here: Vocal, Everyday S" },
            { E::presoori, "Vocal: Upfront Pop" },
            { E::diilei, "Vocal: Quarter Note, Tucked In" },
            { E::riiverbi, "Vocal: Pop Plate, Out of the Way", { { "out_gain", 1.4f } } } } },
        // Everyday vocal chains (D116).
        { "Vocal: Everyday Lead", "vocal",
          {
            { E::iikuu, "Vocal: Clean and Present", { { "b5gain", 1.5f } } },
            { E::diiassari, "Start Here: Vocal, Everyday S", { { "threshold", -13.0f }, { "range", 6.0f } } },
            { E::presoori, "Vocal: Leveler" },
            { E::riiverbi, "Vocal: Short Bright Plate", { { "level", 14.0f }, { "damping", 8000.0f }, { "out_gain", -0.2f } } } } },
        { "Vocal: Dry and Close, No Reverb", "vocal",
          {
            { E::iikuu, "Vocal: Warm and Close", { { "b5gain", 0.0f } } },
            { E::diiassari, "Start Here: Vocal, Everyday S", { { "threshold", -13.0f }, { "range", 6.0f } } },
            { E::presoori, "Vocal: Gentle and Natural", { { "out_gain", -0.6f } } } } },
        { "Vocal: Natural, in a Small Room", "vocal",
          {
            { E::iikuu, "Vocal: Tame Mud (Dynamic)" },
            { E::presoori, "Vocal: Gentle and Natural" },
            { E::riiverbi, "Vocal: Intimate Room", { { "out_gain", -0.4f } } } } },
        { "Vocal: Bright and Airy", "vocal",
          {
            { E::diiassari, "Vocal: Breathy Pop, Soft Touch", { { "threshold", -12.0f } } },
            { E::presoori, "Vocal: Leveler" },
            { E::iikuu, "Vocal: Airy Pop", { { "b5gain", 3.0f } } },
            { E::riiverbi, "Vocal: Plate", { { "level", 16.0f }, { "out_gain", 0.5f } } } } },
        { "Vocal: Warm Tape and Slapback", "vocal",
          {
            { E::presoori, "Vocal: Leveler" },
            { E::loyly, "Vocal: Tape Silk", { { "grain", 0.0f }, { "age", 8.0f }, { "tone", 0.0f }, { "warmth", 25.0f } } },
            { E::diilei, "Vocal: Slapback", { { "level", 20.0f }, { "tone", 4000.0f } } },
            { E::riiverbi, "Vocal: Intimate Room", { { "level", 12.0f }, { "out_gain", -0.5f } } } } },
        { "Vocal: Ballad, Long but Clear", "vocal",
          {
            { E::iikuu, "Vocal: Clean and Present", { { "b4gain", 1.5f } } },
            { E::diiassari, "Start Here: Vocal, Everyday S", { { "threshold", -13.0f }, { "range", 6.0f } } },
            { E::presoori, "Vocal: Leveler" },
            { E::diilei, "Vocal: Ballad, Long and Soft", { { "level", 14.0f }, { "mod", 0.0f } } },
            { E::riiverbi, "Vocal: Ballad Hall", { { "level", 20.0f }, { "duck", 45.0f }, { "out_gain", -0.2f } } } } },
        { "Vocal: Wide Lead, Still Centered", "vocal",
          {
            { E::iikuu, "Vocal: Clean and Present" },
            { E::diiassari, "Start Here: Vocal, Everyday S", { { "threshold", -13.0f }, { "range", 6.0f } } },
            { E::presoori, "Vocal: Leveler" },
            { E::chorus, "Vocal: Invisible Thickener" },
            { E::riiverbi, "Vocal: Pop Plate, Out of the Way", { { "level", 18.0f }, { "out_gain", -0.1f } } } } },
        { "Vocal: Over Loud Guitars", "vocal",
          {
            { E::iikuu, "Vocal: Clean and Present", { { "b1freq", 110.0f }, { "b4gain", 2.5f }, { "b5gain", 1.0f } } },
            { E::presoori, "Vocal: Leveler", { { "threshold", -20.0f }, { "ratio", 2.0f } } },
            { E::diilei, "Vocal: Slapback", { { "level", 14.0f } } },
            { E::riiverbi, "Vocal: Plate", { { "level", 12.0f }, { "decay", 1.2f }, { "out_gain", -0.9f } } } } },
        { "Vocal: Harmonies, Smooth Together", "vocal",
          {
            { E::iikuu, "Vocal: Choir Blend" },
            { E::diiassari, "Vocal: Backing, Tuck the S", { { "threshold", -16.0f }, { "range", 8.0f } } },
            { E::presoori, "Vocal: Choir Smooth" },
            { E::riiverbi, "Vocal: Plate", { { "level", 22.0f }, { "out_gain", -1.6f } } } } },
        { "Vocal: Harsh Recording, Made Kinder", "vocal",
          {
            { E::iikuu, "Vocal: Soften Harshness (Dynamic)", { { "b5gain", 0.0f } } },
            { E::diiassari, "Vocal: Harsh Sibilance Fix", { { "threshold", -18.0f }, { "range", 9.0f } } },
            { E::presoori, "Vocal: Gentle and Natural", { { "out_gain", -0.5f } } } } },
        // With Tuiske (D122).
        { "Vocal: Expensive Air, Small Plate", "vocal",
          {
            { E::iikuu, "Vocal: Tame Mud (Dynamic)" },
            { E::tuiske, "Start Here: Vocal, Expensive Air" },
            { E::presoori, "Vocal: Leveler" },
            { E::riiverbi, "Vocal: Short Bright Plate", { { "level", 14.0f }, { "damping", 8000.0f }, { "out_gain", 0.0f } } } } },
        { "Vocal: Whispered in Your Ear", "vocal",
          {
            { E::iikuu, "Vocal: Warm and Close" },
            { E::tuiske, "Vocal: Whisper at the Front" },
            { E::presoori, "Vocal: Gentle and Natural", { { "out_gain", 0.0f } } } } },
        { "Vocal: Ethereal, Lost in the Blizzard", "vocal",
          {
            { E::tuiske, "Vocal: Ethereal, Into the Reverb" },
            { E::diilei, "Vocal: Ethereal, Octave Angels" },
            { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "out_gain", 0.0f } } } } },
        // With Hanuri (D163).
        { "Vocal: Wide Without a Chorus, Small Plate", "vocal",
          {
            { E::iikuu, "Vocal: Tame Mud (Dynamic)" },
            { E::presoori, "Vocal: Leveler" },
            { E::hanuri, "Start Here: Vocal, Wide Without a Chorus" },
            { E::riiverbi, "Vocal: Short Bright Plate", { { "level", 12.0f }, { "damping", 7000.0f }, { "out_gain", 0.0f } } } } },
        { "Snare: Falls Down the Stairs", "snare_live",
          {
            { E::nakkimuki, "Snare: Fat Backbeat" },
            { E::hanuri, "Start Here: Snare, Falls Down the Stairs" },
            { E::riiverbi, "Drums: Snare Plate", { { "level", 14.0f } } } } },
        { "Guitar: Eighties Solo on the Dance Floor", "guitar",
          {
            { E::presoori, "Guitar: Long Sustain" },
            { E::hanuri, "Guitar: Eighties Solo, Wide and Wet" },
            { E::diilei, "Guitar: Analog Ping-Pong", { { "level", 18.0f } } },
            { E::riiverbi, "Guitar: Clean Electric, Plate Glow" } } },
        // With Hella (D172).
        { "Vocal: Old Studio Chain", "vocal",
          {
            { E::hella, "Vocal: Pop, Forward on a Console" },
            { E::presoori, "Vocal: Tube Opto Leveler" },
            { E::riiverbi, "Vocal: Plate", { { "level", 12.0f }, { "out_gain", 0.0f } } } } },
        // More for voices
        { "Vocal: Tucked-In Backings", "vocal",
          {
            { E::iikuu, "Vocal: Backing, Sit Behind" },
            { E::chorus, "Vocal: Backing Stack" },
            { E::riiverbi, "Vocal: Backing Choir", { { "out_gain", -0.6f } } } } },
        { "Vocal: Ethereal Halo", "vocal",
          {
            { E::diiassari, "Vocal: Breathy Pop, Soft Touch" },
            { E::diilei, "Vocal: Ethereal, Octave Angels" },
            { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "out_gain", -0.5f } } } } },
        { "Vocal: Telephone Call", "vocal",
          {
            { E::iikuu, "FX: Telephone" },
            { E::dissari, "Vocal: Telephone Fuzz", { { "out_gain", -1.4f } } } } },
        { "Voice: Podcast, Ready to Publish", "vocal",
          {
            { E::iikuu, "Vocal: Podcast Voice", { { "b2freq", 80.0f }, { "b2gain", 0.0f }, { "b3freq", 250.0f }, { "b3gain", -2.0f }, { "b4gain", 2.0f }, { "b5gain", 1.5f } } },
            { E::diiassari, "Voice: Podcast Clean" },
            { E::presoori, "Vocal: Podcast and Voice-Over" },
            { E::limitteri, "Voice: Podcast Broadcast Safe", { { "out_gain", -1.2f } } } } },
        { "Voice: Monster in a Cavern", "vocal",
          {
            { E::peikko, "Voice: Monster in the Radio Play" },
            { E::dissari, "Vocal: Warm Tube Edge" },
            { E::riiverbi, "Cinematic: Dark Cavern", { { "out_gain", -0.8f } } } } },
        { "Drums: Punch and Glue", "drums",
          {
            { E::iikuu, "Drums: Bus Polish" },
            { E::presoori, "Drums: Bus Glue" },
            { E::nakkimuki, "Drums: Thick Kit" },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "out_gain", -3.9f } } } } },
        { "Drums: Crushed Beside the Kit", "drums",
          {
            { E::moltibandi, "Drums: Parallel Crush" },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", 0.1f } } } } },
        { "Drums: Dusty Break", "drums",
          {
            { E::bittikrassari, "Sampler: Dusty Breaks" },
            { E::loyly, "Drums: Break From a Tired Record" },
            { E::presoori, "Drums: Break, Crunchy", { { "out_gain", 1.1f } } } } },
        { "Kick: Chest and Click", "kick",
          {
            { E::iikuu, "Drums: Kick, Click and Thump" },
            { E::nakkimuki, "Kick: Thin Sample, Real Chest", { { "out_gain", -1.0f } } } } },
        { "Snare: Crack Into a Plate", "snare",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::nakkimuki, "Snare: Fat Backbeat" },
            { E::riiverbi, "Drums: Snare Plate", { { "out_gain", -1.6f } } } } },
        { "Bass: Solid on Every Speaker", "bass",
          {
            { E::iikuu, "Start Here: Bass, Solid on Every Speaker" },
            { E::presoori, "Bass: Even Notes" },
            { E::dissari, "Start Here: Bass, Heard on a Phone", { { "out_gain", 0.6f } } } } },
        { "Bass: Tubes From End to End", "bass",
          {
            { E::hella, "Bass: Finger, Round at the Bottom", { { "level", -2.9f } } },
            { E::presoori, "Bass: Tube Opto, Round and Even" } } },
        { "Bass: 808, Big and Safe", "bass",
          {
            { E::nakkimuki, "Kick: 808 Sausage" },
            { E::dissari, "Bass: 808, Edge Without Losing the Sub" },
            { E::limitteri, "Bass: 808 Ceiling", { { "out_gain", -3.9f } } } } },
        { "Guitar: Eighties Clean", "guitar",
          {
            { E::presoori, "Guitar: Clean Funk Snap" },
            { E::chorus, "Guitar: Clean 80s Arpeggio" },
            { E::diilei, "Guitar: Analog Ping-Pong" },
            { E::riiverbi, "Guitar: Clean Electric, Plate Glow", { { "out_gain", 0.2f } } } } },
        { "Guitar: Lead in the Arena", "guitar",
          {
            { E::dissari, "Amp: British Stack, Lead" },
            { E::diilei, "Rock: Arena Guitar" },
            { E::riiverbi, "Guitar: Solo in the Arena", { { "out_gain", 0.9f } } } } },
        { "Guitar: Into the Mist", "guitar",
          {
            { E::diilei, "Guitar: Ethereal, Dotted Glow" },
            { E::riiverbi, "Guitar: Ethereal, Volume Swell Sky", { { "out_gain", -1.7f } } } } },
        // With Majakka (D165).
        { "Guitar: Brown Amp After Midnight", "guitar",
          {
            { E::loyly, "Guitar: Clean Amp Glow" },
            { E::majakka, "Start Here: Guitar, Brown Amp Swirl" },
            { E::riiverbi, "Guitar: Clean Electric, Plate Glow", { { "out_gain", 0.6f } } } } },
        { "Keys: Stage Piano, Side to Side", "keys",
          {
            { E::presoori, "Keys: Piano, Gentle" },
            { E::majakka, "Start Here: Keys, Stage Piano Side to Side" },
            { E::riiverbi, "Keys: Rhodes Room", { { "out_gain", -1.1f } } } } },
        { "Synth: Pad Around the Lighthouse", "pad",
          {
            { E::chorus, "Synth: Pad, Slow Ocean" },
            { E::majakka, "Ambient: One Turn in Ten Seconds" },
            { E::riiverbi, "Synth: Ethereal Pad, Northern Lights", { { "out_gain", -1.2f } } } } },
        { "Acoustic: Singer and Guitar", "guitar",
          {
            { E::iikuu, "Guitar: Acoustic, Strum Sparkle" },
            { E::presoori, "Guitar: Acoustic, Smooth Strum" },
            { E::riiverbi, "Folk: Wooden Cabin", { { "out_gain", 0.4f } } } } },
        { "Keys: Warm Electric Piano", "keys",
          {
            { E::feisseri, "Keys: Electric Piano Classic" },
            { E::loyly, "Keys: Electric Piano Tape" },
            { E::riiverbi, "Keys: Rhodes Room", { { "out_gain", -0.7f } } } } },
        { "Keys: Piano in the Clouds", "keys",
          {
            { E::iikuu, "Keys: Piano, Clear" },
            { E::diilei, "Keys: Ethereal, Piano Ripples" },
            { E::riiverbi, "Keys: Ethereal, Piano in the Clouds", { { "out_gain", -0.8f } } } } },
        { "Synth: Supersaw, Wide and Finished", "pad",
          {
            { E::iikuu, "Synth: Supersaw, De-Fizz" },
            { E::chorus, "Synth: Supersaw Spread" },
            { E::moltibandi, "Synth: Supersaw, Dense" },
            { E::riiverbi, "Electronic: Trance Lead Space", { { "out_gain", -0.9f } } } } },
        { "Synth: Pad Without an End", "pad",
          {
            { E::chorus, "Synth: Pad, Slow Ocean" },
            { E::diilei, "Synth: Ethereal Pad, Endless Drift" },
            { E::riiverbi, "Synth: Ethereal Pad, Northern Lights", { { "out_gain", -2.9f } } } } },
        { "Strings: Section in a Hall", "pad",
          {
            { E::chorus, "Strings: From Quartet to Section" },
            { E::iikuu, "Strings: Silky" },
            { E::riiverbi, "Strings: Big Hall", { { "out_gain", 0.6f } } } } },
        { "Send: Delay Into Reverb", "vocal",
          {
            { E::diilei, "Send: Vocal Delay, Echo Only" },
            { E::riiverbi, "Vocal: Dark Chamber" } }, "only the echoes are heard" },
        { "Mix Bus: Two Old Racks", "fullmix",
          {
            { E::hella, "Mix Bus: The Old Low Trick, Gently" },
            { E::presoori, "Mix Bus: Console Bus Glue" } } },
        { "Mix Bus: Two-Step Glue", "fullmix",
          {
            { E::presoori, "Mix Bus: Classic Glue", { { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 30.0f }, { "saturation", 0.0f }, { "makeup", -0.9f } } },
            { E::loyly, "Mix Bus: Console Sum", { { "warmth", 30.0f }, { "bias", 25.0f }, { "body", 30.0f }, { "tone", 0.0f }, { "out_gain", -0.5f } } } } },
        { "Mix Bus: Open and Finished", "fullmix",
          {
            { E::iikuu, "Mix Bus: Gentle Smile" },
            { E::presoori, "Mix Bus: Vari-Mu Warmth", { { "saturation", 15.0f } } },
            { E::loyly, "Mix Bus: Tape Machine", { { "out_gain", -1.1f } } } } },
        { "Master: Streaming", "fullmix",
          {
            { E::iikuu, "Master: Final Air" },
            { E::presoori, "Mix Bus: Transparent Control" },
            { E::limitteri, "Master: Streaming Safe -1 dBTP" } }, "a master is louder than its mix" },
        { "Master: Loud Club", "fullmix",
          {
            { E::moltibandi, "Master: Loud and Dense" },
            { E::limitteri, "Master: Club, Hard and Loud" } }, "a master is louder than its mix" },
        { "Fix: Noisy, Boomy Recording", "vocal",
          {
            { E::iikuu, "Fix: Rumble and Hiss" },
            { E::moltibandi, "Vocal: Tame Boomy Lows" } } },
        { "FX: Riser Into the Drop", "pad",
          {
            { E::flainsari, "FX: Riser, Four Bars to the Drop" },
            { E::diilei, "FX: Ethereal, Lift Off" },
            { E::riiverbi, "FX: Ethereal, Transition Into Nothing", { { "out_gain", -2.8f } } } } },
        { "FX: Old Radio in the Next Room", "fullmix",
          {
            { E::iikuu, "FX: Old Radio", { { "autogain", 1.0f } } },
            { E::loyly, "FX: Gramophone" },
            { E::riiverbi, "Basic: Small Room", { { "out_gain", 3.1f } } } }, "a radio has no lows, so a mix that lives on its lows gets quieter and a light one louder" },
        { "Pop: Radio Vocal, Full Chain", "vocal",
          {
            { E::iikuu, "Vocal: Tame Mud (Dynamic)" },
            { E::diiassari, "Vocal: Female Pop Air" },
            { E::presoori, "Vocal: Catch the Peaks" },
            { E::presoori, "Vocal: Leveler" },
            { E::nakkimuki, "Vocal: Upfront" },
            { E::iikuu, "Vocal: Airy Pop" },
            { E::diilei, "Pop: Radio Lead Vocal" },
            { E::riiverbi, "Vocal: Pop Plate, Out of the Way", { { "out_gain", 0.7f } } } } },
        { "Hip-Hop: Rap, Locked and Loud", "vocal",
          {
            { E::iikuu, "Vocal: Rap Upfront" },
            { E::diiassari, "Vocal: Male Rap" },
            { E::presoori, "Vocal: Rap, Locked In" },
            { E::riiverbi, "Vocal: Rap, Barely There", { { "out_gain", 0.2f } } } } },
        { "Hip-Hop: Trap Vocal", "vocal",
          {
            { E::presoori, "Vocal: Rap, Locked In" },
            { E::peikko, "Vocal: Gently in Tune" },
            { E::diilei, "Vocal: Trap, Triplet Echo" },
            { E::riiverbi, "Hip-Hop: Trap Vocal Space", { { "out_gain", -0.3f } } } } },
        { "Hip-Hop: Mumble Rap, Ready to Record", "vocal",
          {
            { E::viritys, "Start Here: Vocal, Mumble Rap" },
            { E::diiassari, "Vocal: Male Rap" },
            { E::presoori, "Vocal: Rap, Locked In" },
            { E::diilei, "Vocal: Trap, Triplet Echo" },
            { E::riiverbi, "Hip-Hop: Trap Vocal Space", { { "out_gain", 0.0f } } } } },
        { "Hip-Hop: Mumble Rap, Lost in the Haze", "vocal",
          {
            { E::viritys, "Hip-Hop: Mumble, Half Asleep" },
            { E::presoori, "Vocal: Rap, Locked In" },
            { E::dissari, "Vocal: Warm Tube Edge" },
            { E::diilei, "Vocal: Ethereal, Octave Angels" },
            { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "out_gain", 0.0f } } } } },
        { "Pop: Tuned Hook, Radio Tight", "vocal",
          {
            { E::viritys, "Start Here: Vocal, Radio Tight" },
            { E::iikuu, "Vocal: Clean and Present" },
            { E::diiassari, "Start Here: Vocal, Everyday S" },
            { E::presoori, "Vocal: Upfront Pop" },
            { E::riiverbi, "Vocal: Pop Plate, Out of the Way", { { "out_gain", 1.2f } } } } },
        { "Vocal: One Singer, Whole Choir", "vocal",
          {
            { E::viritys, "Vocal: Backing Singers From One Take" },
            { E::chorus, "Vocal: Backing Stack" },
            { E::riiverbi, "Vocal: Backing Choir", { { "out_gain", 0.0f } } } } },
        { "Hip-Hop: Boom Bap Loop", "drums",
          {
            { E::bittikrassari, "Hip-Hop: Boom Bap Sampler Glue" },
            { E::presoori, "Hip-Hop: Boom Bap Knock", { { "punch", 0.0f }, { "makeup", 0.0f } } },
            { E::loyly, "Drums: Boom Bap Dust", { { "out_gain", -2.1f } } } } },
        { "R&B: Silky Lead", "vocal",
          {
            { E::presoori, "Vocal: R&B Silky" },
            { E::chorus, "Vocal: R&B Silk" },
            { E::diilei, "R&B: Silky Lead" },
            { E::riiverbi, "R&B: Velvet Plate" } } },
        { "Soul: Vintage Voice", "vocal",
          {
            { E::loyly, "Vocal: Soul Record" },
            { E::diilei, "Vocal: Soul Tape Echo" },
            { E::riiverbi, "Vocal: Soul Chamber", { { "out_gain", -0.5f } } } } },
        { "Funk: Clavinet in the Pocket", "keys",
          {
            { E::feisseri, "Funk: Clavinet Chatter" },
            { E::presoori, "Funk: Pocket", { { "out_gain", -0.9f } } } } },
        { "Rock: Drum Room", "drums",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", 0.2f } } } } },
        { "Rock: Wall of Guitars", "guitar",
          {
            { E::dissari, "Amp: British Stack, Rhythm" },
            { E::chorus, "Guitar: Hard Left, Hard Right" },
            { E::presoori, "Rock: Wall of Guitars", { { "out_gain", 0.9f } } } } },
        { "Metal: Tight Rhythm", "guitar",
          {
            { E::dissari, "Metal: Tight Rhythm" },
            { E::moltibandi, "Guitar: Palm Mute Control" },
            { E::iikuu, "Guitar: Heavy, Tight Rhythm", { { "out_gain", 2.6f } } } } },
        { "Country: Telecaster Twang", "guitar",
          {
            { E::presoori, "Guitar: Clean Funk Snap" },
            { E::diilei, "Country: Telecaster Twang" },
            { E::riiverbi, "Guitar: Spring-Style Plate", { { "out_gain", -0.1f } } } } },
        { "Shoegaze: Wall of Blur", "guitar",
          {
            { E::dissari, "Indie: Fuzz Jangle" },
            { E::chorus, "Shoegaze: Swimming" },
            { E::diilei, "Shoegaze: Blurred Wall" },
            { E::riiverbi, "Shoegaze: Wash", { { "out_gain", -2.7f } } } } },
        { "Psychedelic: Melting Tape", "guitar",
          {
            { E::flainsari, "Psychedelic: Melting Tape" },
            { E::feisseri, "Psychedelic: 60s Studio Sweep" },
            { E::riiverbi, "Basic: Warm Chamber", { { "out_gain", 0.3f } } } } },
        { "Jazz: Late Club", "keys",
          {
            { E::loyly, "Jazz: Club Record" },
            { E::riiverbi, "Jazz: Small Club" } } },
        { "Cinematic: Vast Landscape", "pad",
          {
            { E::peikko, "Cinematic: Mountain Wakes Up" },
            { E::diilei, "Ambient: Long Wash" },
            { E::riiverbi, "Cinematic: Vast Landscape", { { "out_gain", -2.2f } } } } },
        { "Reggae: Dub Throw", "keys",
          {
            { E::diilei, "Reggae: Classic Dub Throw" },
            { E::feisseri, "Reggae: Dub Skank" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "out_gain", -0.9f } } } } },
        { "Electronic: Synthwave Poly", "pad",
          {
            { E::chorus, "Electronic: Synthwave Poly" },
            { E::loyly, "Electronic: Synthwave VHS Tape" },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "out_gain", -0.4f } } } } },
        { "House: Deep Chords", "keys",
          {
            { E::chorus, "Electronic: Deep House Chords" },
            { E::diilei, "Electronic: Deep House Chords" },
            { E::riiverbi, "Electronic: Deep House Chords", { { "out_gain", -0.3f } } } } },
        { "House: Pumping Loop", "fullmix",
          {
            { E::suodatin, "House: Pump Without a Compressor" },
            { E::presoori, "Electronic: House Groove", { { "out_gain", 0.5f } } } } },
        { "Techno: Rumble From a Kick", "kick",
          {
            { E::riiverbi, "Electronic: Techno Warehouse" },
            { E::dissari, "Electronic: Techno Rumble Drive" },
            { E::suodatin, "Techno: Rumble Carver" },
            { E::presoori, "Electronic: Techno Rumble", { { "out_gain", -1.9f } } } } },
        { "Techno: Acid Line", "bass",
          {
            { E::suodatin, "Techno: Acid Squelch" },
            { E::dissari, "Synth: Acid Squelch" },
            { E::diilei, "Electronic: Techno Stab", { { "out_gain", -0.8f } } } } },
        { "Trance: Lead to the Horizon", "pad",
          {
            { E::iikuu, "Trance: Lead Air" },
            { E::diilei, "Electronic: Trance Lead" },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "out_gain", -0.4f } } } } },
        { "Trance: Gated Pad", "pad",
          {
            { E::suodatin, "Trance: Ready-Made Gate" },
            { E::riiverbi, "Synth: Pad, Huge Wash", { { "out_gain", -1.0f } } } } },
        { "Drum and Bass: Reese With Teeth", "bass",
          {
            { E::chorus, "Electronic: Drum and Bass Reese" },
            { E::dissari, "Synth: Reese, Solid Sub and Teeth" },
            { E::suodatin, "Drum and Bass: Reese Growl", { { "out_gain", 1.0f } } } } },
        // Drum and bass basses: the first ones give a line weight and character, the Solo ones turn it into the lead (D174).
        // What moves or spreads has Focus above the sub, so the bottom stays clean and in the middle.
        { "Drum and Bass: Bass, Sub With Bite", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 2.5f } } },
            { E::dissari, "Start Here: Bass, Growl With a Clean Bottom", { { "tone", 25.0f }, { "postlp", 9000.0f } } },
            { E::iikuu, "Bass: Synth Growl", { { "b3gain", 5.0f }, { "b4gain", 4.0f } } },
            { E::presoori, "Bass: Synth, Solid Wall", { { "ratio", 4.0f }, { "out_gain", -0.3f } } } } },
        { "Drum and Bass: Bass, Warm Roller", "bass_dnb",
          {
            { E::loyly, "Bass: Tape Saturated", { { "grain", 0.0f } } },
            { E::nakkimuki, "Bass: Reese Grease", { { "fat", 45.0f }, { "grease", 45.0f }, { "mid", 170.0f } } },
            { E::presoori, "Bass: Even Notes", { { "out_gain", -0.8f } } } } },
        { "Drum and Bass: Bass, Liquid and Round", "bass_dnb",
          {
            { E::hella, "Start Here: Bass, Deep and Clear" },
            { E::presoori, "Bass: Tube Opto, Round and Even" },
            { E::chorus, "Bass: Solid Low, Wide Top", { { "level", 60.0f }, { "depth", 35.0f }, { "out_gain", 0.2f } } } } },
        { "Drum and Bass: Bass, Reese Wide on Top", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "presence", 45.0f } } },
            { E::feisseri, "Drum and Bass: Reese Motion", { { "sync", 1.0f }, { "note", 15.0f }, { "stereo", 60.0f }, { "focus", 1.0f }, { "focus_low", 150.0f } } },
            { E::chorus, "Electronic: Drum and Bass Reese", { { "lowcut", 200.0f }, { "focus", 1.0f }, { "focus_low", 150.0f } } },
            { E::moltibandi, "Bass: Growl Forward" },
            { E::limitteri, "Bass: 808 Ceiling", { { "gain", 2.0f }, { "out_gain", -3.4f } } } } },
        { "Drum and Bass: Bass, Heard on a Phone", "bass_dnb",
          {
            { E::takakontti, "Start Here: Bass, Heard on a Phone" },
            { E::dissari, "Start Here: Bass, Heard on a Phone", { { "drive", 16.0f } } },
            { E::iikuu, "Bass: Synth Growl" },
            { E::moltibandi, "Bass: Growl Forward" },
            { E::limitteri, "Bass: 808 Ceiling", { { "gain", 2.0f }, { "out_gain", -3.0f } } } } },
        { "Drum and Bass: Bass, Dancefloor Wall", "bass_dnb",
          {
            { E::nakkimuki, "Start Here: Bass, From Thin to Huge", { { "fat", 70.0f } } },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::dissari, "Start Here: Bass, Growl With a Clean Bottom", { { "drive", 14.0f } } },
            { E::limitteri, "Bass: 808 Ceiling", { { "out_gain", -2.4f } } } } },
        { "Drum and Bass: Solo Bass, Talking Machine", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::dissari, "Synth: Reese, Solid Sub and Teeth", { { "drive", 18.0f } } },
            { E::suodatin, "Dubstep: Talking Wobble", { { "lfonote", 9.0f }, { "resonance", 70.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::moltibandi, "FX: Over the Top", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 120.0f }, { "out_gain", 0.9f } } } } },
        { "Drum and Bass: Solo Bass, Metal Throat", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::dissari, "Start Here: Synth, Folded Metal", { { "cleanlow", 130.0f } } },
            { E::feisseri, "Dubstep: Growl Movement", { { "note", 9.0f }, { "stages", 5.0f }, { "stereo", 40.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::suodatin, "FX: Vowel Sequencer", { { "seqnote", 3.0f }, { "seqglide", 35.0f }, { "mix", 75.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::moltibandi, "FX: Over the Top", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::limitteri, "Bass: 808 Ceiling", { { "out_gain", -3.1f } } } } },
        { "Drum and Bass: Solo Bass, Foghorn at the Harbor", "bass_dnb",
          {
            { E::nakkimuki, "Start Here: Bass, From Thin to Huge" },
            { E::dissari, "Bass: Growl", { { "drive", 26.0f }, { "cleanlow", 110.0f }, { "mix", 100.0f } } },
            { E::suodatin, "Bass: Grit Snarl", { { "cutoff", 900.0f }, { "lfodepth", 65.0f }, { "lfosync", 1.0f }, { "lfonote", 12.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::riiverbi, "Electronic: Dubstep Impact", { { "mode", 1.0f }, { "level", 30.0f }, { "out_gain", -1.1f } } } } },
        { "Drum and Bass: Solo Bass, Jump-Up Bounce", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::dissari, "Dubstep: Wobble Grit", { { "drive", 24.0f }, { "cleanlow", 120.0f } } },
            { E::suodatin, "Dubstep: Wobble 1/8", { { "lfonote", 8.0f }, { "cutoff", 700.0f }, { "lfodepth", 75.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::limitteri, "Bass: 808 Ceiling", { { "gain", 2.0f }, { "out_gain", -0.8f } } } } },
        { "Drum and Bass: Solo Bass, Cut to Pieces", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::dissari, "Synth: Reese, Solid Sub and Teeth" },
            { E::bittikrassari, "Start Here: Drums, Stutter on the Last Beat", { { "bits", 8.0f }, { "rate", 16000.0f }, { "beat", 1.0f }, { "beatwhen", 1.0f }, { "beatslice", 3.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::flainsari, "Electronic: Electro Robot Comb", { { "stereo", 30.0f }, { "focus", 1.0f }, { "focus_low", 150.0f } } },
            { E::moltibandi, "FX: Over the Top", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::limitteri, "Bass: 808 Ceiling", { { "gain", 2.0f }, { "out_gain", -0.7f } } } } },
        { "Drum and Bass: Solo Bass, Reese That Never Lands", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::chorus, "Electronic: Drum and Bass Reese", { { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::dissari, "Synth: Reese, Solid Sub and Teeth", { { "drive", 20.0f } } },
            { E::feisseri, "Classic: Barber Pole, Down", { { "stages", 5.0f }, { "rate", 0.35f }, { "feedback", 75.0f }, { "stereo", 40.0f }, { "focus", 1.0f }, { "focus_low", 150.0f } } },
            { E::suodatin, "Drum and Bass: Reese Growl", { { "lfodepth", 60.0f }, { "lforate", 0.6f }, { "lfostereo", 40.0f }, { "cutoff", 1200.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::limitteri, "Bass: 808 Ceiling", { { "gain", 2.0f }, { "out_gain", -1.8f } } } } },
        { "Drum and Bass: Solo Bass, Robot Two Octaves Up", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::peikko, "Bass: Octave Up for Small Speakers", { { "pitch", 24.0f }, { "mix", 60.0f }, { "focus", 1.0f }, { "focus_low", 110.0f } } },
            { E::dissari, "Synth: Reese, Solid Sub and Teeth", { { "drive", 16.0f } } },
            { E::suodatin, "FX: Metallic Comb Sweep", { { "lfosync", 1.0f }, { "lfonote", 12.0f }, { "resonance", 70.0f }, { "lfodepth", 85.0f }, { "mix", 75.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 120.0f } } },
            { E::limitteri, "Bass: 808 Ceiling", { { "gain", 2.0f }, { "out_gain", -2.1f } } } } },
        { "Drum and Bass: Solo Bass, Siren in the Breakdown", "bass_dnb",
          {
            { E::takakontti, "Drum and Bass: Sub With an Edge", { { "boost", 1.0f } } },
            { E::dissari, "Start Here: Bass, Growl With a Clean Bottom", { { "drive", 22.0f } } },
            { E::suodatin, "Dubstep: Talking Wobble", { { "lfonote", 12.0f }, { "lfodepth", 85.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "autogain", 0.0f }, { "mix", 85.0f }, { "midthr", -16.0f }, { "highthr", -23.0f }, { "focus", 1.0f }, { "focus_low", 130.0f } } },
            { E::diilei, "Vocal: Megaphone Throw", { { "note", 7.0f }, { "pingpong", 1.0f }, { "tone", 3500.0f }, { "lowcut", 500.0f }, { "level", 35.0f } } },
            { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "lowcut", 350.0f }, { "duck", 40.0f }, { "out_gain", -0.2f } } } } },
        { "Dubstep: Wobble With Teeth", "bass",
          {
            { E::suodatin, "Dubstep: Wobble 1/8" },
            { E::dissari, "Dubstep: Wobble Grit" },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "out_gain", -0.3f } } } } },
        { "Ambient: Frozen Lake", "pad",
          {
            { E::loyly, "Synth: Pad Cassette" },
            { E::diilei, "Ambient: Frozen Lake" },
            { E::riiverbi, "Ambient: Ethereal, Four Times the Distance", { { "out_gain", -1.4f } } } } },
        { "Lo-Fi: Study Beat", "fullmix",
          {
            { E::bittikrassari, "Lo-Fi: Hip-Hop Tape and Bits" },
            { E::loyly, "Lo-Fi: Hip-Hop Dusty Vinyl" },
            { E::suodatin, "Hip-Hop: Dusty Sample Low-Pass" } } },
        { "Kick: Pop, Round and Clear", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::presoori, "Drums: Kick, More Click" },
            { E::nakkimuki, "Kick: Four-on-the-Floor Punch", { { "out_gain", -1.8f } } } } },
        { "Kick: Hip-Hop, Boom Bap Knock", "kick_machine",
          {
            { E::bittikrassari, "Sampler: 12-Bit Drum Machine" },
            { E::iikuu, "Drums: Kick Punch" },
            { E::nakkimuki, "Drums: Hip-Hop Knock", { { "out_gain", -0.3f } } } } },
        { "Kick: Trap, 808 That Fills the Room", "kick_machine",
          {
            { E::nakkimuki, "Kick: 808 Sausage" },
            { E::dissari, "Hip-Hop: 808 Tube Heat" },
            { E::limitteri, "Hip-Hop: Trap 808 Safe Loud", { { "out_gain", -8.5f } } } } },
        { "Kick: Rock, Beater in Front", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Click and Thump" },
            { E::presoori, "Drums: Kick, More Click" },
            { E::nakkimuki, "Kick: Rock Beater Click" },
            { E::riiverbi, "Drums: Kick, Short Thump Room", { { "out_gain", -2.3f } } } } },
        { "Kick: Metal, Every Double Hit Counts", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Metal Click" },
            { E::nakkimuki, "Kick: Metal Double Kick" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "out_gain", -6.1f } } } } },
        { "Kick: Funk, Dry and Tight", "kick_live",
          {
            { E::presoori, "Funk: Pocket" },
            { E::loyly, "Drums: Transformer Thump", { { "out_gain", -3.6f } } } } },
        { "Kick: Jazz, Soft and Open", "kick_live",
          {
            { E::presoori, "Jazz: Barely There" },
            { E::loyly, "Drums: Console Punch" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "out_gain", -1.8f } } } } },
        { "Kick: Reggae, Deep and Round", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Deep 808" },
            { E::presoori, "Reggae: Riddim Bounce" },
            { E::loyly, "Drums: Transformer Thump", { { "out_gain", -2.9f } } } } },
        { "Kick: House, Four to the Floor", "kick_machine",
          {
            { E::suodatin, "Drums: Kick Tightener" },
            { E::nakkimuki, "Kick: Four-on-the-Floor Punch" },
            { E::presoori, "Electronic: House Groove", { { "out_gain", -1.5f } } } } },
        { "Kick: Techno, Dirty and Heavy", "kick_machine",
          {
            { E::dissari, "Techno: Distorted Kick" },
            { E::nakkimuki, "Drums: Techno Loop Weight" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "out_gain", -5.8f } } } } },
        { "Kick: Drum and Bass, Short and Hard", "kick_machine",
          {
            { E::suodatin, "Drums: Kick Tightener" },
            { E::presoori, "Electronic: Drum and Bass Snap" },
            { E::dissari, "Drums: Kick Saturation", { { "out_gain", -1.1f } } } } },
        { "Kick: Lo-Fi, Soft Thud", "kick_machine",
          {
            { E::nakkimuki, "Kick: Lo-Fi Soft Thud" },
            { E::bittikrassari, "Sampler: 40k Hip-Hop Classic" },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", -1.4f } } } } },
        { "Snare: Pop, Bright With a Plate", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Drums: Snare Plate", { { "out_gain", -0.9f } } } } },
        { "Snare: Hip-Hop, Dusty Crack", "snare_machine",
          {
            { E::bittikrassari, "Drums: Crunchy Snare" },
            { E::presoori, "Hip-Hop: Boom Bap Knock", { { "punch", 0.0f }, { "makeup", 0.0f } } },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "out_gain", -2.3f } } } } },
        { "Snare: Trap, Clap Snap", "snare_machine",
          {
            { E::nakkimuki, "Snare: Trap Clap Snap" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "out_gain", -0.2f } } } } },
        { "Snare: Rock, Fat and Loud", "snare_live",
          {
            { E::presoori, "Drums: Snare, Fat Tail" },
            { E::nakkimuki, "Snare: Fat Backbeat" },
            { E::riiverbi, "Drums: Live Kit Room", { { "out_gain", -0.5f } } } } },
        { "Snare: Metal, Cuts Through the Wall", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Remove Ring" },
            { E::peikko, "Snare: Tuned Up to Cut Through" },
            { E::dissari, "Drums: Snare Crack" },
            { E::riiverbi, "Drums: Gated-Style Snare", { { "out_gain", -0.5f } } } } },
        { "Snare: Funk, Vintage and Dry", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::nakkimuki, "Snare: Vintage Funk Fat" },
            { E::loyly, "Drums: Console Punch" },
            { E::limitteri, "Basic: Peak Catcher", { { "out_gain", -2.0f } } } } },
        { "Snare: Jazz, Brushes in the Room", "snare_live",
          {
            { E::presoori, "Jazz: Barely There" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "out_gain", -2.1f } } } } },
        { "Snare: Reggae, Rimshot in Dub", "snare_live",
          {
            { E::nakkimuki, "Snare: Rimshot Bite" },
            { E::diilei, "Drums: Rimshot Dub Spin" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "out_gain", 0.2f } } } } },
        { "Snare: House, Clap in a Room", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: House Clap Room", { { "out_gain", -0.4f } } } } },
        { "Snare: Techno, Warehouse Crack", "snare_machine",
          {
            { E::dissari, "Drums: Snare Crack" },
            { E::suodatin, "Drums: Snare Crack" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "out_gain", -0.3f } } } } },
        { "Snare: Drum and Bass, High and Tight", "snare_machine",
          {
            { E::peikko, "Snare: Tuned Up to Cut Through" },
            { E::presoori, "Electronic: Drum and Bass Snap" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "out_gain", 1.9f } } } } },
        { "Snare: Lo-Fi, Worn and Fat", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Fat Lo-Fi" },
            { E::bittikrassari, "Sampler: Pitched-Down Grit" },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", -2.0f } } } } },
        { "Hats: Pop, Clean Sparkle", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::presoori, "Drums: Hi-Hats, Even", { { "out_gain", 0.1f } } } } },
        { "Hats: Hip-Hop, Old Sampler Shuffle", "hats_machine",
          {
            { E::bittikrassari, "Start Here: Hats, Softer and Older" },
            { E::diilei, "Drums: Hi-Hat Shuffle", { { "out_gain", -0.7f } } } } },
        { "Hats: Trap, Rolls That Cut", "hats_machine",
          {
            { E::bittikrassari, "Drums: Trap Hats Aliasing" },
            { E::nakkimuki, "Hats: Trap Roll Punch", { { "out_gain", 0.2f } } } } },
        { "Hats: Rock, Tamed and Solid", "hats_live",
          {
            { E::diiassari, "Hats: Tamer" },
            { E::presoori, "Drums: Hi-Hats, Even" },
            { E::riiverbi, "Drums: Tight Room", { { "out_gain", -0.2f } } } } },
        { "Hats: Metal, Tight Tick", "hats_live",
          {
            { E::nakkimuki, "Hats: Tight Tick" },
            { E::diiassari, "Hats: Tamer", { { "out_gain", -0.1f } } } } },
        { "Hats: Funk, Sixteenths That Move", "hats_live",
          {
            { E::flainsari, "Electronic: Disco Hi-Hat Swirl" },
            { E::presoori, "Drums: Hi-Hats, Even", { { "out_gain", 0.6f } } } } },
        { "Hats: Jazz, Soft Pedal", "hats_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "out_gain", -1.5f } } } } },
        { "Hats: Reggae, Into the Dub Echo", "hats_live",
          {
            { E::suodatin, "Drums: Hat Filter Dance" },
            { E::diilei, "Reggae: Classic Dub Throw" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "out_gain", 0.6f } } } } },
        { "Hats: House, Off-Beat Shine", "hats_machine",
          {
            { E::flainsari, "Electronic: House Hat Flange" },
            { E::nakkimuki, "Hats: Crispy Sizzle" },
            { E::riiverbi, "Electronic: Short Club Room", { { "out_gain", -0.6f } } } } },
        { "Hats: Techno, Hypnotic Ticks", "hats_machine",
          {
            { E::suodatin, "Drums: Hat Filter Dance" },
            { E::diilei, "Electronic: Minimal Click Echo" },
            { E::riiverbi, "Electronic: Minimal Tech Tick", { { "out_gain", 0.4f } } } } },
        { "Hats: Drum and Bass, Fast and Wide", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::feisseri, "Drums: Hats, Synced Eighth" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "out_gain", 0.4f } } } } },
        { "Hats: Lo-Fi, Dusty and Dark", "hats_machine",
          {
            { E::nakkimuki, "Hats: Dusty Lo-Fi Hats" },
            { E::bittikrassari, "Start Here: Hats, Softer and Older" },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", -1.2f } } } } },
        { "Cymbals: Pop, Smooth Overheads", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::chorus, "Drums: Overheads, Wider", { { "out_gain", 2.1f } } } } },
        { "Cymbals: Hip-Hop, Trashy Sample", "cymbals_machine",
          {
            { E::bittikrassari, "Sampler: 40k Hip-Hop Classic" },
            { E::nakkimuki, "Cymbals: Trashy Crash", { { "out_gain", 0.4f } } } } },
        { "Cymbals: Trap, Dark Crash", "cymbals_machine",
          {
            { E::suodatin, "Hip-Hop: Dusty Sample Low-Pass" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "out_gain", 0.4f } } } } },
        { "Cymbals: Rock, Thick Wash", "cymbals_live",
          {
            { E::nakkimuki, "Cymbals: Thick Wash" },
            { E::moltibandi, "Drums: Overheads, Smooth Crash", { { "out_gain", 0.2f } } } } },
        { "Cymbals: Metal, Chaos Under Control", "cymbals_live",
          {
            { E::diiassari, "Cymbals: Tamer" },
            { E::moltibandi, "Drums: Tame Cymbals" },
            { E::nakkimuki, "Cymbals: Ride Ping", { { "out_gain", -0.4f } } } } },
        { "Cymbals: Funk, Crisp Ride", "cymbals_live",
          {
            { E::nakkimuki, "Cymbals: Ride Ping" },
            { E::presoori, "Drums: Overheads, Gentle", { { "out_gain", 0.5f } } } } },
        { "Cymbals: Jazz, Ride in a Small Club", "cymbals_live",
          {
            { E::presoori, "Jazz: Barely There" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Jazz: Small Club", { { "out_gain", -1.4f } } } } },
        { "Cymbals: Reggae, Splash Into Dub", "cymbals_live",
          {
            { E::diilei, "Reggae: Classic Dub Throw" },
            { E::feisseri, "Reggae: Dub Skank" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "out_gain", -0.7f } } } } },
        { "Cymbals: House, Lift Before the Drop", "cymbals_machine",
          {
            { E::nakkimuki, "Cymbals: Shimmer Lift" },
            { E::flainsari, "Drums: Cymbal Wash" },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "out_gain", -0.3f } } } } },
        { "Cymbals: Techno, Metal Rain", "cymbals_machine",
          {
            { E::suodatin, "Drums: Tuned Down Metal" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "out_gain", -0.9f } } } } },
        { "Cymbals: Drum and Bass, Ride the Break", "cymbals_machine",
          {
            { E::feisseri, "Drums: Overhead Wash" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "out_gain", 2.0f } } } } },
        { "Cymbals: Lo-Fi, Worn Tape", "cymbals_machine",
          {
            { E::bittikrassari, "Lo-Fi: Hip-Hop Tape and Bits" },
            { E::loyly, "Drums: Lo-Fi Loop Wobble", { { "out_gain", 1.3f } } } } },
        { "Cymbals: Ambient, Endless Shimmer", "cymbals_machine",
          {
            { E::diilei, "Ambient: Ethereal, Scattered Stars" },
            { E::riiverbi, "Drums: Hi-Hat Shimmer Tail", { { "out_gain", -0.2f } } } } },
        { "Percussion: Pop, Shine and Width", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::chorus, "Percussion: Two Players" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "out_gain", 0.1f } } } } },
        { "Percussion: Hip-Hop, Sampled and Chunky", "perc_machine",
          {
            { E::bittikrassari, "Hip-Hop: Boom Bap Sampler Glue" },
            { E::presoori, "Hip-Hop: Boom Bap Knock", { { "punch", 0.0f }, { "makeup", 0.0f }, { "out_gain", -1.5f } } } } },
        { "Percussion: Trap, Dark Pops", "perc_machine",
          {
            { E::peikko, "Percussion: Hand Drums Become Toms" },
            { E::diilei, "Percussion: Wide Bounce" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "out_gain", -0.5f } } } } },
        { "Percussion: Rock, Tambourine Up Front", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Drums: Live Kit Room", { { "out_gain", 0.5f } } } } },
        { "Percussion: Metal, War Drums", "perc_live",
          {
            { E::peikko, "Percussion: Hand Drums Become Toms" },
            { E::nakkimuki, "Drums: Rock Room Fat" },
            { E::riiverbi, "Drums: Toms, Thunder" } } },
        { "Percussion: Funk, Congas in the Pocket", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Funk: Pocket" },
            { E::loyly, "Drums: Console Punch" },
            { E::limitteri, "Basic: Peak Catcher", { { "out_gain", -2.7f } } } } },
        { "Percussion: Jazz, Hands in the Room", "perc_live",
          {
            { E::presoori, "Jazz: Barely There" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "out_gain", -1.5f } } } } },
        { "Percussion: Reggae, Dub Bongos", "perc_live",
          {
            { E::diilei, "Percussion: Wide Bounce" },
            { E::feisseri, "Reggae: Dub Skank" },
            { E::riiverbi, "Reggae: Dub Chamber" } } },
        { "Percussion: House, Tribal Loop", "perc_machine",
          {
            { E::iikuu, "Drums: Loop, Make Room for Kick" },
            { E::diilei, "Start Here: Drums, Sixteenth Groove" },
            { E::presoori, "Electronic: House Groove", { { "out_gain", 0.8f } } } } },
        { "Percussion: Techno, Hypnotic Loop", "perc_machine",
          {
            { E::suodatin, "Drums: Envelope Snap", { { "cutoff", 1200.0f }, { "envamount", 50.0f }, { "envsens", 6.0f } } },
            { E::diilei, "Electronic: Dub Techno Haze" },
            { E::riiverbi, "Electronic: Techno Warehouse" },
            { E::limitteri, "Basic: Peak Catcher", { { "out_gain", -0.6f } } } } },
        { "Percussion: Drum and Bass, Jungle Shuffle", "perc_machine",
          {
            { E::bittikrassari, "Sampler: Dusty Breaks" },
            { E::diilei, "Drums: Hi-Hat Shuffle" },
            { E::presoori, "Electronic: Drum and Bass Snap", { { "out_gain", 0.7f } } } } },
        { "Percussion: Lo-Fi, Found on a Tape", "perc_machine",
          {
            { E::bittikrassari, "Drums: Lo-Fi Break" },
            { E::loyly, "Drums: Lo-Fi Loop Wobble", { { "out_gain", -0.5f } } } } },
        { "Percussion: Ambient, Rain on the Lake", "perc_live",
          {
            { E::diilei, "Ambient: Ethereal, Weather Over Water" },
            { E::riiverbi, "Ambient: Ethereal, Four Times the Distance", { { "out_gain", -1.4f } } } } },
        { "Kick: Drum Room Attitude", "kick_live",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", 1.9f } } } } },
        { "Kick: Big Mic Across the Room", "kick_live",
          {
            { E::nakkimuki, "Kick: Rock Beater Click" },
            { E::presoori, "Drums: Room Pump" },
            { E::riiverbi, "Drums: Live Kit Room", { { "out_gain", 2.8f } } } } },
        { "Kick: Heard on a Phone", "kick_machine",
          {
            { E::nakkimuki, "Start Here: Kick, Thump and Click" },
            { E::takakontti, "Metal: Kick Under the Guitars", { { "out_gain", -0.6f } } } } },
        { "Kick: Boot Full of Bass", "kick_machine",
          {
            { E::moltibandi, "Drums: Kick, Tight Sub" },
            { E::takakontti, "Start Here: Bass, Boot Full of Subs" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "out_gain", -6.9f } } } } },
        { "Kick: Tape Pushed Hard", "kick_live",
          {
            { E::presoori, "Drums: Kick, More Click" },
            { E::loyly, "Start Here: Drums, Tape Weight", { { "out_gain", -2.2f } } } } },
        { "Kick: Bigger Drum, Same Beat", "kick_live",
          {
            { E::peikko, "Drums: Same Pitch, Deeper Shells" },
            { E::iikuu, "Drums: Kick Punch" },
            { E::presoori, "Start Here: Drums, Snap and Weight", { { "out_gain", -2.1f } } } } },
        { "Kick: Two Steps Deeper", "kick_machine",
          {
            { E::peikko, "Kick: Two Steps Deeper" },
            { E::nakkimuki, "Kick: Big Lard Thump", { { "out_gain", -0.9f } } } } },
        { "Kick: Long Tail Under the Bar", "kick_machine",
          {
            { E::nakkimuki, "Kick: Long Low Tail" },
            { E::dissari, "Hip-Hop: 808 Tube Heat" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "out_gain", -5.9f } } } } },
        { "Kick: Crunchy Old Sampler", "kick_machine",
          {
            { E::bittikrassari, "Drums: Kick Grit" },
            { E::loyly, "Drums: Transformer Thump", { { "out_gain", -1.6f } } } } },
        { "Kick: Clean Kick, Filthy Room", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Click and Thump" },
            { E::dissari, "Drums: Clean Kick, Filthy Room" },
            { E::riiverbi, "Drums: Ambience Only", { { "out_gain", -0.6f } } } } },
        { "Kick: Festival Hardstyle", "kick_machine",
          {
            { E::dissari, "Electronic: Hardstyle Kick Drive", { { "mix", 45.0f } } },
            { E::presoori, "Electronic: Hardstyle Punch", { { "mix", 60.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "out_gain", -5.6f } } } } },
        { "Kick: Out of the Bass's Way", "kick_live",
          {
            { E::suodatin, "Drums: Kick Tightener" },
            { E::presoori, "Drums: Kick, More Click", { { "out_gain", -1.8f } } } } },
        { "Kick: Slow Hit in a Hall", "kick_machine",
          {
            { E::nakkimuki, "Kick: Big Lard Thump" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "out_gain", -0.3f } } } } },
        { "Kick: Deep and Simple", "kick_live",
          {
            { E::takakontti, "Start Here: Kick, More Weight" },
            { E::presoori, "Drums: Kick, More Click", { { "out_gain", -1.5f } } } } },
        { "Kick: From the Next Room", "kick_machine",
          {
            { E::takakontti, "Techno: Kick From the Next Room" },
            { E::suodatin, "Hip-Hop: Muffled Next Room" },
            { E::riiverbi, "Drums: Tight Room" } } },
        { "Snare: Drum Room Attitude", "snare_live",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", 1.1f } } } } },
        { "Snare: Slammed Room Behind It", "snare_live",
          {
            { E::nakkimuki, "Snare: Weight Under the Crack" },
            { E::presoori, "Drums: Room Pump", { { "mix", 70.0f } } },
            { E::riiverbi, "Drums: Tight Room" },
            { E::limitteri, "Basic: Peak Catcher", { { "gain", 4.0f }, { "out_gain", 0.2f } } } } },
        { "Snare: Big Gated Eighties", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Start Here: Drums, Big Gated Eighties", { { "out_gain", -0.5f } } } } },
        { "Snare: Eighties Ballad", "snare_live",
          {
            { E::nakkimuki, "Snare: Crack and Ring" },
            { E::riiverbi, "Drums: 80s Big Snare" } } },
        { "Snare: Fat Twin Below", "snare_live",
          {
            { E::peikko, "Snare: Fat Twin Below" },
            { E::presoori, "Drums: Snare, Fat Tail", { { "out_gain", 1.4f } } } } },
        { "Snare: Ring Out, Body In", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Remove Ring" },
            { E::moltibandi, "Drums: Snare, More Body" },
            { E::limitteri, "Basic: Peak Catcher", { { "out_gain", 0.9f } } } } },
        { "Snare: Through a Hot Console", "snare_live",
          {
            { E::loyly, "Drums: Console Punch" },
            { E::presoori, "Drums: Snare Crack" },
            { E::dissari, "Drums: Tape Crush", { { "out_gain", -1.8f } } } } },
        { "Snare: Deep Tiled Chamber", "snare_live",
          {
            { E::nakkimuki, "Start Here: Snare, Thick Crack" },
            { E::riiverbi, "Drums: Snare Chamber", { { "out_gain", -0.4f } } } } },
        { "Snare: Echo on Every Hit", "snare_live",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::diilei, "Drums: Snare Dub Hit" },
            { E::riiverbi, "Drums: Snare Plate", { { "out_gain", 0.5f } } } } },
        { "Snare: Blown Little Speaker", "snare_machine",
          {
            { E::dissari, "Lo-Fi: Cheap Speaker" },
            { E::riiverbi, "Drums: Tight Room", { { "out_gain", -1.1f } } } } },
        { "Snare: Clap Splash", "snare_machine",
          {
            { E::nakkimuki, "Snare: Trap Clap Snap" },
            { E::riiverbi, "Drums: Claps, Bright Splash", { { "out_gain", -0.7f } } } } },
        { "Snare: Sucked Backwards", "snare_machine",
          {
            { E::presoori, "Start Here: Drums, Reverse-Like Suck", { { "mix", 60.0f } } },
            { E::riiverbi, "Start Here: Snare, Reversed Rush" },
            { E::limitteri, "Basic: Peak Catcher", { { "gain", 4.0f }, { "out_gain", 0.4f } } } } },
        { "Snare: Slow Hit in a Cathedral", "snare_machine",
          {
            { E::nakkimuki, "Snare: Weight Under the Crack" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "out_gain", 0.8f } } } } },
        { "Hats: Drum Room Attitude", "hats_live",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage" } } },
        { "Hats: Sizzle Without the Stick", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Sizzle" },
            { E::presoori, "Drums: Hi-Hats, Even", { { "out_gain", 1.2f } } } } },
        { "Hats: Sizzle in the Air", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Sizzle", { { "b4gain", -3.0f }, { "b3gain", -5.0f } } },
            { E::riiverbi, "Drums: Hi-Hat Shimmer Tail", { { "out_gain", 0.2f } } } } },
        { "Hats: Pushed Back in the Mix", "hats_live",
          {
            { E::diiassari, "Start Here: Hats, Pushed Way Back" },
            { E::riiverbi, "Drums: Tight Room", { { "out_gain", 3.8f } } } } },
        { "Hats: Clear Tick, No Harshness", "hats_live",
          {
            { E::diiassari, "Hats: Tamer" },
            { E::nakkimuki, "Start Here: Hats, Clear Tick", { { "out_gain", 0.3f } } } } },
        { "Hats: Tape Machine Top", "hats_live",
          {
            { E::presoori, "Drums: Hi-Hats, Even" },
            { E::loyly, "Start Here: Drums, Tape Weight" } } },
        { "Hats: Wider Than the Kit", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::chorus, "Drums: Overheads, Wider", { { "out_gain", 0.6f } } } } },
        { "Hats: Moving Shine", "hats_machine",
          {
            { E::flainsari, "Start Here: Hats, A Little Air" },
            { E::feisseri, "Start Here: Hats, Moving Shine", { { "out_gain", 1.4f } } } } },
        { "Hats: Smaller and Sharper", "hats_machine",
          {
            { E::peikko, "Hats: Smaller and Sharper" },
            { E::nakkimuki, "Hats: Tight Tick", { { "out_gain", -1.2f } } } } },
        { "Hats: Gritty Sizzle", "hats_machine",
          {
            { E::bittikrassari, "Drums: Hi-Hat Sizzle" },
            { E::diiassari, "Hats: Tamer", { { "out_gain", 0.5f } } } } },
        { "Hats: Sixteenths From Eighths", "hats_machine",
          {
            { E::diilei, "Start Here: Drums, Sixteenth Groove" },
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::riiverbi, "Electronic: Short Club Room", { { "out_gain", 0.3f } } } } },
        { "Hats: Dug-Up Record", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::loyly, "Start Here: Drums, Dug-Up Record", { { "out_gain", 1.1f } } } } },
        { "Cymbals: Drum Room Attitude", "cymbals_live",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", 0.8f } } } } },
        { "Cymbals: Sizzle Under Control", "cymbals_live",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle", { { "out_gain", 1.6f } } } } },
        { "Cymbals: Crash That Never Hurts", "cymbals_live",
          {
            { E::diiassari, "Cymbals: Tamer" },
            { E::moltibandi, "Drums: Overheads, Smooth Crash", { { "out_gain", 0.6f } } } } },
        { "Cymbals: Overheads on Tape", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", 1.3f } } } } },
        { "Cymbals: Shimmer to the Rafters", "cymbals_live",
          {
            { E::nakkimuki, "Cymbals: Shimmer Lift" },
            { E::riiverbi, "Drums: Hi-Hat Shimmer Tail" } } },
        { "Cymbals: Ride With a Clear Bell", "cymbals_live",
          {
            { E::nakkimuki, "Cymbals: Ride Ping" },
            { E::moltibandi, "Drums: Tame Cymbals" },
            { E::riiverbi, "Drums: Tight Room", { { "out_gain", -0.9f } } } } },
        { "Cymbals: Airplane Overhead", "cymbals_live",
          {
            { E::flainsari, "Drums: Overhead Airplane" },
            { E::riiverbi, "Drums: Kit in a Hall" } } },
        { "Cymbals: Slow Phase Wash", "cymbals_live",
          {
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::feisseri, "Drums: Overhead Wash" },
            { E::chorus, "Drums: Overheads, Wider", { { "out_gain", 1.7f } } } } },
        { "Cymbals: Trash Can Lid", "cymbals_machine",
          {
            { E::nakkimuki, "Cymbals: Trashy Crash" },
            { E::dissari, "Drums: Room Mic Grit" } } },
        { "Cymbals: Swell Into the Chorus", "cymbals_machine",
          {
            { E::presoori, "Start Here: Drums, Reverse-Like Suck", { { "mix", 70.0f } } },
            { E::riiverbi, "Drums: Kit in a Hall" },
            { E::limitteri, "Basic: Peak Catcher", { { "out_gain", 0.8f } } } } },
        { "Cymbals: Frozen Crash", "cymbals_machine",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::riiverbi, "Start Here: Keys, Frozen Lake", { { "out_gain", 0.9f } } } } },
        { "Percussion: Drum Room Attitude", "perc_live",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", 1.4f } } } } },
        { "Percussion: Toms Like Thunder", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom" },
            { E::riiverbi, "Drums: Toms, Thunder", { { "out_gain", 0.7f } } } } },
        { "Percussion: Shaker in the Pocket", "perc_live",
          {
            { E::diiassari, "Hats: Tamer" },
            { E::presoori, "Funk: Pocket" },
            { E::chorus, "Percussion: Two Players", { { "out_gain", -1.1f } } } } },
        { "Percussion: Tambourine Sparkle", "perc_live",
          {
            { E::flainsari, "Drums: Tambourine Sparkle" },
            { E::riiverbi, "Drums: Percussion, Wooden Room" } } },
        { "Drums: Loop, Garage Band Attitude", "drums",
          {
            { E::bittikrassari, "Sampler: 40k Hip-Hop Classic" },
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", 0.3f } } } } },
        { "Drums: Loop, One Tight Room", "drums",
          {
            { E::moltibandi, "Drums: Glue, Keep the Snap" },
            { E::riiverbi, "Start Here: Drums, One Tight Room" } } },
        { "Drums: Loop, Room Explosion", "drums",
          {
            { E::moltibandi, "Drums: Room Explosion" },
            { E::loyly, "Drums: Console Punch" } } },
        { "Drums: Loop, Greasy Breakbeat", "drums",
          {
            { E::nakkimuki, "Drums: Breakbeat Grease" },
            { E::presoori, "Drums: Break, Crunchy" } } },
        { "Drums: Loop, Hand Drums on Tape", "drums",
          {
            { E::presoori, "Funk: Pocket" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "out_gain", -3.5f } } } } },
        { "Drums: Cinematic, Whole Kit", "drums_cinematic",
          {
            { E::iikuu, "Drums: Bus Polish", { { "b2freq", 58.0f }, { "b2gain", 3.0f }, { "b3freq", 320.0f }, { "b3gain", -2.5f }, { "b4gain", 1.5f }, { "b5gain", 2.0f } } },
            { E::moltibandi, "Drums: Glue, Keep the Snap" },
            { E::nakkimuki, "Drums: Thick Kit", { { "fat", 20.0f }, { "grease", 20.0f }, { "monobass", 0.0f } } },
            { E::takakontti, "Start Here: Drums, Bigger From Below", { { "frequency", 45.0f }, { "boost", 5.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "damping", 6000.0f }, { "decay", 4.5f }, { "predelay", 30.0f }, { "level", 40.0f }, { "lowcut", 80.0f }, { "width", 130.0f }, { "duck", 35.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -2.6f } } } } },
        { "Drums: Pop, Whole Kit", "drums_live",
          {
            { E::iikuu, "Drums: Bus Polish" },
            { E::presoori, "Pop: Shiny and Tight" },
            { E::nakkimuki, "Drums: Thick Kit", { { "fat", 25.0f }, { "grease", 20.0f } } },
            { E::riiverbi, "Pop: K-Pop Glossy Plate", { { "decay", 1.2f }, { "predelay", 15.0f }, { "level", 16.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 1.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: Hip-Hop, Whole Kit", "drums_machine",
          {
            { E::iikuu, "Hip-Hop: Warm Bus", { { "b2gain", 4.0f } } },
            { E::nakkimuki, "Drums: Hip-Hop Knock", { { "fat", 40.0f }, { "lard", 40.0f } } },
            { E::bittikrassari, "Hip-Hop: Boom Bap Sampler Glue", { { "mix", 50.0f } } },
            { E::presoori, "Hip-Hop: Boom Bap Knock", { { "mix", 60.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -2.2f } } } } },
        { "Drums: Trap, Whole Kit", "drums_machine",
          {
            { E::iikuu, "Drums: Bus Polish", { { "b2freq", 45.0f }, { "b2gain", 2.0f }, { "b5gain", 3.0f } } },
            { E::takakontti, "Start Here: Drums, Bigger From Below", { { "frequency", 45.0f }, { "boost", 4.0f } } },
            { E::presoori, "Hip-Hop: Trap Bounce", { { "mix", 60.0f } } },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "level", 14.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Hip-Hop: Trap 808 Safe Loud", { { "gain", 1.0f }, { "out_gain", -3.2f } } } } },
        { "Drums: Rock, Whole Kit", "drums_live",
          {
            { E::iikuu, "Rock: Bus Edge", { { "b2freq", 70.0f }, { "b2gain", 2.0f } } },
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::nakkimuki, "Drums: Rock Room Fat", { { "fat", 25.0f }, { "lard", 20.0f } } },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: Metal, Whole Kit", "drums_live",
          {
            { E::iikuu, "Metal: Mix, Tight", { { "b1freq", 32.0f }, { "b2freq", 70.0f }, { "b2gain", 2.0f } } },
            { E::moltibandi, "Metal: Mix Bus Control", { { "lowamount", 25.0f }, { "lowgain", 1.5f } } },
            { E::presoori, "Metal: Tight and Aggressive", { { "mix", 60.0f } } },
            { E::dissari, "Drums: Parallel Smash", { { "mix", 12.0f } } },
            { E::riiverbi, "Metal: Tight and Huge", { { "level", 14.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -1.7f } } } } },
        { "Drums: Funk, Whole Kit", "drums_live",
          {
            { E::iikuu, "Drums: Bus Polish", { { "b2freq", 100.0f }, { "b3gain", -3.0f } } },
            { E::presoori, "Funk: Pocket" },
            { E::loyly, "Drums: Tape Bus Glue", { { "body", 25.0f } } },
            { E::riiverbi, "Drums: Tight Room", { { "level", 14.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "out_gain", -3.5f } } } } },
        { "Drums: Jazz, Whole Kit", "drums_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f }, { "b3gain", 0.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::loyly, "Soul: 60s Tube Desk", { { "warmth", 35.0f } } },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: Reggae, Whole Kit", "drums_live",
          {
            { E::iikuu, "Hip-Hop: Warm Bus", { { "b2freq", 70.0f }, { "b2gain", 3.5f } } },
            { E::presoori, "Reggae: Riddim Bounce" },
            { E::diilei, "Drums: Rimshot Dub Spin", { { "level", 16.0f }, { "feedback", 40.0f }, { "drive", 20.0f } } },
            { E::riiverbi, "Reggae: Dub Chamber", { { "level", 15.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "out_gain", -2.5f } } } } },
        { "Drums: House, Whole Kit", "drums_machine",
          {
            { E::takakontti, "Start Here: Drums, Bigger From Below", { { "frequency", 55.0f }, { "boost", 3.0f } } },
            { E::presoori, "Electronic: House Groove" },
            { E::loyly, "Drums: Console Punch", { { "warmth", 45.0f } } },
            { E::riiverbi, "Electronic: House Clap Room", { { "level", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: Techno, Whole Kit", "drums_machine",
          {
            { E::moltibandi, "Electronic: Techno Bus Pressure", { { "lowamount", 25.0f }, { "lowgain", 3.0f } } },
            { E::takakontti, "Techno: Kick From the Next Room", { { "boost", 4.0f }, { "presence", 15.0f }, { "level", -1.0f } } },
            { E::nakkimuki, "Drums: Techno Loop Weight", { { "fat", 30.0f }, { "lard", 25.0f } } },
            { E::loyly, "Techno: Warm Console Drive", { { "warmth", 60.0f } } },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "level", 16.0f }, { "duck", 50.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: Drum and Bass, Whole Kit", "drums_live",
          {
            { E::iikuu, "Start Here: Drums, Weight and Snap" },
            { E::presoori, "Electronic: Drum and Bass Snap", { { "mix", 70.0f } } },
            { E::nakkimuki, "Drums: Breakbeat Grease", { { "fat", 25.0f }, { "grease", 35.0f }, { "lard", 20.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "level", 14.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: Lo-Fi, Whole Kit", "drums_live",
          {
            { E::bittikrassari, "Drums: Lo-Fi Drums" },
            { E::loyly, "Drums: Boom Bap Dust", { { "grain", 20.0f }, { "crackle", 12.0f } } },
            { E::presoori, "Hip-Hop: Lo-Fi Squash", { { "mix", 60.0f } } },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "level", 14.0f }, { "early", 100.0f }, { "diffusion", 100.0f } } },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "gain", 0.0f }, { "out_gain", -3.4f } } } } },
        // NiilBongo's kits, one stack for each track of its multitrack layout (D111)
        { "Drums: NiilBongo House 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 1.5f }, { "b3gain", -3.0f }, { "b4gain", 2.0f } } },
            { E::takakontti, "Start Here: Kick, More Weight", { { "boost", 3.0f }, { "frequency", 50.0f }, { "level", -1.5f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.7f } } } } },
        { "Drums: NiilBongo House 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo House 3, Claps and Snaps", "snare_machine",
          {
            { E::nakkimuki, "Snare: Trap Clap Snap", { { "fat", 30.0f }, { "lard", 40.0f } } },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: House Clap Room", { { "level", 24.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "out_gain", 0.3f } } } } },
        { "Drums: NiilBongo House 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "decay", 1.4f }, { "lowcut", 150.0f }, { "out_gain", 0.5f } } } } },
        { "Drums: NiilBongo House 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 8.0f }, { "out_gain", 1.5f } } } } },
        { "Drums: NiilBongo House 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "decay", 1.4f }, { "out_gain", 0.8f } } } } },
        { "Drums: NiilBongo House 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo House 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::diilei, "Electronic: Minimal Click Echo", { { "level", 14.0f }, { "feedback", 25.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "decay", 1.4f }, { "out_gain", -1.0f } } } } },
        { "Drums: NiilBongo Techno 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 2.0f }, { "b3gain", -2.0f } } },
            { E::dissari, "Techno: Distorted Kick", { { "mix", 30.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.5f } } } } },
        { "Drums: NiilBongo Techno 2, Snares", "snare_machine",
          {
            { E::dissari, "Drums: Snare Crack", { { "mix", 50.0f } } },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Techno 3, Claps and Snaps", "snare_machine",
          {
            { E::nakkimuki, "Snare: Trap Clap Snap", { { "fat", 30.0f }, { "lard", 40.0f } } },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 18.0f }, { "out_gain", 0.7f } } } } },
        { "Drums: NiilBongo Techno 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "lowcut", 150.0f }, { "out_gain", 0.8f } } } } },
        { "Drums: NiilBongo Techno 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 7.0f }, { "out_gain", 1.6f } } } } },
        { "Drums: NiilBongo Techno 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 11.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Techno 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diilei, "Electronic: Minimal Click Echo", { { "level", 14.0f }, { "feedback", 25.0f } } },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Techno 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Techno: Warm Console Drive", { { "warmth", 60.0f } } },
            { E::limitteri, "Basic: Peak Catcher" },
            { E::riiverbi, "Electronic: Techno Warehouse", { { "mode", 1.0f }, { "decay", 1.6f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 18.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Trance 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 2.0f }, { "b3gain", -3.0f }, { "b4gain", 2.5f } } },
            { E::nakkimuki, "Kick: Four-on-the-Floor Punch", { { "fat", 35.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.0f } } } } },
        { "Drums: NiilBongo Trance 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.1f } } } } },
        { "Drums: NiilBongo Trance 3, Claps and Snaps", "snare_machine",
          {
            { E::nakkimuki, "Snare: Trap Clap Snap", { { "fat", 30.0f }, { "lard", 40.0f } } },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "out_gain", 0.4f } } } } },
        { "Drums: NiilBongo Trance 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 18.0f }, { "lowcut", 150.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Trance 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 7.0f }, { "out_gain", 0.6f } } } } },
        { "Drums: NiilBongo Trance 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", 0.8f } } } } },
        { "Drums: NiilBongo Trance 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Trance 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::diilei, "Electronic: Trance Pluck Cascade", { { "level", 12.0f }, { "feedback", 25.0f } } },
            { E::riiverbi, "Electronic: Trance Breakdown", { { "mode", 1.0f }, { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo DnB 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 2.0f }, { "b3gain", -3.0f }, { "b4gain", 2.5f } } },
            { E::takakontti, "Start Here: Kick, More Weight", { { "boost", 3.0f }, { "frequency", 52.0f }, { "level", -1.5f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -3.1f } } } } },
        { "Drums: NiilBongo DnB 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Electronic: Drum and Bass Snap", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 12.0f }, { "out_gain", 0.5f } } } } },
        { "Drums: NiilBongo DnB 3, Claps and Snaps", "snare_machine",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo DnB 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "lowcut", 150.0f }, { "out_gain", 2.2f } } } } },
        { "Drums: NiilBongo DnB 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 6.0f }, { "out_gain", 0.6f } } } } },
        { "Drums: NiilBongo DnB 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", 1.1f } } } } },
        { "Drums: NiilBongo DnB 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 12.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo DnB 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::dissari, "Drums: Tape Crush", { { "mix", 25.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.1f } } } } },
        { "Drums: NiilBongo Tech DnB 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 2.0f }, { "b3gain", -4.0f }, { "b4gain", 3.0f } } },
            { E::dissari, "Drums: Kick Saturation", { { "mix", 40.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.5f } } } } },
        { "Drums: NiilBongo Tech DnB 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::dissari, "Drums: Snare Crack", { { "mix", 35.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 11.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Tech DnB 3, Claps and Snaps", "snare_machine",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 14.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Tech DnB 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 14.0f }, { "lowcut", 150.0f }, { "out_gain", 1.0f } } } } },
        { "Drums: NiilBongo Tech DnB 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::nakkimuki, "Hats: Tight Tick" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 5.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Tech DnB 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 9.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Tech DnB 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 11.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Tech DnB 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::dissari, "Drums: Tape Crush", { { "mix", 40.0f } } },
            { E::riiverbi, "Electronic: Drum and Bass Air", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.7f }, { "level", 14.0f }, { "out_gain", -0.5f } } } } },
        { "Drums: NiilBongo Jungle 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 2.0f }, { "b3gain", -2.0f } } },
            { E::loyly, "Drums: Boom Bap Dust", { { "grain", 10.0f }, { "crackle", 0.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.6f } } } } },
        { "Drums: NiilBongo Jungle 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::nakkimuki, "Drums: Breakbeat Grease", { { "fat", 30.0f }, { "grease", 40.0f }, { "lard", 25.0f } } },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 12.0f } } } } },
        { "Drums: NiilBongo Jungle 3, Claps and Snaps", "snare_machine",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Jungle 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "lowcut", 150.0f }, { "out_gain", 2.3f } } } } },
        { "Drums: NiilBongo Jungle 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::bittikrassari, "Start Here: Hats, Softer and Older", { { "mix", 30.0f } } },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 6.0f }, { "out_gain", 3.8f } } } } },
        { "Drums: NiilBongo Jungle 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 11.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Jungle 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.6f } } } } },
        { "Drums: NiilBongo Jungle 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::diilei, "Reggae: Classic Dub Throw", { { "level", 18.0f }, { "feedback", 35.0f } } },
            { E::riiverbi, "Reggae: Dub Chamber", { { "decay", 1.4f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Hip-Hop 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::nakkimuki, "Drums: Hip-Hop Knock", { { "fat", 40.0f }, { "lard", 40.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Hip-Hop 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::bittikrassari, "Drums: Crunchy Snare", { { "mix", 40.0f } } },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Hip-Hop 3, Claps and Snaps", "snare_machine",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Hip-Hop 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "lowcut", 150.0f }, { "out_gain", 1.7f } } } } },
        { "Drums: NiilBongo Hip-Hop 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::bittikrassari, "Start Here: Hats, Softer and Older", { { "mix", 35.0f } } },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 6.0f }, { "out_gain", 4.5f } } } } },
        { "Drums: NiilBongo Hip-Hop 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::loyly, "Drums: Tape Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 11.0f }, { "out_gain", 1.7f } } } } },
        { "Drums: NiilBongo Hip-Hop 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Hip-Hop 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::bittikrassari, "Sampler: 40k Hip-Hop Classic", { { "mix", 60.0f } } },
            { E::riiverbi, "Hip-Hop: Boom Bap Snare Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.0f } } } } },
        { "Drums: NiilBongo Trap 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Deep 808" },
            { E::dissari, "Hip-Hop: 808 Tube Heat", { { "mix", 40.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 1.0f }, { "clip", 2.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Trap 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f } } } } },
        { "Drums: NiilBongo Trap 3, Claps and Snaps", "snare_machine",
          {
            { E::nakkimuki, "Snare: Trap Clap Snap", { { "fat", 40.0f }, { "lard", 40.0f } } },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", 0.1f } } } } },
        { "Drums: NiilBongo Trap 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "lowcut", 150.0f }, { "out_gain", 1.9f } } } } },
        { "Drums: NiilBongo Trap 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::nakkimuki, "Hats: Trap Roll Punch" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 5.0f }, { "out_gain", -0.6f } } } } },
        { "Drums: NiilBongo Trap 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 12.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Trap 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diilei, "Percussion: Wide Bounce", { { "level", 12.0f }, { "feedback", 20.0f } } },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.4f } } } } },
        { "Drums: NiilBongo Trap 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Hip-Hop: Dark Trap Hall", { { "decay", 1.8f }, { "predelay", 25.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "out_gain", -0.9f } } } } },
        { "Drums: NiilBongo Synthwave 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::nakkimuki, "Kick: Four-on-the-Floor Punch", { { "fat", 35.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Synthwave 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Start Here: Drums, Big Gated Eighties", { { "level", 26.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "out_gain", -0.5f } } } } },
        { "Drums: NiilBongo Synthwave 3, Claps and Snaps", "snare_machine",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f } } } } },
        { "Drums: NiilBongo Synthwave 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Start Here: Drums, Big Gated Eighties", { { "level", 24.0f }, { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "out_gain", 1.7f } } } } },
        { "Drums: NiilBongo Synthwave 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 7.0f }, { "out_gain", 1.0f } } } } },
        { "Drums: NiilBongo Synthwave 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::chorus, "Drums: Overheads, Wider" },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", 1.2f } } } } },
        { "Drums: NiilBongo Synthwave 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -1.0f } } } } },
        { "Drums: NiilBongo Synthwave 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Electronic: Synthwave VHS Tape", { { "mix", 35.0f } } },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "decay", 1.8f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "out_gain", 1.0f } } } } },
        { "Drums: NiilBongo Electro 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Deep 808" },
            { E::dissari, "Hip-Hop: 808 Tube Heat", { { "mix", 30.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 1.0f }, { "clip", 2.0f }, { "out_gain", -0.1f } } } } },
        { "Drums: NiilBongo Electro 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 14.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Electro 3, Claps and Snaps", "snare_machine",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 18.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Electro 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 16.0f }, { "lowcut", 150.0f }, { "out_gain", 0.7f } } } } },
        { "Drums: NiilBongo Electro 5, Hats", "hats_machine",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::bittikrassari, "Drums: Hi-Hat Sizzle", { { "mix", 30.0f } } },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 6.0f }, { "out_gain", 1.3f } } } } },
        { "Drums: NiilBongo Electro 6, Cymbals", "cymbals_machine",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 12.0f }, { "out_gain", 0.8f } } } } },
        { "Drums: NiilBongo Electro 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 13.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Electro 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::diilei, "Electronic: Minimal Click Echo", { { "level", 16.0f }, { "feedback", 30.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 0.9f }, { "level", 18.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: NiilBongo Breakbeat 1, Kicks and Subs", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::presoori, "Drums: Kick, More Click" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -3.5f } } } } },
        { "Drums: NiilBongo Breakbeat 2, Snares", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::nakkimuki, "Drums: Breakbeat Grease", { { "fat", 30.0f }, { "grease", 40.0f }, { "lard", 25.0f } } },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 12.0f }, { "out_gain", 0.2f } } } } },
        { "Drums: NiilBongo Breakbeat 3, Claps and Snaps", "snare_live",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo Breakbeat 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "lowcut", 150.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Breakbeat 5, Hats", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 6.0f }, { "out_gain", 0.3f } } } } },
        { "Drums: NiilBongo Breakbeat 6, Cymbals", "cymbals_live",
          {
            { E::diiassari, "Drums: Overheads Sizzle Control" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", 0.1f } } } } },
        { "Drums: NiilBongo Breakbeat 7, Percussion", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Console Punch" },
            { E::limitteri, "Basic: Peak Catcher" },
            { E::riiverbi, "Rock: Garage", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 1, Kicks and Subs", "kick_machine",
          {
            { E::nakkimuki, "Kick: Lo-Fi Soft Thud", { { "fat", 40.0f }, { "lard", 40.0f } } },
            { E::bittikrassari, "Sampler: 40k Hip-Hop Classic", { { "mix", 50.0f } } },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", -0.9f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 2, Snares", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Fat Lo-Fi" },
            { E::bittikrassari, "Sampler: Pitched-Down Grit", { { "mix", 35.0f } } },
            { E::limitteri, "Basic: Peak Catcher" },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 12.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 3, Claps and Snaps", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Fat Lo-Fi" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "lowcut", 150.0f }, { "out_gain", 1.1f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 5, Hats", "hats_machine",
          {
            { E::nakkimuki, "Hats: Dusty Lo-Fi Hats", { { "grease", 30.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 6.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 6, Cymbals", "cymbals_machine",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", 0.8f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 7, Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -0.9f } } } } },
        { "Drums: NiilBongo Lo-fi Chill 8, Hits and Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Lo-Fi Loop Wobble", { { "mix", 45.0f } } },
            { E::riiverbi, "Hip-Hop: Lo-Fi Bedroom", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Pop Rock 1, Kicks and Subs", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 2.0f } } },
            { E::presoori, "Drums: Kick, More Click" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -3.6f } } } } },
        { "Drums: NiilBongo Pop Rock 2, Snares", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::nakkimuki, "Snare: Fat Backbeat", { { "fat", 30.0f }, { "lard", 30.0f } } },
            { E::riiverbi, "Drums: Live Kit Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: NiilBongo Pop Rock 3, Claps and Snaps", "snare_live",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Drums: Live Kit Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Pop Rock 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Drums: Live Kit Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "lowcut", 120.0f }, { "out_gain", 1.3f } } } } },
        { "Drums: NiilBongo Pop Rock 5, Hats", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Live Kit Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 6.0f }, { "out_gain", 1.0f } } } } },
        { "Drums: NiilBongo Pop Rock 6, Cymbals", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Drums: Live Kit Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", 0.7f } } } } },
        { "Drums: NiilBongo Pop Rock 7, Percussion", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Live Kit Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo GM Acoustic 1, Kicks and Subs", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 1.5f }, { "b3gain", -2.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -4.0f } } } } },
        { "Drums: NiilBongo GM Acoustic 2, Snares", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo GM Acoustic 3, Claps and Snaps", "snare_live",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo GM Acoustic 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "lowcut", 120.0f }, { "out_gain", 1.5f } } } } },
        { "Drums: NiilBongo GM Acoustic 5, Hats", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 7.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo GM Acoustic 6, Cymbals", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", 0.7f } } } } },
        { "Drums: NiilBongo GM Acoustic 7, Percussion", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.9f } } } } },
        { "Drums: NiilBongo Metal 1, Kicks and Subs", "kick_live",
          {
            { E::iikuu, "Drums: Kick, Metal Click" },
            { E::nakkimuki, "Kick: Metal Double Kick", { { "fat", 35.0f }, { "lard", 30.0f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.3f } } } } },
        { "Drums: NiilBongo Metal 2, Snares", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Remove Ring" },
            { E::dissari, "Drums: Snare Crack", { { "mix", 35.0f } } },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Metal: Tight and Huge", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", 0.3f } } } } },
        { "Drums: NiilBongo Metal 3, Claps and Snaps", "snare_live",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::chorus, "Drums: Clap Crowd" },
            { E::riiverbi, "Metal: Tight and Huge", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -0.6f } } } } },
        { "Drums: NiilBongo Metal 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Metal: Tight and Huge", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "lowcut", 120.0f }, { "out_gain", 1.9f } } } } },
        { "Drums: NiilBongo Metal 5, Hats", "hats_live",
          {
            { E::nakkimuki, "Hats: Tight Tick" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Metal: Tight and Huge", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 5.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Metal 6, Cymbals", "cymbals_live",
          {
            { E::diiassari, "Cymbals: Tamer" },
            { E::moltibandi, "Drums: Tame Cymbals" },
            { E::riiverbi, "Metal: Tight and Huge", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 8.0f }, { "out_gain", 0.8f } } } } },
        { "Drums: NiilBongo Metal 7, Percussion", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Metal: Tight and Huge", { { "mode", 1.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 11.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo Jazz 1, Kicks", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch", { { "b2gain", 1.5f }, { "b4gain", 1.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::limitteri, "Basic: Peak Catcher" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 8.0f }, { "lowcut", 120.0f }, { "out_gain", -1.9f } } } } },
        { "Drums: NiilBongo Jazz 2, Snares", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack", { { "b3gain", 1.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -2.0f } } } } },
        { "Drums: NiilBongo Jazz 3, Snaps", "snare_live",
          {
            { E::presoori, "Jazz: Barely There" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -4.1f } } } } },
        { "Drums: NiilBongo Jazz 4, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "lowcut", 100.0f }, { "out_gain", -0.5f } } } } },
        { "Drums: NiilBongo Jazz 5, Hats", "hats_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 9.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo Jazz 6, Cymbals", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 11.0f }, { "out_gain", 0.5f } } } } },
        { "Drums: NiilBongo Jazz 7, Percussion", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -2.8f } } } } },
        { "Drums: NiilBongo Jazz 8, Brushes", "snare_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Brush Kit Jazz Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Latin 1, Surdos", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::loyly, "Drums: Transformer Thump" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Latin 2, Congas and Bongos", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.8f } } } } },
        { "Drums: NiilBongo Latin 3, Slaps and Touches", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: NiilBongo Latin 4, Wood", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.0f } } } } },
        { "Drums: NiilBongo Latin 5, Shakers and Scrapers", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 9.0f }, { "out_gain", 1.8f } } } } },
        { "Drums: NiilBongo Latin 6, Bells", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 11.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Latin 7, Timbales", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Funk: Pocket", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -2.4f } } } } },
        { "Drums: NiilBongo Latin 8, Cuicas and Whistle", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::diilei, "Percussion: Wide Bounce", { { "level", 10.0f }, { "feedback", 15.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -0.6f } } } } },
        { "Drums: NiilBongo Afro 1, Low Drums", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::takakontti, "Start Here: Kick, More Weight", { { "boost", 2.0f }, { "frequency", 60.0f }, { "level", -1.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 11.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Afro 2, Djembes and Drums", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 15.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo Afro 3, Slaps and Touches", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 14.0f }, { "out_gain", -1.5f } } } } },
        { "Drums: NiilBongo Afro 4, Wood and Claps", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 15.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Afro 5, Shakers", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 9.0f }, { "out_gain", 2.3f } } } } },
        { "Drums: NiilBongo Afro 6, Bells", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 12.0f }, { "out_gain", -0.1f } } } } },
        { "Drums: NiilBongo Afro 7, Balafons and Log Drums", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 16.0f }, { "out_gain", -0.1f } } } } },
        { "Drums: NiilBongo Afro 8, Talking Drums and Udus", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::chorus, "Percussion: Two Players", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.0f }, { "level", 16.0f }, { "out_gain", 0.2f } } } } },
        { "Drums: NiilBongo Middle Eastern 1, Low Drums", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::loyly, "Drums: Transformer Thump" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 12.0f }, { "out_gain", -0.2f } } } } },
        { "Drums: NiilBongo Middle Eastern 2, Frame Drums and Naqqaras", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 16.0f }, { "out_gain", -2.0f } } } } },
        { "Drums: NiilBongo Middle Eastern 3, Slaps and Touches", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Drums: Snare Crack", { { "mix", 40.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 15.0f }, { "out_gain", -1.9f } } } } },
        { "Drums: NiilBongo Middle Eastern 4, Wood and Claps", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 16.0f }, { "out_gain", -1.6f } } } } },
        { "Drums: NiilBongo Middle Eastern 5, Shakers", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 10.0f }, { "out_gain", 1.2f } } } } },
        { "Drums: NiilBongo Middle Eastern 6, Bells and Zills", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 14.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Middle Eastern 7, Riq", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 15.0f }, { "out_gain", -2.4f } } } } },
        { "Drums: NiilBongo Middle Eastern 8, Davul and Rolls", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.2f }, { "level", 17.0f }, { "out_gain", -2.1f } } } } },
        { "Drums: NiilBongo Indian 1, Low Drums", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::loyly, "Drums: Transformer Thump" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 11.0f } } } } },
        { "Drums: NiilBongo Indian 2, Tablas and Drums", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 15.0f }, { "out_gain", -2.0f } } } } },
        { "Drums: NiilBongo Indian 3, Slaps and Touches", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Drums: Snare Crack", { { "mix", 40.0f } } },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 14.0f }, { "out_gain", -1.9f } } } } },
        { "Drums: NiilBongo Indian 4, Clay and Wood", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 15.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: NiilBongo Indian 5, Shakers", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 9.0f }, { "out_gain", 2.0f } } } } },
        { "Drums: NiilBongo Indian 6, Bells and Manjiras", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 14.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Indian 7, Mridangam", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 15.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Indian 8, Kanjira and Damru", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Drums: Percussion, Wooden Room", { { "lowcut", 150.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 1.1f }, { "level", 16.0f }, { "out_gain", -2.2f } } } } },
        { "Drums: NiilBongo Orchestral 1, Bass Drums", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::loyly, "Drums: Transformer Thump" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 18.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Orchestral 2, Timpani and Concert Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 20.0f }, { "out_gain", -0.5f } } } } },
        { "Drums: NiilBongo Orchestral 3, Snares", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack", { { "b3gain", 1.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 18.0f }, { "out_gain", -2.2f } } } } },
        { "Drums: NiilBongo Orchestral 4, Wood", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 20.0f }, { "out_gain", -2.6f } } } } },
        { "Drums: NiilBongo Orchestral 5, Shakers", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 16.0f }, { "out_gain", 0.7f } } } } },
        { "Drums: NiilBongo Orchestral 6, Cymbals and Gongs", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f } } },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 16.0f }, { "out_gain", 0.5f } } } } },
        { "Drums: NiilBongo Orchestral 7, Tuned Bars and Bells", "perc_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f } } },
            { E::chorus, "Percussion: Two Players", { { "mix", 30.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 20.0f }, { "out_gain", 1.4f } } } } },
        { "Drums: NiilBongo Orchestral 8, Hits and Effects", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.4f }, { "level", 20.0f }, { "out_gain", -3.0f } } } } },
        { "Drums: NiilBongo Foley 1, Low Thumps", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::loyly, "Drums: Transformer Thump" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 10.0f }, { "out_gain", -0.9f } } } } },
        { "Drums: NiilBongo Foley 2, Knocks and Taps", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Drums: Snare Crack", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 14.0f }, { "out_gain", -1.2f } } } } },
        { "Drums: NiilBongo Foley 3, Claps and Snaps", "snare_live",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack", { { "mix", 40.0f } } },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.9f } } } } },
        { "Drums: NiilBongo Foley 4, Wood and Sticks", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -0.8f } } } } },
        { "Drums: NiilBongo Foley 5, Rustles and Shakes", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 9.0f }, { "out_gain", 1.1f } } } } },
        { "Drums: NiilBongo Foley 6, Metal and Glass", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 13.0f }, { "out_gain", -1.0f } } } } },
        { "Drums: NiilBongo Foley 7, Bottle and Rubber Notes", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -0.9f } } } } },
        { "Drums: NiilBongo Foley 8, Effects", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Drums: Tight Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "out_gain", -2.1f } } } } },
        { "Drums: NiilBongo Metal and Bells 1, Low Booms", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch" },
            { E::takakontti, "Start Here: Kick, More Weight", { { "boost", 2.0f }, { "frequency", 50.0f }, { "level", -1.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 16.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Metal and Bells 2, Big Metal Hits", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 17.0f }, { "out_gain", -0.1f } } } } },
        { "Drums: NiilBongo Metal and Bells 3, Small Metal Hits", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 16.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Metal and Bells 4, Cowbells and Triangles", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 16.0f }, { "out_gain", -0.3f } } } } },
        { "Drums: NiilBongo Metal and Bells 5, Chimes and Jingles", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 14.0f }, { "out_gain", 0.6f } } } } },
        { "Drums: NiilBongo Metal and Bells 6, Gongs and Sheets", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f } } },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 15.0f }, { "out_gain", 0.5f } } } } },
        { "Drums: NiilBongo Metal and Bells 7, Bells", "perc_machine",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f } } },
            { E::loyly, "Drums: Tape Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 18.0f }, { "out_gain", 0.4f } } } } },
        { "Drums: NiilBongo Metal and Bells 8, Springs and Chains", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 2.0f }, { "level", 18.0f }, { "out_gain", -2.5f } } } } },
        { "Drums: NiilBongo Synthetic 1, Kicks and Subs", "kick_machine",
          {
            { E::iikuu, "Drums: Kick, Click and Thump", { { "b2gain", 1.5f }, { "b3gain", -3.0f } } },
            { E::takakontti, "Start Here: Kick, More Weight", { { "boost", 3.0f }, { "frequency", 50.0f }, { "level", -1.5f } } },
            { E::limitteri, "Drums: Spikes Off, Body Stays", { { "gain", 2.0f }, { "clip", 2.0f }, { "out_gain", -2.6f } } } } },
        { "Drums: NiilBongo Synthetic 2, Snare and Noise", "snare_machine",
          {
            { E::iikuu, "Drums: Snare, Body and Crack" },
            { E::presoori, "Drums: Snare Crack" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Synthetic 3, Zaps", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Synthetic 4, Clicks and Blips", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine" },
            { E::diilei, "Electronic: Minimal Click Echo", { { "level", 14.0f }, { "feedback", 25.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 15.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Synthetic 5, Toms", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Drums: Toms, Big Boom", { { "mix", 60.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 16.0f }, { "lowcut", 150.0f }, { "out_gain", 2.0f } } } } },
        { "Drums: NiilBongo Synthetic 6, Shakers", "hats_live",
          {
            { E::iikuu, "Drums: Hi-Hats, Clean Sparkle" },
            { E::diiassari, "Hats: Tamer" },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 9.0f }, { "out_gain", 2.3f } } } } },
        { "Drums: NiilBongo Synthetic 7, Tuned Percussion", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::chorus, "Percussion: Two Players", { { "mix", 40.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 18.0f }, { "out_gain", -1.0f } } } } },
        { "Drums: NiilBongo Synthetic 8, Effects", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::presoori, "Drums: Bus Glue", { { "mix", 50.0f } } },
            { E::riiverbi, "Electronic: Short Club Room", { { "early", 100.0f }, { "diffusion", 100.0f }, { "level", 20.0f }, { "decay", 1.4f }, { "out_gain", -0.9f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 1, Giant and Bass Drums", "kick_live",
          {
            { E::iikuu, "Drums: Kick Punch", { { "b3gain", -2.0f } } },
            { E::takakontti, "Start Here: Kick, More Weight", { { "boost", 4.0f }, { "frequency", 42.0f }, { "level", -1.5f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 24.0f }, { "out_gain", -0.4f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 2, Taikos, Toms, Frame Drums", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::nakkimuki, "Drums: Thick Kit", { { "fat", 20.0f }, { "grease", 20.0f }, { "monobass", 0.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 30.0f }, { "out_gain", 0.9f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 3, Timpani", "perc_live",
          {
            { E::iikuu, "Drums: Toms, Big and Clear" },
            { E::presoori, "Jazz: Barely There" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 28.0f }, { "out_gain", -0.7f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 4, Sticks and Wood", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 70.0f } } },
            { E::presoori, "Drums: Snare Crack", { { "mix", 40.0f } } },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 26.0f }, { "out_gain", -1.4f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 5, Steel and Doors", "perc_machine",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 28.0f }, { "out_gain", -1.3f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 6, Cymbals and Tam-tam", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f } } },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 24.0f }, { "out_gain", 0.7f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 7, Piano, Strings and Bell", "perc_live",
          {
            { E::iikuu, "Drums: Percussion Shine", { { "b1freq", 35.0f } } },
            { E::loyly, "Drums: Tape Bus Glue" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 30.0f }, { "out_gain", -1.1f } } } } },
        { "Drums: NiilBongo Cinematic Acoustic 8, Bowed Metal", "cymbals_live",
          {
            { E::iikuu, "Drums: Overheads, Smooth", { { "b1freq", 30.0f } } },
            { E::presoori, "Drums: Overheads, Gentle" },
            { E::riiverbi, "Cinematic: Trailer Hit Hall", { { "mode", 1.0f }, { "damping", 7000.0f }, { "bassmult", 1.0f }, { "lowcut", 80.0f }, { "predelay", 20.0f }, { "early", 100.0f }, { "diffusion", 100.0f }, { "decay", 4.0f }, { "duck", 25.0f }, { "width", 130.0f }, { "level", 28.0f }, { "out_gain", 1.1f } } } } },
    };
    return presets;
}

} // namespace afax
