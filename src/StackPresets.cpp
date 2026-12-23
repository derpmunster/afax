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
            { E::presoori, "Vocal: Leveler" } } },
        { "Vocal: Clean and Upfront", "vocal",
          {
            { E::iikuu, "Vocal: Clean and Present" },
            { E::diiassari, "Start Here: Vocal, Everyday S" },
            { E::presoori, "Vocal: Upfront Pop" },
            { E::diilei, "Vocal: Quarter Note, Tucked In" },
            { E::riiverbi, "Vocal: Pop Plate, Out of the Way", { { "out_gain", 1.4f } } } } },
        { "Vocal: Tucked-In Backings", "vocal",
          {
            { E::iikuu, "Vocal: Backing, Sit Behind" },
            { E::chorus, "Vocal: Backing Stack" },
            { E::riiverbi, "Vocal: Backing Choir" } } },
        { "Vocal: Ethereal Halo", "vocal",
          {
            { E::diiassari, "Vocal: Breathy Pop, Soft Touch" },
            { E::diilei, "Vocal: Ethereal, Octave Angels" },
            { E::riiverbi, "Vocal: Ethereal, Echoes Into Heaven", { { "out_gain", 0.7f } } } } },
        { "Vocal: Telephone Call", "vocal",
          {
            { E::iikuu, "FX: Telephone" },
            { E::dissari, "Vocal: Telephone Fuzz", { { "out_gain", -0.6f } } } } },
        { "Voice: Podcast, Ready to Publish", "vocal",
          {
            { E::iikuu, "Vocal: Podcast Voice" },
            { E::diiassari, "Voice: Podcast Clean" },
            { E::presoori, "Vocal: Podcast and Voice-Over" },
            { E::limitteri, "Voice: Podcast Broadcast Safe", { { "out_gain", -2.1f } } } } },
        { "Voice: Monster in a Cavern", "vocal",
          {
            { E::peikko, "Voice: Monster in the Radio Play" },
            { E::dissari, "Vocal: Warm Tube Edge" },
            { E::riiverbi, "Cinematic: Dark Cavern" } } },
        { "Drums: Punch and Glue", "drums",
          {
            { E::iikuu, "Drums: Bus Polish" },
            { E::presoori, "Drums: Bus Glue" },
            { E::nakkimuki, "Drums: Thick Kit" },
            { E::limitteri, "Drums: Bus Peak Shaver", { { "out_gain", -4.2f } } } } },
        { "Drums: Crushed Beside the Kit", "drums",
          {
            { E::moltibandi, "Drums: Parallel Crush" },
            { E::loyly, "Drums: Tape Bus Glue", { { "out_gain", -1.1f } } } } },
        { "Drums: Dusty Break", "drums",
          {
            { E::bittikrassari, "Sampler: Dusty Breaks" },
            { E::loyly, "Drums: Break From a Tired Record" },
            { E::presoori, "Drums: Break, Crunchy" } } },
        { "Kick: Chest and Click", "kick",
          {
            { E::iikuu, "Drums: Kick, Click and Thump" },
            { E::nakkimuki, "Kick: Thin Sample, Real Chest", { { "out_gain", -1.6f } } } } },
        { "Snare: Crack Into a Plate", "snare",
          {
            { E::presoori, "Drums: Snare Crack" },
            { E::nakkimuki, "Snare: Fat Backbeat" },
            { E::riiverbi, "Drums: Snare Plate", { { "out_gain", -0.6f } } } } },
        { "Bass: Solid on Every Speaker", "bass",
          {
            { E::iikuu, "Start Here: Bass, Solid on Every Speaker" },
            { E::presoori, "Bass: Even Notes" },
            { E::dissari, "Start Here: Bass, Heard on a Phone", { { "out_gain", -0.6f } } } } },
        { "Bass: 808, Big and Safe", "bass",
          {
            { E::nakkimuki, "Kick: 808 Sausage" },
            { E::dissari, "Bass: 808, Edge Without Losing the Sub" },
            { E::limitteri, "Bass: 808 Ceiling", { { "out_gain", -4.8f } } } } },
        { "Guitar: Eighties Clean", "guitar",
          {
            { E::presoori, "Guitar: Clean Funk Snap" },
            { E::chorus, "Guitar: Clean 80s Arpeggio" },
            { E::diilei, "Guitar: Analog Ping-Pong" },
            { E::riiverbi, "Guitar: Clean Electric, Plate Glow", { { "out_gain", -1.0f } } } } },
        { "Guitar: Lead in the Arena", "guitar",
          {
            { E::dissari, "Amp: British Stack, Lead" },
            { E::diilei, "Rock: Arena Guitar" },
            { E::riiverbi, "Guitar: Solo in the Arena" } } },
        { "Guitar: Into the Mist", "guitar",
          {
            { E::diilei, "Guitar: Ethereal, Dotted Glow" },
            { E::riiverbi, "Guitar: Ethereal, Volume Swell Sky", { { "out_gain", -2.0f } } } } },
        { "Acoustic: Singer and Guitar", "guitar",
          {
            { E::iikuu, "Guitar: Acoustic, Strum Sparkle" },
            { E::presoori, "Guitar: Acoustic, Smooth Strum" },
            { E::riiverbi, "Folk: Wooden Cabin", { { "out_gain", -0.8f } } } } },
        { "Keys: Warm Electric Piano", "keys",
          {
            { E::feisseri, "Keys: Electric Piano Classic" },
            { E::loyly, "Keys: Electric Piano Tape" },
            { E::riiverbi, "Keys: Rhodes Room", { { "out_gain", -0.7f } } } } },
        { "Keys: Piano in the Clouds", "keys",
          {
            { E::iikuu, "Keys: Piano, Clear" },
            { E::diilei, "Keys: Ethereal, Piano Ripples" },
            { E::riiverbi, "Keys: Ethereal, Piano in the Clouds" } } },
        { "Synth: Supersaw, Wide and Finished", "pad",
          {
            { E::iikuu, "Synth: Supersaw, De-Fizz" },
            { E::chorus, "Synth: Supersaw Spread" },
            { E::moltibandi, "Synth: Supersaw, Dense" },
            { E::riiverbi, "Electronic: Trance Lead Space" } } },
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
        { "Mix Bus: Two-Step Glue", "fullmix",
          {
            { E::presoori, "Mix Bus: Classic Glue" },
            { E::loyly, "Mix Bus: Console Sum", { { "out_gain", -0.5f } } } } },
        { "Mix Bus: Open and Finished", "fullmix",
          {
            { E::iikuu, "Mix Bus: Gentle Smile" },
            { E::presoori, "Mix Bus: Vari-Mu Warmth" },
            { E::loyly, "Mix Bus: Tape Machine", { { "out_gain", -1.8f } } } } },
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
            { E::iikuu, "FX: Old Radio" },
            { E::loyly, "FX: Gramophone" },
            { E::riiverbi, "Basic: Small Room", { { "out_gain", 6.8f } } } } },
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
            { E::riiverbi, "Vocal: Rap, Barely There", { { "out_gain", 0.5f } } } } },
        { "Hip-Hop: Trap Vocal", "vocal",
          {
            { E::presoori, "Vocal: Rap, Locked In" },
            { E::peikko, "Vocal: Gently in Tune" },
            { E::diilei, "Vocal: Trap, Triplet Echo" },
            { E::riiverbi, "Hip-Hop: Trap Vocal Space", { { "out_gain", -0.3f } } } } },
        { "Hip-Hop: Boom Bap Loop", "drums",
          {
            { E::bittikrassari, "Hip-Hop: Boom Bap Sampler Glue" },
            { E::presoori, "Hip-Hop: Boom Bap Knock" },
            { E::loyly, "Drums: Boom Bap Dust", { { "out_gain", -2.9f } } } } },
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
            { E::riiverbi, "Vocal: Soul Chamber" } } },
        { "Funk: Clavinet in the Pocket", "keys",
          {
            { E::feisseri, "Funk: Clavinet Chatter" },
            { E::presoori, "Funk: Pocket", { { "out_gain", -0.9f } } } } },
        { "Rock: Drum Room", "drums",
          {
            { E::presoori, "Rock: Drum Room Attitude" },
            { E::riiverbi, "Rock: Garage", { { "out_gain", -0.5f } } } } },
        { "Rock: Wall of Guitars", "guitar",
          {
            { E::dissari, "Amp: British Stack, Rhythm" },
            { E::chorus, "Guitar: Hard Left, Hard Right" },
            { E::presoori, "Rock: Wall of Guitars" } } },
        { "Metal: Tight Rhythm", "guitar",
          {
            { E::dissari, "Metal: Tight Rhythm" },
            { E::moltibandi, "Guitar: Palm Mute Control" },
            { E::iikuu, "Guitar: Heavy, Tight Rhythm", { { "out_gain", 1.4f } } } } },
        { "Country: Telecaster Twang", "guitar",
          {
            { E::presoori, "Guitar: Clean Funk Snap" },
            { E::diilei, "Country: Telecaster Twang" },
            { E::riiverbi, "Guitar: Spring-Style Plate", { { "out_gain", -1.3f } } } } },
        { "Shoegaze: Wall of Blur", "guitar",
          {
            { E::dissari, "Indie: Fuzz Jangle" },
            { E::chorus, "Shoegaze: Swimming" },
            { E::diilei, "Shoegaze: Blurred Wall" },
            { E::riiverbi, "Shoegaze: Wash", { { "out_gain", -3.9f } } } } },
        { "Psychedelic: Melting Tape", "guitar",
          {
            { E::flainsari, "Psychedelic: Melting Tape" },
            { E::feisseri, "Psychedelic: 60s Studio Sweep" },
            { E::riiverbi, "Basic: Warm Chamber" } } },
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
            { E::riiverbi, "Reggae: Dub Chamber", { { "out_gain", -0.4f } } } } },
        { "Electronic: Synthwave Poly", "pad",
          {
            { E::chorus, "Electronic: Synthwave Poly" },
            { E::loyly, "Electronic: Synthwave VHS Tape" },
            { E::riiverbi, "Electronic: Synthwave Plate", { { "out_gain", -0.4f } } } } },
        { "House: Deep Chords", "keys",
          {
            { E::chorus, "Electronic: Deep House Chords" },
            { E::diilei, "Electronic: Deep House Chords" },
            { E::riiverbi, "Electronic: Deep House Chords" } } },
        { "House: Pumping Loop", "fullmix",
          {
            { E::suodatin, "House: Pump Without a Compressor" },
            { E::presoori, "Electronic: House Groove", { { "out_gain", -0.3f } } } } },
        { "Techno: Rumble From a Kick", "kick",
          {
            { E::riiverbi, "Electronic: Techno Warehouse" },
            { E::dissari, "Electronic: Techno Rumble Drive" },
            { E::suodatin, "Techno: Rumble Carver" },
            { E::presoori, "Electronic: Techno Rumble", { { "out_gain", -1.2f } } } } },
        { "Techno: Acid Line", "bass",
          {
            { E::suodatin, "Techno: Acid Squelch" },
            { E::dissari, "Synth: Acid Squelch" },
            { E::diilei, "Electronic: Techno Stab", { { "out_gain", -2.0f } } } } },
        { "Trance: Lead to the Horizon", "pad",
          {
            { E::iikuu, "Trance: Lead Air" },
            { E::diilei, "Electronic: Trance Lead" },
            { E::riiverbi, "Electronic: Trance Breakdown" } } },
        { "Trance: Gated Pad", "pad",
          {
            { E::suodatin, "Trance: Ready-Made Gate" },
            { E::riiverbi, "Synth: Pad, Huge Wash", { { "out_gain", -1.0f } } } } },
        { "Drum and Bass: Reese With Teeth", "bass",
          {
            { E::chorus, "Electronic: Drum and Bass Reese" },
            { E::dissari, "Synth: Reese, Solid Sub and Teeth" },
            { E::suodatin, "Drum and Bass: Reese Growl", { { "out_gain", 0.6f } } } } },
        { "Dubstep: Wobble With Teeth", "bass",
          {
            { E::suodatin, "Dubstep: Wobble 1/8" },
            { E::dissari, "Dubstep: Wobble Grit" },
            { E::moltibandi, "FX: Over the Top, Half Strength", { { "out_gain", -0.3f } } } } },
        { "Ambient: Frozen Lake", "pad",
          {
            { E::loyly, "Synth: Pad Cassette" },
            { E::diilei, "Ambient: Frozen Lake" },
            { E::riiverbi, "Ambient: Ethereal, Four Times the Distance", { { "out_gain", -1.1f } } } } },
        { "Lo-Fi: Study Beat", "fullmix",
          {
            { E::bittikrassari, "Lo-Fi: Hip-Hop Tape and Bits" },
            { E::loyly, "Lo-Fi: Hip-Hop Dusty Vinyl" },
            { E::suodatin, "Hip-Hop: Dusty Sample Low-Pass" } } },
    };
    return presets;
}

} // namespace afax
