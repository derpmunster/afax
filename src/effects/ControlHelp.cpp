#include "ControlHelp.h"
#include <string_view>
#include <unordered_map>

namespace afax
{

namespace
{
    using Table = std::unordered_map<std::string_view, const char*>;

    // Repeated band controls, by the name after "b1", "b2" and so on.
    const Table& iikuuBand()
    {
        static const Table t {
            { "on", "Turns this band on or off." },
            { "type", "What this band does: boost or cut around a point, tilt one end, or filter everything past it." },
            { "freq", "Where in the spectrum this band works." },
            { "gain", "How much this band boosts or cuts." },
            { "q", "How narrow the band is: low is broad and gentle, high is surgical." },
            { "slope", "How steeply Low Cut and High Cut remove sound past their frequency." },
            { "route", "Which part of the stereo picture this band changes: both sides, the middle, the sides, left or right." },
            { "dynthr", "Level in this band where Dyn Range starts to act." },
            { "dynrange", "Extra boost or cut that comes in only when this band gets loud. 0 dB is off." },
        };
        return t;
    }

    const Table& masteriBand()
    {
        static const Table t {
            { "freq", "Where in the spectrum this band works." },
            { "gain", "How much this band boosts or cuts. For mastering, 1 or 2 dB is usually plenty." },
            { "q", "How narrow the band is. Low values sound more natural on a whole mix." },
            { "ms", "Which part of the mix this band changes: everything, only the middle, or only the sides." },
        };
        return t;
    }

    const Table& table()
    {
        static const Table t {
            { "iikuu.makeroom", "Dips this track only where the sidechain track needs the space, and only while it plays." },
            { "iikuu.tame", "Finds harsh frequencies as they stick out, and turns down just those." },
            { "iikuu.listen", "Plays one band on its own, so you can hear what it is working on." },
            { "iikuu.autogain", "Keeps the loudness the same while you boost and cut." },

            // Shared controls
            { "effect", "Pick another effect for this place in the chain. Only effects in the chain use CPU and memory." },
            { "in_gain", "Level into the effect (the dry signal is not affected)." },
            { "out_gain", "Final level after the mix." },
            { "mix", "Blend between the dry and processed signal." },
            { "bypass", "Bypass: the sound passes through the whole chain untouched." },
            { "main_on", "Switches the main effect on or off. The rest of the chain plays on." },
            { "delta", "Delta: hear only what the whole chain adds or removes." },
            { "gain_match", "Level Match: keeps the whole chain as loud as the input, so you compare the sound, not the volume." },
            { "trim", "Set Level: brings the track to the level the presets are made for, and takes it back out after the effect." },
            { "focus", "Focus: the effect works on only a part of the sound and leaves the rest alone." },
            { "focus_low", "The effect leaves everything below this frequency alone." },
            { "focus_high", "The effect leaves everything above this frequency alone." },
            { "focus_part", "Work on both channels, only the middle, or only the sides." },
            { "focus_when", "Work on everything, only the hits, or only what rings on between them." },
            { "focus_listen", "Hear only the part the effect will get." },
            { "amount", "How much of the current sound's effect you get: 0 % is subtle, 100 % is as set, 150 % turns up every control that still has room." },
            { "motion", "Motion: moves one control for you, in time with the song or with the level of a sound." },
            { "motion_source", "What moves the control: a shape in time with the song, the level of this track, or the level of the sidechain." },
            { "motion_target", "Which control moves. Its knob shows where it is right now." },
            { "motion_depth", "How far the control moves, as a part of its whole travel. Below zero it moves the other way." },
            { "motion_note", "How long one round of the shape takes." },
            { "motion_shape", "The path the control follows, in every round." },
            { "motion_speed", "How quickly the control falls back when the sound gets quieter." },

            // MultiKompro
            { "moltibandi.lowamount", "How hard the low band is compressed." },
            { "moltibandi.midamount", "How hard the mid band is compressed." },
            { "moltibandi.highamount", "How hard the high band is compressed." },
            { "moltibandi.speed", "How fast all bands react: low is smooth, high is tight and pumping." },
            { "moltibandi.upward", "Also lifts quiet detail up towards the threshold, for a dense, in-your-face sound." },
            { "moltibandi.lowx", "Where the low band ends and the mid band begins." },
            { "moltibandi.highx", "Where the mid band ends and the high band begins." },
            { "moltibandi.lowthr", "Level above which the low band is turned down." },
            { "moltibandi.lowgain", "Volume of the low band after compression." },
            { "moltibandi.midthr", "Level above which the mid band is turned down." },
            { "moltibandi.midgain", "Volume of the mid band after compression." },
            { "moltibandi.highthr", "Level above which the high band is turned down." },
            { "moltibandi.highgain", "Volume of the high band after compression." },
            { "moltibandi.autogain", "Keeps the output as loud as the input, so you judge the compression and not the volume." },
            { "moltibandi.scsource", "External: each band reacts to the same band of the sidechain input instead of this track." },
            { "moltibandi.lowsolo", "Hear only the low band." },
            { "moltibandi.midsolo", "Hear only the mid band." },
            { "moltibandi.highsolo", "Hear only the high band." },
            { "moltibandi.lowbypass", "Passes the low band through untouched." },
            { "moltibandi.midbypass", "Passes the mid band through untouched." },
            { "moltibandi.highbypass", "Passes the high band through untouched." },
            { "moltibandi.density", "Makes everything fuller: loud parts come down, quiet detail comes up, the tone stays." },
            { "moltibandi.lowattack", "How fast the low band clamps down, compared with Speed. 2x is twice as slow." },
            { "moltibandi.lowrelease", "How fast the low band lets go, compared with Speed. 2x is twice as slow." },
            { "moltibandi.midattack", "How fast the mid band clamps down, compared with Speed. 2x is twice as slow." },
            { "moltibandi.midrelease", "How fast the mid band lets go, compared with Speed. 2x is twice as slow." },
            { "moltibandi.highattack", "How fast the high band clamps down, compared with Speed. 2x is twice as slow." },
            { "moltibandi.highrelease", "How fast the high band lets go, compared with Speed. 2x is twice as slow." },

            // Maisteri
            { "masteri.loudness", "Pushes the mix into the limiter. More is louder and flatter." },
            { "masteri.intensity", "How strongly Tone, Glue, Warmth and Width act together." },
            { "masteri.tone", "Tilts the whole mix: left is warmer, right is brighter." },
            { "masteri.glue", "Gentle bus compression that makes the mix move as one." },
            { "masteri.width", "Stereo width of the whole mix. 100 % leaves it as it is." },
            { "masteri.target", "Where the song will be played. The Assistant aims for this loudness." },
            { "masteri.assistant", "Turn on and play the loudest part: it listens, then suggests settings with reasons." },
            { "masteri.bass", "Broad boost or cut of the low end." },
            { "masteri.air", "Broad boost or cut of the top end." },
            { "masteri.warmth", "Adds soft harmonics for a fuller, more analog tone." },
            { "masteri.monobass", "Everything below this frequency becomes mono, for solid lows on every system. Fully left is off." },
            { "masteri.ceiling", "The highest peak the master may reach. -1 dB is safe for streaming." },
            { "masteri.release", "How quickly the limiter lets go after a peak. Short is louder, long is cleaner." },
            { "masteri.compare", "Hear the unmastered mix at the same loudness as the master." },
            { "masteri.genre", "Sets the tonal balance target drawn behind the curve." },
            { "masteri.reference", "Hear your reference track at the master's loudness. Load one below first." },
            { "masteri.subfilter", "Removes rumble below this frequency to free up headroom." },
            { "masteri.eqmode", "Natural has no delay. Linear keeps the timing of all frequencies intact, with about 21 ms latency." },
            { "masteri.d1on", "Turns on the first dynamic band: it cuts only when its range jumps out." },
            { "masteri.d1freq", "Centre of the range the first dynamic band controls." },
            { "masteri.d1thresh", "How far the range must jump above its own average before the first band cuts." },
            { "masteri.d1range", "The most the first dynamic band may cut." },
            { "masteri.d2on", "Turns on the second dynamic band: it cuts only when its range jumps out." },
            { "masteri.d2freq", "Centre of the range the second dynamic band controls." },
            { "masteri.d2thresh", "How far the range must jump above its own average before the second band cuts." },
            { "masteri.d2range", "The most the second dynamic band may cut." },
            { "masteri.dlisten", "Hear only what a dynamic band is reacting to, to find the right frequency." },
            { "masteri.glueratio", "How firmly Glue holds peaks back. Auto follows the Glue knob." },
            { "masteri.glueattack", "How long peaks pass before Glue reacts. Longer keeps more punch." },
            { "masteri.gluerelease", "How quickly Glue lets go. Match it to the song's groove." },
            { "masteri.glueauto", "Lets the music set the release time: quick after peaks, slow on sustained parts." },
            { "masteri.gluehp", "Keeps lows below this frequency from triggering Glue, so the kick doesn't pump the mix." },
            { "masteri.gluemix", "Blends the glued mix with the unglued one (parallel compression)." },
            { "masteri.gluemulti", "Splits Glue into three bands so the lows can't duck the highs." },
            { "masteri.xlow", "Split point between the low and mid Glue bands." },
            { "masteri.xhigh", "Split point between the mid and high Glue bands." },
            { "masteri.warmband", "Which part of the mix gets the warmth." },
            { "masteri.quality", "High runs Warmth at twice the rate for cleaner highs, and uses a little more CPU." },
            { "masteri.widthlow", "Stereo width below about 250 Hz." },
            { "masteri.widthmid", "Stereo width between about 250 Hz and 4 kHz." },
            { "masteri.widthhigh", "Stereo width above about 4 kHz." },
            { "masteri.limstyle", "The limiter's character: clean, punchy, as loud as possible, or extra safe." },
            { "masteri.lookahead", "How early the limiter sees peaks coming. Longer is cleaner and adds latency." },
            { "masteri.dither", "Turn on only for the final export, set to the file's bit depth." },
            { "masteri.dithershape", "Shaped moves the dither noise to where the ear hears it least." },

            // PaineKompura
            { "presoori.threshold", "Level above which the sound is turned down." },
            { "presoori.ratio", "How firmly it is turned down. 2:1 is gentle, 10:1 and up is limiting." },
            { "presoori.attack", "How long a hit passes before the compressor reacts. Longer keeps more punch." },
            { "presoori.release", "How quickly it lets go. Short pumps, long is smooth." },
            { "presoori.makeup", "Volume after compression." },
            { "presoori.character", "The type of compressor: clean, or modelled on opto, FET, VCA and tube units." },
            { "presoori.knee", "How gradually compression sets in around the threshold." },
            { "presoori.automakeup", "Brings the level back up by about as much as compression takes away." },
            { "presoori.autorelease", "Lets the sound set the release time: quick after peaks, slow on sustained parts." },
            { "presoori.rms", "What it reacts to: single peaks (left) or average loudness (right)." },
            { "presoori.link", "How much left and right are turned down together. 100 % keeps the stereo image steady." },
            { "presoori.lookahead", "Lets it react before a peak arrives. Adds the same amount of latency." },
            { "presoori.scsource", "External: the sidechain input does the triggering, for ducking under a kick or a vocal." },
            { "presoori.schp", "Keeps lows below this frequency from triggering the compressor." },
            { "presoori.saturation", "Adds harmonics after compression for more bite." },
            { "presoori.punch", "Right: every hit snaps harder. Left: hits get softer. It works apart from the compression." },
            { "presoori.sclisten", "Plays what the compressor reacts to, so you can set SC High-Pass by ear. Turn it off when done." },

            // Kaikuu
            { "diilei.sync", "Locks the echo time to the song's tempo." },
            { "diilei.note", "Echo time as a note length, when Sync is on." },
            { "diilei.feedback", "How many times the echo repeats. Above 100 % it builds up on its own." },
            { "diilei.level", "Volume of the echoes. The dry sound stays as it is." },
            { "diilei.tone", "Darkens the echoes. Each repeat gets darker still." },
            { "diilei.duck", "Turns the echoes down while you play, and lets them bloom in the gaps." },
            { "diilei.mode", "Character of the repeats: clean, tape or dark analog chip (BBD)." },
            { "diilei.time", "Echo time when Sync is off." },
            { "diilei.pingpong", "Bounces the echoes between left and right." },
            { "diilei.lowcut", "Removes lows from the echoes so they don't cloud the mix." },
            { "diilei.mod", "Makes the repeats drift gently in pitch, like a worn tape." },
            { "diilei.drive", "Saturates the repeats: warmer first, then dirty." },
            { "diilei.spread", "Makes the left and right echo times differ, for a wider sound." },
            { "diilei.width", "Stereo width of the echoes." },
            { "diilei.freeze", "Holds what is in the delay and repeats it for as long as this is on." },
            { "diilei.killdry", "Outputs only the echoes. Use it on a send track." },
            { "diilei.repitch", "Time changes glide in pitch, like moving the head of a tape echo." },
            { "diilei.scsource", "What Duck listens to: this track, or the sidechain input." },
            { "diilei.smear", "Blurs the repeats a little more each time, until the echo turns into a wash." },
            { "diilei.reverse", "Plays each echo backwards." },
            { "diilei.filter", "A resonant filter in the echo path. Each repeat gets more of it." },
            { "diilei.filterfreq", "Where the echo filter works." },
            { "diilei.filterreso", "How much the echo filter sings at its frequency." },
            { "diilei.pitch", "Shifts each repeat again, so the echoes climb or sink." },
            { "diilei.pitchamt", "How much of each repeat is shifted." },
            { "diilei.pattern", "Adds a rhythm of extra echoes between the main ones." },

            // Kaivo
            { "riiverbi.mode", "The kind of space, from a small room to an empty arena." },
            { "riiverbi.size", "How big the space is." },
            { "riiverbi.decay", "How long the tail takes to die away." },
            { "riiverbi.predelay", "Gap before the reverb starts. Longer keeps the source up front." },
            { "riiverbi.damping", "How bright the tail is. Lower dies away darker, like a room with curtains." },
            { "riiverbi.level", "Volume of the reverb. The dry sound stays as it is." },
            { "riiverbi.lowcut", "Removes lows from the reverb so it doesn't cloud the mix." },
            { "riiverbi.highcut", "Removes highs from the reverb so it sits behind the source." },
            { "riiverbi.early", "Balance between the first reflections (left) and the long tail (right)." },
            { "riiverbi.diffusion", "How smooth the reverb is. Low lets you hear separate echoes." },
            { "riiverbi.moddepth", "Gentle movement in the tail that keeps it from ringing." },
            { "riiverbi.width", "Stereo width of the reverb." },
            { "riiverbi.bassmult", "How long the lows ring compared to the rest." },
            { "riiverbi.duck", "Turns the reverb down while you play, and lets it bloom in the gaps." },
            { "riiverbi.freeze", "Holds the current tail for as long as this is on." },
            { "riiverbi.killdry", "Outputs only the reverb. Use it on a send track." },
            { "riiverbi.scsource", "What Duck listens to: this track, or the sidechain input." },
            { "riiverbi.bloom", "Turns the start of the reverb into a slow swell. High settings make pads out of almost anything." },
            { "riiverbi.shimmer", "Adds a pitched, singing voice to the tail." },
            { "riiverbi.shimmerpitch", "The pitch of the Shimmer voice: an octave or a fifth up, or an octave down." },
            { "riiverbi.long", "Makes the tail last four times as long as Decay says." },
            { "riiverbi.tail", "Natural dies away. Gated stops short, like an 80s snare. Reverse swells and stops, for lead-ins." },
            { "riiverbi.taillength", "How long a gated or reversed tail lasts. Natural tails use Decay." },
            { "riiverbi.echoin", "Echoes in time with the song, played into the reverb. Delay and reverb in one." },
            { "riiverbi.echonote", "Echo time as a note length." },
            { "riiverbi.echorepeats", "How many times the echo repeats before the reverb swallows it." },

            // Väpättäjä
            { "flainsari.rate", "Speed of the sweep." },
            { "flainsari.depth", "How far the sweep travels." },
            { "flainsari.feedback", "Makes the sweep ring. Below zero sounds hollow, above zero metallic." },
            { "flainsari.manual", "Centre of the sweep: short delays sound sharp, long ones chorus-like." },
            { "flainsari.style", "The type of flanger, from jet plane to tape reels. Rotary is a spinning organ speaker, Stompbox a pedal with a wide sweep." },
            { "flainsari.sync", "Locks the sweep to the song's tempo." },
            { "flainsari.note", "Length of one sweep, when Sync is on." },
            { "flainsari.stereo", "Offsets the right side's sweep from the left, for a wider sound." },
            { "flainsari.shape", "Path of the sweep: smooth, even, or wandering." },
            { "flainsari.age", "Adds the wear of an old unit: duller, noisier and less steady." },
            { "flainsari.autogain", "Keeps the output as loud as the input. The sweep on its own makes the sound quieter." },
            { "flainsari.sweep", "How the sweep moves: back and forth, rising or falling without end, or once through as a riser." },
            { "flainsari.length", "How many bars a one-shot sweep takes." },
            { "flainsari.start", "Plays the one-shot sweep. Switch it off and on to play it again, or automate it so the sweep ends on the drop." },
            { "flainsari.rotor", "The switch of the Rotary style's speaker: slow, fast, stopped, or as fast as Rate. It takes a moment to get there." },

            // Piu-Pau
            { "feisseri.rate", "Speed of the sweep." },
            { "feisseri.depth", "How far the sweep travels." },
            { "feisseri.feedback", "Makes the notches sharper and more vocal. Below zero moves them." },
            { "feisseri.stages", "How many filters are in the chain. More gives more notches." },
            { "feisseri.centre", "Middle of the range the sweep covers." },
            { "feisseri.style", "Vintage is soft, Modern is clear, Endless seems to rise or fall forever." },
            { "feisseri.sync", "Locks the sweep to the song's tempo." },
            { "feisseri.note", "Length of one sweep, when Sync is on." },
            { "feisseri.stereo", "Offsets the right side's sweep from the left, for a wider sound." },
            { "feisseri.autogain", "Keeps the output as loud as the input. The sweep on its own makes the sound quieter." },
            { "feisseri.follow", "How far loud notes push the sweep: up to the right, down to the left." },
            { "feisseri.sharp", "Makes the notches narrower and deeper, more like vowels." },
            { "feisseri.followfall", "How quickly Follow falls back after a note." },

            // Räyhääjä
            { "dissari.drive", "How hard the sound is pushed into the distortion." },
            { "dissari.character", "The type of distortion, from warm tube to classic pedals and amps." },
            { "dissari.tone", "Tilts the distorted sound: left is darker, right is brighter." },
            { "dissari.autogain", "Keeps the output as loud as the input, so more Drive means more dirt and not more volume." },
            { "dissari.bias", "Makes the distortion lopsided, which adds even harmonics and splutter." },
            { "dissari.dynamics", "Loud notes distort more and quiet ones clean up, like a real amp." },
            { "dissari.prehp", "Removes lows before the distortion so they don't turn to mud." },
            { "dissari.postlp", "Removes fizz after the distortion." },
            { "dissari.quality", "Best runs at four times the rate for cleaner highs, and uses more CPU." },
            { "dissari.cabinet", "Plays the result through a speaker cabinet. Use it to tame pedals and amps." },
            { "dissari.cleanlow", "Keeps everything below this frequency clean, so the bass stays solid under heavy Drive." },
            { "dissari.owncab", "Uses the cabinet recording you loaded, instead of the built-in cabinets." },
            { "dissari.level", "Volume after the distortion and cabinet." },

            // Murskaaja
            { "bittikrassari.bits", "Bit depth. Lower adds more grit and noise." },
            { "bittikrassari.rate", "Sample rate. Lower gets duller and adds metallic overtones." },
            { "bittikrassari.noise", "Adds dither hiss that smooths over low bit depths." },
            { "bittikrassari.wobble", "Makes the sample rate drift up and down." },
            { "bittikrassari.wobblerate", "Speed of Wobble." },
            { "bittikrassari.quantizer", "How levels are rounded: even steps, finer steps when quiet, or with soft clipping first." },
            { "bittikrassari.antialias", "Filters before the rate reduction, for a duller and cleaner result." },
            { "bittikrassari.smooth", "Rounds off the steps in the output, like an old sampler's filter." },
            { "bittikrassari.jitter", "Makes the sample clock unsteady, for a rough, broken edge." },
            { "bittikrassari.model", "Free uses your own Bits and Rate; the others copy a type of old hardware." },
            { "bittikrassari.glitch", "How often the sound drops out or freezes. Works with the Broken Digital model." },
            { "bittikrassari.level", "Volume after crushing." },
            { "bittikrassari.beat", "Cuts the sound up in time with the song: repeats, a tape that stops, backwards pieces or a gate." },
            { "bittikrassari.beatwhen", "Which part of the bar Beat Glitch works on." },
            { "bittikrassari.beatslice", "Length of each piece Beat Glitch cuts. Tape Stop ignores it." },
            { "bittikrassari.gatepattern", "Which steps stay open when Beat Glitch is set to Gate." },
            { "bittikrassari.wobblesync", "Locks Wobble to the song's tempo." },
            { "bittikrassari.wobblenote", "Length of each turn of Wobble, when Wobble Sync is on." },

            // Nakkimuki
            { "nakkimuki.fat", "Main amount: thicker lows and fuller mids." },
            { "nakkimuki.grease", "Saturation and shine on top of Fat." },
            { "nakkimuki.lard", "Punch: lifts every hit, over a thick, squashed layer of the same sound." },
            { "nakkimuki.source", "What you are fattening. Moves every stage to where that sound lives." },
            { "nakkimuki.autogain", "Keeps the output as loud as the input, so fatter doesn't just mean louder." },
            { "nakkimuki.low", "Scales the drive in the lows. 100 % follows Fat." },
            { "nakkimuki.mid", "Scales the drive in the mids. 100 % follows Fat." },
            { "nakkimuki.high", "Scales the added sparkle at the top. 100 % follows Grease." },
            { "nakkimuki.sub", "Scales the added weight below the lows. 100 % follows Fat." },
            { "nakkimuki.squash", "Scales how tightly it is compressed. 100 % follows Fat." },
            { "nakkimuki.ceiling", "Catches peaks with a soft clip so the result never overloads." },
            { "nakkimuki.monobass", "Makes the lows mono, for solid bass on every system." },
            { "nakkimuki.quality", "High runs at twice the rate for cleaner highs, and uses more CPU." },
            { "nakkimuki.level", "Volume before Ceiling Clip, so more level never clips harshly." },
            { "nakkimuki.subnote", "A deep, clean tone that follows the note and fills in what a thin kick or bass is missing." },
            { "nakkimuki.suboct", "Where that tone sits. Auto plays it an octave down when the note is too high to be a sub." },

            // Kuri-Kalle
            { "limitteri.gain", "Pushes the sound into the limiter. More is louder and flatter." },
            { "limitteri.ceiling", "The highest peak allowed out." },
            { "limitteri.release", "How quickly it lets go after a peak. Short is louder, long is cleaner." },
            { "limitteri.style", "The limiter's character: clean, punchy, as loud as possible, or extra safe." },
            { "limitteri.target", "Loudness goal for Learn Gain, by where the music will be played." },
            { "limitteri.learn", "Listens while you play the loudest part, then sets Gain to reach Target." },
            { "limitteri.lookahead", "How early it sees peaks coming. Longer is cleaner and adds latency." },
            { "limitteri.truepeak", "Also catches peaks that only appear between samples when the file is played back." },
            { "limitteri.dither", "Turn on only for the final export, set to the file's bit depth." },
            { "limitteri.clip", "Shaves this much off short peaks before the limiter, so drums stay punchy and the mix pumps less. Long notes are left alone." },
            { "limitteri.link", "At 100 % both sides are turned down together. Lower keeps a hit on one side from ducking the other." },

            // Shhh!
            { "diiassari.threshold", "How strong an S must be before it is turned down." },
            { "diiassari.freq", "Where the harsh S sounds are. Lower for deep voices, higher for bright ones." },
            { "diiassari.range", "The most an S may be turned down." },
            { "diiassari.mode", "Split-band turns down only the highs; Wideband turns down the whole voice." },
            { "diiassari.listen", "Hear only what is being removed, to find the right frequency." },
            { "diiassari.tracking", "Follows the S sounds up and down instead of staying at Frequency." },
            { "diiassari.detection", "Relative suits quiet and loud singing; Absolute goes by level; Full Mix finds the singer's S in a finished song, not the hats." },
            { "diiassari.attack", "How quickly it clamps down on an S." },
            { "diiassari.release", "How quickly it lets go after an S." },
            { "diiassari.scsource", "External: S sounds in the sidechain input trigger the reduction." },
            { "diiassari.harsh", "Softens the hard edge of loud vowels around 3 kHz, only while it stands out." },
            { "diiassari.harshfreq", "Where that edge is. Lower for a nasal sound, higher for a piercing one." },
            { "diiassari.part", "Mid works on the middle only, where the singer is, and leaves the sides alone. Side is the other way round." },
            { "diiassari.lookahead", "Turns down a moment before the S begins, so its first bite is caught too. Adds latency." },

            // Monistaja
            { "chorus.rate", "Speed of the movement." },
            { "chorus.depth", "How far each voice drifts in pitch and time." },
            { "chorus.voices", "How many copies are added. More is thicker." },
            { "chorus.width", "How widely the copies are spread." },
            { "chorus.level", "Volume of the copies. The dry sound stays as it is." },
            { "chorus.style", "The type of chorus, from clean and modern to classic synths and pedals." },
            { "chorus.delay", "How far behind the copies play. Longer sounds more like a double take." },
            { "chorus.feedback", "Sends the copies round again, for a ringing, flanger-like edge." },
            { "chorus.tone", "Darkens the copies so they sit behind the dry sound." },
            { "chorus.lowcut", "Keeps lows out of the copies so the bass stays tight." },
            { "chorus.drift", "Makes the movement less regular, like old hardware." },
            { "chorus.warmth", "Adds soft saturation to the copies." },
            { "chorus.sync", "Locks the movement to the song's tempo." },
            { "chorus.note", "Length of one cycle, when Sync is on." },
            { "chorus.killdry", "Outputs only the copies. Use it on a send track." },
            { "chorus.timing", "Works with the Double style: how loosely the doubles follow the original. Low is tight, high is a sloppy double take." },

            // Löyly
            { "loyly.warmth", "Main amount: soft saturation and a rounder top." },
            { "loyly.grain", "Adds the hiss and texture of analog gear, moving with the sound." },
            { "loyly.character", "Which kind of analog gear to sound like." },
            { "loyly.tone", "Tilts the result: left is darker, right is brighter." },
            { "loyly.wobble", "Slow drift in pitch, like a tape that runs a little uneven." },
            { "loyly.autogain", "Keeps the output as loud as the input, so you judge the warmth and not the volume." },
            { "loyly.bias", "More even harmonics: rounder and more tube-like." },
            { "loyly.body", "Thickens the low mids." },
            { "loyly.age", "Wears the gear down: duller, noisier and less steady." },
            { "loyly.crackle", "Adds a soft crackle, like embers in a stove or a dusty record." },
            { "loyly.graintone", "How bright the grain is." },
            { "loyly.flutter", "Fast, shallow pitch shake on top of Wobble." },
            { "loyly.drift", "Lets left and right move apart a little, for a wider, looser sound." },
            { "loyly.quality", "High runs at twice the rate for cleaner highs, and uses more CPU." },
            { "loyly.worn", "How broken the machine is: from hi-fi, through a tired tape, to barely working." },
            { "loyly.chardepth", "How strongly the chosen character's own tone comes through. At 0 % they sound more alike." },

            // Suodatin
            { "suodatin.type", "The filter model: which part passes, and how it sounds when pushed." },
            { "suodatin.cutoff", "Where the filter works. Sweep this one." },
            { "suodatin.resonance", "Emphasis at the cutoff. High settings whistle." },
            { "suodatin.drive", "Pushes the sound into the filter for more dirt." },
            { "suodatin.envamount", "How far loud sounds move the cutoff, up or down." },
            { "suodatin.lfodepth", "How far the LFO moves the cutoff." },
            { "suodatin.lforate", "Speed of the LFO when Sync is off." },
            { "suodatin.routing", "Use one filter, or two in a row, side by side, per stereo side, or for middle and sides." },
            { "suodatin.balance", "Balance between filter A and filter B." },
            { "suodatin.spread", "Moves the cutoff apart on left and right, for a wider sound." },
            { "suodatin.typeb", "The model for the second filter." },
            { "suodatin.offsetb", "How far filter B's cutoff sits from filter A's." },
            { "suodatin.resonanceb", "Emphasis at filter B's cutoff." },
            { "suodatin.envattack", "How quickly the envelope rises when a sound starts." },
            { "suodatin.envrelease", "How quickly the envelope falls back." },
            { "suodatin.envsens", "Turn up if quiet sounds don't move the filter enough." },
            { "suodatin.scsource", "What moves the envelope: this track, or the sidechain input." },
            { "suodatin.lfoshape", "Shape of the LFO's movement." },
            { "suodatin.lfosync", "Locks the LFO to the song's tempo." },
            { "suodatin.lfonote", "Length of one LFO cycle, when Sync is on." },
            { "suodatin.lfostereo", "Offsets the right side's LFO from the left, for a wider sound." },
            { "suodatin.seqamount", "How far the step pattern moves the cutoff, up or down." },
            { "suodatin.seqsteps", "How many steps play before the pattern repeats." },
            { "suodatin.seqnote", "Length of each step." },
            { "suodatin.seqglide", "Slides between steps instead of jumping." },
            { "suodatin.autogain", "Keeps the output as loud as the input while you sweep." },
            { "suodatin.formant", "Works with the Vowel types: a bigger or smaller voice saying the same vowel." },
            { "suodatin.pattern", "Ready-made step patterns. Own Steps uses the Step knobs." },
            { "suodatin.level", "Volume after the filter." },

            // Peikko
            { "peikko.mode", "Voice: a singer, or one note at a time. Drums: hits stay in time. Texture: chords, pads and whole songs." },
            { "peikko.formant", "The size of the singer or drum. Up is a goblin, down is a giant. The note stays the same." },
            { "peikko.pitch", "Moves the note up or down in whole semitones. The voice keeps its size." },
            { "peikko.fine", "Fine tuning in cents, a hundredth of a semitone each." },
            { "peikko.grain", "Length of the pieces the sound is cut into. In Voice, how long each one is held: longer is more robotic." },
            { "peikko.scatter", "Takes the pieces from further and further back, until the words fall apart. In Drums the hits between the main ones swap places." },
            { "peikko.scatterby", "What Scatter moves: tiny grains, or whole notes in time with the song. A note is swapped for one from just before." },
            { "peikko.repeat", "Plays the last beat, half bar, bar or two bars again, in time with the song." },
            { "peikko.repeatwhen", "When the repeat comes. Hold repeats on and on until you turn Repeat off." },
            { "peikko.spread", "Widens the sound with a slightly late, slightly sharp double at the sides. It is gone in mono." },
            { "peikko.freeze", "Turns the sound to stone: holds this moment until you let go. In Drums the last hit rolls on in time." },
            { "peikko.melody", "Voice only. Own keeps the melody, Nearest Note tunes it, and One Note sings it all on one note." },
            { "peikko.note", "The note that One Note sings. C4 is middle C, which FL Studio calls C5." },
            { "peikko.glide", "How slowly the voice slides to its new note. Short is a robot, long is a lazy singer." },

            // Takakontti
            { "takakontti.boost", "How much deeper it gets: lifts the lows around Frequency." },
            { "takakontti.presence", "Adds overtones of the bass note, so you hear it on a phone or a laptop too." },
            { "takakontti.frequency", "Where the bass is lifted. About 50 for a kick or an 808, 80 for a bass guitar." },
            { "takakontti.even", "Lifts weak bass notes and holds back the booming ones, so all of them carry the song." },
            { "takakontti.level", "Volume after the boost. Turn it down if the bass goes into the red." },
            { "takakontti.original", "Off takes the deep lows out and leaves the overtones: for small speakers, or to make room." },
            { "takakontti.monobass", "Puts the lowest notes in the middle, where clubs and vinyl need them." },
        };
        return t;
    }

    juce::String find (const Table& t, const juce::String& key)
    {
        const auto it = t.find (std::string_view (key.toRawUTF8()));
        return it != t.end() ? juce::String (it->second) : juce::String();
    }
} // namespace

juce::String controlHelp (const juce::String& id)
{
    if (auto text = find (table(), id); text.isNotEmpty())
        return text;
    if (id.startsWith ("stack_control_"))
        return "Automates a control of an added effect: right-click that control and choose Automate this control.";
    if (id.startsWith ("suodatin.step"))
        return "Cutoff position on step " + id.getLastCharacters (1) + " of the pattern.";
    for (auto [prefix, bands] : { std::pair { "iikuu.b", &iikuuBand() }, { "masteri.b", &masteriBand() } })
        if (id.startsWith (prefix))
            return find (*bands, id.fromFirstOccurrenceOf (prefix, false, false).substring (1));
    return {};
}

} // namespace afax
