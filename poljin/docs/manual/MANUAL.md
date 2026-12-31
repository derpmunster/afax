<!-- The manual. tools/manual/build_manual.py fills in the words in {{double brackets}} from Poljin itself, and takes these notes out.
A picture is ![what it shows](its name). Numbers, names and defaults that the program knows are never typed here. -->
<div class="top" markdown="1">

# Poljin

Manual · Version {{VERSION}}

</div>

Poljin is a pedalboard for your guitar, with an amp and a cabinet. It has {{PEDALS}} pedals and {{BOARDS}} ready boards. It runs as a plugin inside a music program, or as an app on its own.

You don't have to read this from front to back. Read *First sound*, then play. Come back when you want to know what a knob does.

![Poljin with a ready board](window)

{{CONTENTS}}

## First sound

1. Plug your guitar into your audio interface.
2. Open Poljin in your music program, or open the app.
3. Click **Set input** and strum hard for five seconds.
4. Click **Choose a board** and pick one.
5. Play, and turn the five quick knobs.

## Installing

### Windows

You need Windows 10 or newer, 64-bit.

1. Close your music program.
2. Open `Poljin-Windows-x64-Setup.exe`.
3. Click through the pages. Everything is chosen from the start. Take away what you don't want.

If Windows says *Windows protected your PC*, click **More info**, then **Run anyway**. The installer isn't signed, so Windows can't say who made it.

| What | Where it goes |
|---|---|
| The app | `C:\Program Files\Poljin`, and the Start menu |
| VST3 plugin, for most music programs | `C:\Program Files\Common Files\VST3` |
| FL Studio plugin | `Plugins\Fruity\Effects\Poljin` in the folder of each FL Studio |
| CLAP plugin | `C:\Program Files\Common Files\CLAP` |

**A new version of Poljin:** run the new installer. It replaces the old one. Your songs and your own boards stay.

**A new FL Studio:** run the installer again, because each FL Studio has its own folder.

**To remove Poljin:** open Windows **Settings**, then **Apps**, then **Installed apps**. Find Poljin and choose **Uninstall**.

### Mac

You need macOS 11 or newer.

<!-- if mac-installer -->
1. Close your music program.
2. Open `Poljin-macOS-Universal.pkg`.
3. Click through the pages. Everything is chosen from the start. Take away what you don't want.

| What | Where it goes |
|---|---|
| The app | Applications |
| VST3 plugin, for most music programs | `/Library/Audio/Plug-Ins/VST3` |
| Audio Unit, for Logic Pro and GarageBand | `/Library/Audio/Plug-Ins/Components` |
| CLAP plugin | `/Library/Audio/Plug-Ins/CLAP` |
| This manual and the uninstaller | `/Library/Application Support/Poljin` |

**A new version of Poljin:** open the new installer. It replaces the old one. Your songs and your own boards stay.

**To remove Poljin:** open the folder in the last line of the table, and then `Uninstall Poljin.command`.
<!-- else -->
1. Close your music program.
2. Unpack the zip file.
3. Move each file to its folder. For the plugin folders, open the **Go** menu in the Finder, choose **Go to Folder** and paste the path.

| File | Where it goes |
|---|---|
| `Poljin.app` | Applications |
| `Poljin.vst3` | `~/Library/Audio/Plug-Ins/VST3` |
| `Poljin.component` | `~/Library/Audio/Plug-Ins/Components` |
| `Poljin.clap` | `~/Library/Audio/Plug-Ins/CLAP` |
<!-- end -->

If the Mac says that it can't check Poljin, click **Done**. Open **System Settings**, then **Privacy & Security**. Scroll down to the message about Poljin, click **Open Anyway** and confirm. Poljin isn't signed, so the Mac can't say who made it.

### Finding it in your music program

**FL Studio:** open the **Options** menu, then **Manage plugins**, and click **Find installed plugins**. You may see Poljin twice: once in FL Studio's own format and once as VST3. They are the same Poljin. Use one of them in a song and stay with it. A song remembers which one it was made with.

Add Poljin to the mixer track that your guitar comes in on.

**Other music programs:** let the program look for new plugins. Put Poljin on your guitar track as an effect. Turn on monitoring for that track, or you won't hear yourself.

## Set input

Pedals and amps react to how loud your guitar is. Some guitars are much louder than others. **Set input** evens that out.

![Set input listens while you play](input)

1. Click **Set input** at the top.
2. Strum all the strings as hard as you ever will, for five seconds.
3. Poljin turns the **Input** knob for you and says where it is now.

Do this again when you change guitars. No board changes Input, so you only have to do it once.

If it says **Waiting for sound**, the music program isn't sending anything. Press play, or turn on monitoring. If it says **No guitar was heard**, check the cable and the volume on your guitar, and try again.

Input goes up to {{INPUT_DB}} dB each way. If Poljin says that this is as far as it goes, turn the gain on your audio interface instead.

## The window

![The bar at the top](bar)

From left to right, the bar at the top has:

- **Undo** and **Redo.** They take back a pedal you moved, a board you loaded, or a change of version. They don't take back a turned knob.
- **The board.** Click its name to open the list. The arrows go to the board before and after it.
- **1 to {{VERSIONS}}.** The versions of your sound. See *Versions*.
- **Tuner.**
- **Set input** and the **Input** knob: how loud your guitar goes in.
- **Output:** how loud Poljin is.

Below the bar is your board, in two rows. Read it like text: the sound goes from left to right through the upper row, and then through the lower one. Under the board are the five quick knobs. At the bottom is the shelf with all pedals.

Hold the mouse over anything, and the line under the board says what it does.

Drag a corner of the window to make it bigger or smaller.

### Turning knobs

| To do this | Do this |
|---|---|
| Turn a knob | Drag it up or to the right. Down or left turns it back. |
| Turn it finely | Hold **Shift** while you drag. |
| Turn it with the wheel | Hold the mouse over it and scroll. |
| Put it back where it was at first | Right-click it and choose **Reset**. In some music programs you see their own menu instead. Then press **Delete** while the knob is chosen. |

Most knobs go from 0 to 10.

### Without a mouse

| Key | What it does |
|---|---|
| **Tab** | Goes to the next control |
| **Arrow keys** | On the board: choose a pedal. On a knob: turn it. |
| **Ctrl** or **Cmd** and an arrow | Moves the chosen pedal |
| **Enter** | Switches the chosen pedal on or off. On the shelf: puts it on the board. |
| **Delete** | Puts the chosen pedal back on the shelf. On a knob: resets it. |
| **Esc** | Goes back out |
| **Ctrl** or **Cmd** and **Z** | Undo. With **Shift**, redo. |
| **Ctrl** or **Cmd** and **F** | In the list of boards: search |

Some music programs keep a few of these keys for themselves.

## The board

![An empty board](empty)

When you open Poljin for the first time, the board has only an amp and a cabinet. **Start here** shows two ways to begin.

| To do this | Do this |
|---|---|
| **Add a pedal** | Drag it from the shelf to its place. Or double-click it, and it goes to where such a pedal usually stands. |
| **Move it** | Drag it by its name. Everything else makes room. |
| **Switch it on or off** | Click its lamp. |
| **Take it away** | Drag it down to the shelf. Its knobs stay as they are, for when you want it back. |
| **Reset it** | Right-click it and choose **Reset its knobs**. |

![The shelf](shelf)

Up to {{MOST}} pedals fit on the board. You can use each pedal twice. The second one has a 2 after its name and its own knobs.

The amp and the cabinet always stand together, and nothing fits between them. Pedals can stand before the amp or after the cabinet. You can switch the amp or the cabinet off with its lamp.

### Which order?

There is no wrong order. This is a usual one, and a good place to start:

1. Gate, compressor, wah
2. Overdrive, distortion, fuzz
3. The amp and the cabinet
4. Equalizer, chorus and other movement
5. Delay
6. Reverb

> Put a delay before a distortion once, and then after it. Before, the repeats melt together and get dirty. After, they stay clear.

## The quick knobs

![The quick knobs under the board](quick)

The five quick knobs change many things at once. Each one moves the knobs that matter on the board you have.

{{QUICK_USUAL}}

- In the middle, a quick knob changes nothing.
- They add to your own settings. The knobs on the pedals don't turn, and nothing gets lost.
- They don't touch the Level knobs, Input or Output. The sound can still get a little louder or softer when there is more or less grit.
- If a quick knob has nothing to move, it is dim. Hold the mouse over any of them to read what it moves right now.

Some ready boards come with their own choice of what the quick knobs move. The *Boards Reference* lists it for each. Right-click a quick knob and choose **Back to the usual** if you want the list above instead.

## Ready boards

![The list of boards](boards)

Click the name in the bar to open the list. There are {{BOARDS}} boards in {{NUMCATEGORIES}} groups.

- **All** shows everything. **Yours** shows the boards you saved.
- **Search** looks for names, styles, uses and pedals. Type a pedal's name to see where it is used.
- Click a board to load it. The list stays open, so you can go on listening.
- **Close**, or **Esc**, closes it.

A board changes the pedals, the amp, the cabinet and Output. It leaves Input alone, and it puts the quick knobs back in the middle. Didn't like it? Click **Undo**.

### Your own boards

**Save as** keeps what you hear now. Give it a name, and say what it is for if you like. If you don't choose a group, it goes to *{{OWN_CATEGORY}}*. You find it again under **Yours**, in every song.

**Save** writes your changes into the board of yours that is loaded. Ready boards can't be changed, so there you use **Save as**.

**Rename** and **Delete** work on your own boards. Songs that already use a board stay as they are, even when you delete it.

If you had turned the quick knobs, the saved board has what they did in its own knobs. The quick knobs are back in the middle, and it sounds the same.

An own amp isn't kept in a board, and an own cabinet's recording isn't either. The song keeps them. If you load a board and its recording isn't there, a card says which one is missing and what you hear instead. See *Your own amp* and *Your own cabinet*.

Each board is a small file that ends with `{{BOARD_END}}`. You can copy it to another computer or give it to a friend. They are here:

| System | Folder |
|---|---|
| Windows | `%APPDATA%\Poljin\Boards` |
| Mac | `~/Library/Application Support/Poljin/Boards` |

## Versions

The numbers **1 to {{VERSIONS}}** in the bar are for trying things out. Each one is a whole setup of its own: pedals, order, amp and all knobs.

1. Make a sound you like in version 1.
2. Click **2**. It begins as a copy.
3. Change something.
4. Click **1** and **2** in turn, and listen.

To copy a version onto another, right-click the number you want to fill, and choose the one to copy. The song saves all of them.

Input stays the same in all versions. So does the recording in Own cabinet.

## The tuner

![The tuner, a little flat](tuner)

Click **Tuner** and play one string at a time. The big letter is the note. **Flat** means too low, so tighten the string. **Sharp** means too high, so loosen it. When it says **In tune**, go to the next string.

Nobody hears you while the tuner is on. Click **Close** to play on.

It listens to your guitar before all pedals, so you can leave them on. The A is at 440 Hz.

## The amps

<div class="beside" markdown="1">

![An amp](amp)

<div markdown="1">

Click the name of the amp to choose another. If you change nothing, it is **{{AMP_USUAL}}**.

{{AMPS}}

</div>

</div>

All amps have the same knobs:

{{AMP_KNOBS}}

> For a clean sound, turn Gain down and Master up. For a distorted one, do it the other way around.

### Your own amp

There are programs that take a capture of a real amp and save it as a file that ends with `.nam`. Poljin can play such a file.

1. Click the name of the amp and choose **Load your own amp...**
2. Choose the file. The amp says **Loading...** for a moment.
3. If the capture has a cabinet in it already, switch Poljin's cabinet off.

**Gain** is now how loud your guitar goes into the capture, and **Master** is how loud it comes out. **Sag** does nothing, because the capture has its own. The tone knobs work as usual.

A file may be up to {{OWNAMP_MOST}} MB. Files up to {{OWNAMP_KEPT}} MB are saved inside your song. For bigger ones the song only remembers where the file is, so don't move or delete it. If the file is gone, the amp says **Load your amp again**. Until then you hear the clean amp.

A few captures are too big to be played live. Poljin says so when you choose one.

## The cabinet

<div class="beside" markdown="1">

![A cabinet](cabinet)

<div markdown="1">

The cabinet is the box with the speakers. It changes the sound as much as the amp does. Click its name to choose another. If you change nothing, it is **{{CABINET_USUAL}}**.

{{CABINETS}}

</div>

</div>

### The microphones

In front of the speaker stand two microphones. Drag them.

- **Across** goes from the center of the speaker to its edge. The center is bright. The edge is dark.
- **Down** goes away from the speaker. Close is full in the lows. Farther away is leaner.

Mic 2 is silent at first. Turn up **Blend** to hear it with mic 1.

{{MICS}}

> Too sharp? Before you turn Treble down, drag the microphone a little toward the edge.

### Your own cabinet

You can load a recording of a cabinet, often called an impulse response or IR.

1. Click the name of the cabinet and choose **Load your own cabinet...**
2. Choose a WAV file, mono or stereo.

Poljin uses its first {{OWNCAB_MS}} milliseconds and sets its loudness to fit. The recording is saved in your song, so you may move the file afterwards. Its microphone is already in the recording, so Poljin's microphones are dim and do nothing.

All versions of a song share one recording. Until you load one, you hear the 2x12 open.

## The pedals

Each pedal has a short text, its knobs and a tip. *At first* is where a knob stands when you put the pedal on the board.

{{PEDALS_TEXT}}

## The app

The app is Poljin without a music program. It is made for playing right now. It has one strip more, at the top.

![The strip of the app](app-strip)

- **Turn sound on** and **Turn sound off.** You hear nothing until you turn the sound on. That way nothing howls by surprise.
- **Open file** and **Save file.** They keep all of Poljin in one file that ends with `{{SUFFIX}}`: the board, all versions, Input and your own cabinet. It's what a music program saves with a song. A board that you save with **Save as** is something else. It is a single sound, and you find it in the list of boards.
- **Audio settings.** Where your guitar comes in, and where you listen.

The app remembers how you left it, so you don't have to save when you close it. It can only be open once.

### Audio settings

![You see these settings when you open the app for the first time](app-welcome)

| Row | What to choose |
|---|---|
| **Driver** | How Windows talks to your interface. See *Less delay on Windows*. A Mac doesn't show it. |
| **Input device** | The audio interface your guitar is plugged into. |
| **Guitar is on** | The socket on it. If the bar doesn't move when you play, try the other one. |
| **Output device** | Where you listen. |
| **Outputs** | Which pair of sockets. You see this row only if there is more than one pair. |
| **Sample rate** | Leave it as it is. |
| **Buffer** | Smaller means less delay. If it crackles, choose a bigger one. |

At the bottom you read how long the sound takes from your string to your ear. Under about 10 ms, most players don't notice it.

### Headphones and howling

If your input is a microphone, or the one in your computer, use headphones. Through speakers, the microphone hears the sound again and again, and it howls. The app warns you when the input looks like a microphone.

If it howls: click **Turn sound off**, and then find out why.

Bluetooth headphones add a delay that Poljin can't remove. Use a cable.

### Less delay on Windows

Poljin has no ASIO, so its **Driver** list doesn't show the driver of your interface. This is what to do instead:

1. Choose **{{DRIVER_SHORT}}**. It comes first, and other programs can still play.
2. Make **Buffer** smaller, one step at a time, until it crackles. Then go one step back.
3. Still too slow? Try **{{DRIVER_SHORTEST_NAME}}**. While Poljin runs, no other program can play.
4. Do you have a music program with ASIO? Use Poljin there as a plugin. It then uses that program's driver.

Use the same interface for your guitar and for listening. Two different devices need more delay.

### Nothing comes in

Your computer may keep Poljin away from the input.

- **Windows:** open **Settings**, **Privacy & security**, **Microphone**, and allow desktop apps.
- **Mac:** open **System Settings**, **Privacy & Security**, **Microphone**, and allow Poljin.

### Tempo

Pedals that follow the song run at the tempo in the strip, from 40 to 240 beats per minute (BPM). Drag the number, or click it and type, or click **Tap** in time with the music.

## Songs and automation

Your music program saves all of Poljin with the song: every pedal and knob, the order, all versions, Input and your own cabinet. It saves a small own amp too. For a big one it saves where the file is.

If a song comes from a newer Poljin, a card lists the pedals that yours doesn't know. You hear the rest, and what is missing stays in the song when you save it.

Every knob, menu and lamp can be automated, also the quick knobs. Poljin has {{PARAMS}} of them, with names that begin with the pedal's name. The second copy of a pedal has a 2 in its name.

- Automation follows the pedal. If you move the pedal to another place, it still works.
- The order of the pedals, your own files and the choice of a board or a version can't be automated.
- In your music program, a knob may read 0.00 to 1.00 where Poljin's window says 0 to 10. It is the same knob.

> One knob is often enough. Automate the quick knob **Space**, and let it rise into the last note before the chorus.

Pedals that follow the song take its tempo from your music program.

Poljin makes the sound {{LATENCY}} samples late, which is less than {{LATENCY_MS}} ms. Your music program evens that out by itself.

## When something is wrong

**I hear nothing.** Look at the guitar's volume and the cable. Is the **Tuner** on? It makes the output silent. In a music program, turn on monitoring for the track. In the app, click **Turn sound on**.

**I hear my guitar twice.** You hear it once through Poljin and once straight from your interface. Turn off direct monitoring on the interface, or in its own program.

**It comes late.** Make the buffer smaller, in the app or in your music program. See *Less delay on Windows*.

**It crackles.** Make the buffer bigger. Close other programs. Switched-off pedals and pedals on the shelf need very little of the computer.

**It hums or hisses.** Put **Routa** first on the board and turn up its Threshold. Turn away from the computer and its power supply. Less Gain makes less noise.

**It's distorted when it should be clean.** Do **Set input** again. Turn the amp's Gain down. If your interface has a light that says clip or turns red, turn its gain down first.

**It's thin or weak.** Do **Set input** again. Is the cabinet on? Is the first microphone far from the speaker?

**It's harsh and buzzing.** Is the cabinet on? A distorted amp without one sounds like that. Two cabinets one after the other sound dull, so also check that your own amp capture doesn't bring its own.

**My music program can't find Poljin.** Let it look for plugins again. If you installed a new FL Studio, run Poljin's installer again.

**A board is missing.** In the list, look under **Yours**. If you see **Which files?**, click it. It says which files can't be read, and why.

**A repeat doesn't end.** Kaiku's Repeats is all the way up, or Usva is on Frozen, or Kaamos is holding a chord. Turn it down, or switch the pedal off.

## What isn't there yet

- **MIDI.** A foot controller can't switch pedals directly. Your music program may be able to turn its messages into automation.
- **ASIO in the app.** See *Less delay on Windows*.
- **Your own choice of what a quick knob moves.** Ready boards have it, but you can't set it in the window.
- **Undo for a single knob.** Versions help here: copy your sound to **2** before you turn many knobs.
- **More than one own cabinet in a song.**
{{NOT_READY}}

## Credits

Poljin's home is eetusalin.fi.

Poljin is free, for personal and commercial work, and the music you make with it is yours. You may share the unchanged installers and zip files free of charge. You may not sell Poljin or change it and pass it on. The whole license is in `LICENSE.txt`, beside this manual.

Poljin is made with work by others. Thank you.

| What | What it does in Poljin | License |
|---|---|---|
| JUCE 8.0.15 | The plugin formats and the window | JUCE 8 End User License Agreement |
| VST3 SDK, with JUCE | The VST3 plugin | MIT, © Steinberg Media Technologies GmbH |
| Audio Unit SDK, with JUCE | The plugin for Mac programs that use Audio Units | Apache 2.0, © Apple Inc. |
| HarfBuzz and SheenBidi, with JUCE | Text | Old MIT license, Apache 2.0 |
| zlib, libpng and the IJG JPEG library, with JUCE | Pictures | zlib license, libpng license, IJG license |
| FLAC and Ogg Vorbis, with JUCE | Sound files | BSD-style licenses |
| CLAP and clap-juce-extensions | The CLAP plugin | MIT |
| Inter, a part of it | The letters in the window and in this manual | SIL Open Font License 1.1, © 2016 The Inter Project Authors |
| Neural Amp Modeler Core 0.6.2 | Plays your own amp | MIT, © 2023 Steven Atkinson |
| Eigen 5.0.1 | Arithmetic for it | Mozilla Public License 2.0. Its files are unchanged, and they are at eigen.tuxfamily.org. |
| JSON for Modern C++ 3.12.0 | Reads the file of your own amp | MIT |
| fpsdk 1.0.3 | The plugin in FL Studio's own format | MIT. The files of the FL Studio SDK in it are © Image-Line Software. |
