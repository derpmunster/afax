<!-- What the manual says about each pedal. tools/manual/build_manual.py puts it together with what the program says: names, defaults and
the order come from there. The build stops if a pedal, a knob or a mode has no line here, or if a line here belongs to nothing.
## the pedal's ID, then what it is. "- Knob: text" for each knob. "### Menu" with "- Place: text" for each place; "- *:" stands for all the
places that aren't named. "Tip:" once. -->

## routa

Routa closes the door when you stop playing. Hum and hiss stay outside. The moment you play again, the door is open.

- Threshold: How loud you have to play to open the gate. Turn it up until the hum is gone between your notes, and no further.
- Hold: How long the gate waits after a note before it starts to shut. Turn it up if fast playing gets chopped.
- Release: How long the gate takes to shut. Low is a hard stop. High is a soft fade.
- Depth: How quiet it gets when the gate is shut. All the way up is silence. Lower leaves a little of the sound.

### Mode

- Clean string: Listens to your guitar itself, before every other pedal. It hears the difference between a note and noise even when a lot of distortion comes before it.
- Own input: Listens to what arrives at the pedal. Use it when you want the gate to follow the sound at its own place on the board.

Tip: For tight riffs, set a low Release. The gate also shuts when you stop the string with your hand.

## paine

Paine makes loud notes softer, so quiet and loud end up closer together. Clean parts sound more even and notes last longer.

- Squeeze: How much the loud notes are held back.
- Attack: How long a stroke gets through before Paine grabs it. Higher leaves more of the pick.
- Release: How soon it lets go again. Low brings the end of the note up quickly. High is calmer.
- Blend: How much of the squeezed sound you hear. All the way down is your untouched sound.
- Level: How loud the pedal is.

### Mode

- Blend: Follows how loud you play by itself, so it works the same with every guitar.
- Country squash: Grabs the pick hard, and then the note swells back. Good for snappy clean picking.
- Studio opto: Slow and soft. You notice it when you switch it off.
- Studio FET: Very fast. It catches even the first moment of a stroke.

Tip: Use Set input before you try the last three modes. They react to a fixed loudness.

## isku

Isku changes only the start of each stroke. The pick can hit harder, or nearly disappear. It doesn't matter how loud you play.

- Strike: Above the middle, each stroke hits harder. Below the middle, it gets softer.
- Body: What comes after the stroke. Higher keeps the note up, lower makes it fall away sooner.
- Focus: Which part of the stroke changes. Low is the thump, high is the click of the pick, and in the middle it is everything.
- Level: How loud the pedal is.

Tip: Put Isku before a distortion and turn Strike down if fast playing sounds too clicky.

## pakkanen

Pakkanen adds grit. It is also a good helper in front of an amp that already distorts: it takes away the boomy lows and pushes the rest.

- Drive: How much grit the pedal makes itself.
- Tone: Dark to bright.
- Tight: How much of the lows is cut before the grit. More makes palm mutes shorter and clearer.
- Level: How loud the pedal is, and so how hard it pushes the amp.

### Mode

- Tight: Made for low riffs into a distorted amp.
- Bite: Lifts the treble and gives an uneven, old-style bite.
- Green: Pushes the middle, and some of your clean sound stays under the grit.
- Gold: Mixes a clean sound with a distorted one. More Drive means less of the clean one.
- Blues: Soft and uneven. It cleans up when you play softer or turn down the volume on your guitar.
- Boost: Makes you louder with little grit. Here Tone adds treble.

Tip: For heavy riffs, keep Drive low and Level high. The amp does the rest.

## ahjo

Ahjo is a full distortion. It has its own tone knobs, so it is a whole sound by itself.

- Gain: How much distortion.
- Low: The lows after the distortion.
- Mid: The middle after the distortion.
- High: The treble after the distortion.
- Level: How loud the pedal is.

### Mode

- Forge: Thick and loud, with a rounded top like a speaker's. It works with the amp switched off too.
- Saw: Strong in the middle, rough as a chainsaw.
- Rodent: Hard and grainy. High goes from very dark to sharp.
- Box: A cranked British-style amp in a small box. It breaks up late and softly.

Tip: Play Ahjo into a clean amp first. If it gets muddy, turn the pedal's Low down before you touch the amp.

## halla

Halla is a fuzz. The sound is torn, thick and rude, and it changes a lot with how you play.

- Fuzz: How much fuzz.
- Tear: Starves the circuit. Soft notes choke, sputter and die early.
- Body: Low is thin. High is big and heavy.
- Tone: Dark to bright.
- Level: How loud the pedal is.

### Mode

- Torn: Ragged. The end of the note breaks up.
- Round: An old, simple fuzz. It cleans up when you play softer.
- Wall: Thick, with a long sustain.
- Octave: Adds a note one octave higher. It works best with single notes high on the neck.

Tip: Turn down Tear if chords fall apart. Turn it up if you want them to.

## railo

Railo adds new notes to yours. It can play an octave below or above, play a harmony that fits the key, or bend everything like a pedal under your foot.

- Down: In Octaves, how loud the octave below is. In Harmony, which note is added below. In Bend, how far the pitch goes down.
- Up: In Octaves, how loud the octave above is. In Harmony, which note is added above. In Bend, how far the pitch goes up.
- Dry: How loud your own notes are.
- Tone: Dark to bright, for the added notes.

### Mode

- Octaves: Chords work too. Low octaves make one guitar feel like two.
- Harmony: Adds a second or third guitar that stays in the key. Play one note at a time. On a chord the added voices go to the octave.
- Bend: Moves the pitch while you turn Down or Up. Automate the knob, and Railo becomes a pedal you rock with your foot. If both are up, they pull against each other.

### Key

- Follow: Listens to what you play and finds the key by itself. Give it a few notes first.
- Hold: Keeps the key it found last.
- *: These tell Harmony the key. The first name is major, the second is minor.

Tip: Key only works in Harmony. If you know the key of the song, choose it. A key that Railo found by itself isn't saved with the project.

## kide

Kide makes your guitar sound like an old game or a broken sampler. It follows how loud you play, so the end of a note is as crushed as its start.

- Bits: How fine the steps of the sound are. Lower is rougher.
- Rate: How often the sound is measured. Lower is rougher, with strange tones that ring along.
- Tone: Dark to bright.
- Blend: How much of the crushed sound you hear.
- Level: How loud the pedal is.

Tip: Keep Blend near the middle, and the notes stay clear under the dirt.

## avanto

Avanto is a filter: it lets one part of the sound stand out and moves it. That is what a wah pedal does.

- Frequency: Where the filter stands, or the lowest point it starts from when it moves by itself.
- Peak: How narrow and loud that spot is. More makes it speak.
- Amount: How far the filter moves. In By hand this knob does nothing.
- Speed: In By hand, how quickly the filter follows the Frequency knob. In Playing, how soon it falls back. In In time, how fast it moves with the song.
- Blend: How much of the filtered sound you hear.

### Mode

- By hand: You move Frequency yourself, with the mouse or with automation.
- Playing: Each stroke opens the filter. Hit harder, and it opens further.
- In time: The filter moves by itself, in time with the song.

Tip: Leave By hand in a fixed place, with some Peak, for a wah that is parked halfway.

## tuisku

Tuisku turns the volume up and down in time with the song. It can shake softly or chop hard.

- Depth: How far the sound goes down.
- Speed: How fast, in steps of the song. Left is slow, right is fast.
- Shape: Changes the pattern. What it does depends on the mode, see below.
- Swing: Moves every second step later, so the pattern swings.
- Blend: How much of the chopped sound you hear.

### Mode

- Tremolo: The sound goes up and down. Shape goes from soft waves to hard on and off.
- Stutter: Catches one short step of your playing and repeats it. Shape says how many steps a group has.
- Gate: Cuts the sound into slices. Shape is how long each slice stays open.
- Harmonic: The lows and the highs take turns. It sways more than it chops.

Tip: Strum one long chord and let Tuisku play the rhythm.

## revontuli

Revontuli puts slow movement into the sound, from a soft shimmer to a spinning speaker. Its speed is free. It doesn't follow the song.

- Speed: How fast it moves.
- Depth: How far it moves.
- Feedback: Feeds the effect back into itself. More gives a stronger, more ringing color. In Rotary it is how much the wooden box rings.
- Color: Moves the effect to another part of the sound. What it does depends on the mode, see below.
- Blend: How much of the effect you hear.

### Mode

- Phaser: A soft sweep. Color says where it sits, from low to high.
- Flanger: A sweep like a jet plane. Color says how long its very short delay is.
- Chorus: Makes one guitar sound like a few. Higher Color is darker and looser.
- Lamp vibe: An old throb, uneven like a lamp that gets brighter and darker.
- Rotary: A speaker that spins in a box. Speed goes from slow to fast. Color goes from the drum below to the horn above.

Tip: In Rotary, turn Blend all the way up to hear only the spinning speaker.

## napa

Napa makes parts of the sound louder or softer. In the middle, a knob does nothing. Only Low cut works another way.

- Low cut: Takes away everything below a point. All the way down is off. Turning it up moves the point higher.
- Low: The thump and the weight.
- Low mid: Where a guitar sounds warm, or muddy.
- High mid: Where the pick is, and where a solo cuts through.
- High: The edge and the fizz.
- Level: How loud the pedal is.

Tip: Turning something down often helps more than turning something up. Try Low mid a little below the middle when the song is full.

## kaiku

Kaiku repeats what you play. The repeats can lock to the song or run free.

- Time: How far apart the repeats are. In time moves in steps of the song. Free slides from very short to long.
- Repeats: How many you hear before they are gone.
- Tone: Dark to bright, for the repeats.
- Drift: Lets the pitch of the repeats waver, like an old tape machine.
- Duck: Turns the repeats down while you play and lets them come up when you stop.
- Blend: How loud the repeats are. Up to the middle, your own sound stays as it is.

### Mode

- In time: The repeats follow the tempo of the song. If a step is too long for the pedal, it plays half of it.
- Free: You set the time by ear.

### Voice

- Clean: Clear repeats that go from side to side.
- Tape: Warm repeats. When you turn Time, the pitch bends as on a real tape.
- Bucket: Dark and a little noisy. The longer the time, the darker it gets.
- Drum: Three repeats at once, from three heads on a spinning drum. They make a pattern.

Tip: In Tape, Bucket and Drum, the last part of Repeats keeps singing by itself. Turn it back down to stop it.

## usva

Usva puts your guitar into a space, from a small room to a drone that doesn't end.

- Size: How big the space is.
- Decay: How long it rings.
- Tone: Dark to bright, for the space.
- Pre-delay: A short wait before the space answers. It keeps your notes clear.
- Blend: How loud the space is. Up to the middle, your own sound stays as it is.

### Mode

- Room: A natural room.
- Frozen: Holds what rings at that moment, and keeps it until you choose another mode. You can play over it.
- Plate: Thick and even from the first moment.
- Hall: A very large space with a long tail.
- Hall 1978: An early digital hall. Its tail moves and is a little grainy, almost like a choir.
- Spring: The drip and splash from inside an old guitar amp.

Tip: To freeze a chord, let it ring, and then choose Frozen. Automate the menu to do it in a song.

## hoyry

Höyry is a steam engine under your fingers. Hold a note, and steam builds up behind it. Let go, and it hisses out. If you don't play, there is no steam.

- Steam: How much steam there is.
- Pressure: How soon it builds. Bending a string makes it build faster.
- Whistle: A whistle that joins in when you hold a single note.
- Valve: The psst at the end, when you let go.
- Tone: Dark to bright, for the steam.
- Blend: How loud the steam is next to your guitar.

### Mode

- Kettle: The steam builds in one long breath.
- Locomotive: The steam comes in puffs, in time with the song.

Tip: Hold one note, wait for the whistle, and stop the string with your hand.

## jarvenjaa

Järvenjää lets your strokes hit a frozen lake. Each stroke sends a chirp through the ice, and it comes back from far away.

- Crack: How hard your strokes hit the ice.
- Ice: How long each chirp is. More is a longer, deeper fall.
- Distance: How long it takes until the chirp comes back.
- Repeats: How often it comes back. Every time it is stretched a little more.
- Tone: Dark to bright, for the ice.
- Blend: How loud the ice is. Up to the middle, your own sound stays as it is.

### Mode

- Strokes: Only the start of each stroke goes into the ice.
- Always: Everything you play goes through the ice.

Tip: Play short, muted strokes with space between them.

## kaamos

Kaamos takes the pick away. Chords rise slowly out of nothing, or stay under you like a pad while you play over them.

- Rise: How slowly the sound comes up.
- Hold: How long it rings on. In the Hold mode it can stay for a very long time.
- Width: How far it spreads to the sides.
- Tone: Dark to bright, for the added sound.
- Blend: How much of it you hear. In Hold, your own sound stays as it is up to the middle.

### Mode

- Rise: Every chord swells in without its attack.
- Hold: Let a chord ring for a moment, and Kaamos takes it over. Then play single notes on top. A new chord takes the place of the old one.

Tip: In Hold, play the chord, leave it alone, and start your solo. Switch the pedal off to end the pad.

## kantele

Kantele is a set of strings that nobody touches. They ring along when you play a note they know.

- Ring: How long they ring.
- Touch: How easily they answer. Low needs a firm stroke.
- Range: Low strings, high strings, or something between.
- Tone: Dark to bright, for the strings.
- Blend: How loud they are. Up to the middle, your own sound stays as it is.

### Mode

- Scale: All strings that fit the key of the song may ring along.
- Chord: Only the notes that you play ring on.

### Key

- Follow: Listens to what you play and finds the key by itself.
- Hold: Keeps the key it found last.
- *: These tune the strings to one key. The first name is major, the second is minor.

Tip: Key only works in Scale. Play short notes with space between them, and listen to what stays in the air.
