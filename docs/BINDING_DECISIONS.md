# Decisions that bind

The decisions to know before you build anything here, in a line each. Reasons, figures and what was rejected are in [DECISIONS.md](../DECISIONS.md) under the number. Decisions about one effect only are not listed: look in its index under "Single effects" when you work on that effect.

**Owner** marks what the owner chose. The others were made while building; they can be questioned with better measurements, not in passing.

## What ÄfÄX is
- One plugin with all effects, up to eight in a chain: D71 (owner). A plugin only, no standalone app: D70 (owner).
- VST3 and CLAP on both systems, AU on the Mac, the native FL Studio plugin on Windows only, until it can be tested on a Mac: D2, D9 (owner).
- Freeware, source to look at but not open source: D12 (owner). Installers aren't signed: D65 (owner).

## People's songs
- Parameters are registered up front and only added to: D3. Another name for an effect changes only what is shown: D10 (owner).
- A list grows only with its old positions kept: D39, D118.
- A finished song keeps its sound: D83. Clear faults are mended for everybody: D45, D46, D60, D78, D102.
- Added effects reach the host by 32 Stack Controls. All parameters of eight places were rejected: thousands (about 3,400 on 2026-12-23; for today's figure, eight times `wc -l fl/FlParamIds.inc`, roughly), and a control by place would mean another one after a move. The first effect keeps its list for older projects: D72.

## Sound
- The pitch stays unless bending it is the point: D18 (owner).
- The same at every sample rate and buffer size: D83, D84. Working at 48 kHz inside was rejected, for its latency and the lost highs.
- Input drives the effect, Output comes after the blend, and Bypass leaves both out: D5, D60.
- A key input that is chosen and not connected does nothing: D20.
- Latency is known before the first block and doesn't move while a sound control moves: D48, D75.
- Every effect rests in silence, and nobody hears it: D101. Nothing sounds out of silence: D102.
- Motion follows the song's position, so a bounce repeats itself: D38. Amount goes by one list per effect: D37.
- Faster code gives the same sound, proven sample by sample: D81.

## Models of old gear
- No maker's name anywhere, published figures named, and what is judgment called judgment: D12, D118, D130, D150, D151, D165, D170.
- A model gets its own engine beside the old styles, which stay as they are: D68, D118, D130, D151.
- Controls that a model doesn't have step aside: D119.

## Presets and stacks
- As loud as what goes in, checked on many recordings at three levels: D33, D35, D57, D91.
- Names are frozen, the purpose stands beside them: D25. Look-alikes aren't wanted: D89.
- Takakontti has 16 presets at most and no Auto Gain: D79 (owner).
- Stacks: single drums before whole kits (D90, owner); every day vocals without tuning or another voice size (D116, owner); room that is dense from the start (D110); the sub stays put (D174, owner).
- Long, bright reverbs, and no jumps in Viritys, are what the owner likes: D123, D130 (owner).

## The window
- Flat faceplates with controls in the same places; one instrument that shows a real value; no hockey, no logos: D36 (owner).
- It draws nothing while nothing plays: D87.
- Every control has one sentence, from one source: D22.

## Working and releasing
- Builds and tests run on GitHub, not on the owner's computer: D13 (owner).
- Every release has two installers and two zips; the installers look before they touch anything: D61, D62. No C++ runtime has to be installed: D64.
- Agents make the reel, the owner approves it: D175 (owner). People are sent to the website: D176 (owner). US English: D178 (owner).
- Fixes to copied code are carried over by hand: D177 (owner). Poljin is a separate product: D179 (owner).
