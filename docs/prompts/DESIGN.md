# ÄfÄX design prompt: a professional look and feel

> **Carried out in v0.6.0, history.** The rules that came of it are in [themes.md](../themes.md). It speaks of 16 effects; there are 24.

2026-12-22. Asked for by Eetu; the living copy is this Claude Doc (the owner has it). What came of it is in [../themes.md](../themes.md).

This prompt runs after the 16 new looks are drawn and before v0.6.0 is built.

## The job

You are a senior UI and graphic designer who has shipped audio plugins and printed work: packaging, signage, record sleeves. Redesign the ÄfÄX interface so that a working producer trusts it at first sight and can find any control without searching.

The idea is **one instrument, sixteen faceplates**. The layout, type and controls are the same everywhere. Each effect has its own material, colours and one working instrument taken from its theme.

What has to stay:

- Eetu’s theme for every effect, and the icons he named, such as the copy machine and the propeller cap.
- Names shown as “Name (English type)”. No hockey, no band names or logos, no “inspired by” text.
- Every parameter, preset and sound. This is a visual change only, and old projects open as before.
- The 3:2 window that scales from 75 % to 200 %, Simple and Advanced, and at most eight controls in Simple (Maisteri keeps its ten).
- Everything drawn in code. The backdrop is drawn once and cached, so the interface stays light on the CPU.

## What looks amateur today

These come from the current screens at 100 %. Fix every one.

1. **The labels shout.** Each control has a filled, bright bar above it, so the label is louder than the knob and its value.
2. **The name appears three times** in the top 100 pixels: readout, effect menu and title.
3. **Everything is a pill.** Tabs, switches and one-time commands look the same, though they behave differently.
4. **One template, sixteen tints.** Every effect is a dark window with a rounded, outlined box and one bright accent.
5. **Wallpaper behind the controls.** Faint cranes, planets and spinners sit under the knobs, where they add noise and say nothing.
6. **Empty space without a purpose.** In Simple, one row of knobs floats in the middle of a large blank panel. In Maisteri, the knobs shrink to 30 pixels.
7. **Nothing lines up.** Menus and switches sit at different heights from the knobs beside them.
8. **Controls that mislead.** A Tone knob at 0 % shows a half-full arc, because it fills from the left instead of from the centre. Stereo Phase reads “90.00” with no unit.
9. **Text that doesn’t fit**, such as “SMOOTH OUT…”.
10. **Black boxes with amber text** in every theme, left over from the scoreboard.
11. **The computer’s default font**, in bold italics and capitals, which also differs between Windows and Mac.

## AI design habits to avoid

Most of these are named in two designers’ lists ([60 signs](https://supercharge.design/blog/60-signs-of-ai-slop-in-ui-design), [seven defaults](https://world.hey.com/kostac/spot-the-slop-a-ui-designer-s-guide-to-fixing-ai-defaults-4c448c9c)). None is wrong once. Used everywhere without a reason, they are what makes a design look generated.

| Habit | Do this instead |
| --- | --- |
| Dark background with one neon accent | Let the material choose the colour. Mix light, coloured and dark faceplates across the set. |
| Glows, blooms and soft halos | Lamps are flat: a bright colour when on, a dark one when off. |
| Gradients on every surface | Flat colour. Shading only on a part that is round in real life. |
| Rounded, outlined boxes inside boxes | One faceplate. Separate groups with space, then with one thin line if space isn’t enough. |
| Pill buttons | Give tabs, switches, menus and commands four different shapes. |
| Same size, weight and spacing for everything | One main control, clearly larger. Helpers are smaller and quieter. |
| Ghosted pictures and random texture | One drawing per effect, and it shows a real value. |
| Capitals and monospaced type for “tech” feel | Sentence case in one proportional typeface, with figures of equal width. |
| Decorative status lights and badges | A light only where something is on, off, listening or clipping. |
| Everything centred | A left edge and a shared grid. |
| Stock symbols | The specific thing: a Finnish student cap for Maisteri, never a mortarboard. |
| Jokes everywhere | One dry line per effect, in its instrument. Never in warnings or errors. |

## The design system

Build this first, in shared code. A faceplate may only choose its colours, material and drawings.

### Layout

- An 8-pixel grid with 24-pixel outer margins at 900 × 600.
- **Header:** icon, effect name and type as one large menu, then the preset, then on/off. The name appears once.
- **Instrument:** a wide strip under the header in Simple. It is the theme’s drawing and a working display at the same time. Effects with a curve or a level history use that graph as their instrument. Advanced shrinks the instrument or drops it to make room.
- **Controls:** equal columns from the left margin. Labels share one line, control centres share one line, and values share one line, whatever the control is.
- **Footer:** input, output and mix, with the comparison and level tools between them, on the same columns.

### Type

- One open-licence family built into the plugin, so Windows and Mac match. It needs Ä and Ö, a narrow cut and figures of equal width. Try Barlow first, and test it at real size before settling.
- Four sizes: name 26, value 15, label 13, small print 11. Nothing below 11.
- The value is stronger than its label. Capitals only for short marks such as IN and OUT.

### Colour

- Five roles per faceplate: plate, header, ink, quiet ink and signal. Signal is only for values and things that are on.
- Red means clipping in every theme. A faceplate that is red itself marks clipping in white.
- Text contrast at least 4.5:1, and 7:1 for values and the name.

### Controls

- **Knob:** a solid cap with one pointer line and a thin scale around it. Three sizes. Two-way controls fill from the centre.
- **Menu:** a flat field with a small arrow, in the faceplate’s own colours.
- **Switch:** a square lamp and its label. It looks on or off without reading it.
- **Command** (Save, Undo, Set Level): a plain key with square corners.
- **Tabs** (Simple and Advanced): words with a bar under the active one.
- Every control has a normal, hover, pressed, keyboard-focus and disabled state.
- When bypassed, the instrument rests and signal colours turn to quiet ink. The controls stay readable.

### Drawing style

- Flat shapes in the faceplate’s colours, one line weight, and light from the top left.
- Icons share one size, one line weight and one level of detail. Each must be recognisable at 32 pixels.
- A material may have real structure, such as boards, tread plate, squared paper or foam wedges. It stays quiet under text.

### Words

- Sentence case and plain words. Every number has its unit.
- “Line change” becomes “Compare”, since the hockey is gone. The four buttons work as before.
- Drop the jersey numbers from the effect menu.

## The sixteen faceplates

Six light, four coloured and six dark, so the effects are told apart before the name is read.

| Effect | Faceplate | Instrument and what it shows |
| --- | --- | --- |
| Iikuu | Light: squared exam paper, ballpoint blue | The EQ curve, drawn like a pen line on the paper |
| MultiKompro | Light: concrete grey, sorting colours | One bin per band; the press comes down with that band’s gain reduction |
| Maisteri | Green book cloth, gold foil | Tonal balance and loudness, set like a page from a textbook |
| PaineKompura | Red tank enamel, white lettering | A large pressure dial for gain reduction, beside the level history |
| Kaikuu | Dark: submarine grey-green, phosphor | A sonar scope; the beam turns once per echo |
| Kaivo | Dark: wet slate, moonlit water | A cut through the well; the bucket hangs deeper with a longer decay |
| Väpättäjä | Toy blue, primary colours | The propeller turns with the sweep |
| Piu-Pau | Light: mint enamel, chrome, red | The ray gun’s rings follow the sweep |
| Räyhääjä | Denim, orange stitching | An amplifier meter for Drive; the scale goes to eleven |
| Murskaaja | Dark: asphalt, road-sign yellow header | The ball swings into a wall that loses bricks as the sound is crushed |
| Nakkimuki | Light: striped paper cup, ketchup red | The cup fills with sausages as Fat rises |
| Kuri-Kalle | Light: green-bar ledger paper, red ink | The level history as a ledger; what goes over the limit is cut off in red |
| Shhh! | Dark: grey foam, almost no colour | A sound wave that flattens as the esses are taken down |
| Monistaja | Light: office-machine plastic, process blue | Sheets coming out of the copier, one per voice |
| Löyly | Dark: smoke-sauna boards (kept) | The thermometer |
| Suodatin | Dark: garage steel (kept) | The filter curve |

## How to work

1. Take pictures of every effect in Simple, Advanced, with Focus open and with the preset list open. These are the “before” set.
2. Build the design system and prove it on two opposites: Monistaja (light) and Kaikuu (dark). Send Eetu both pictures and keep going.
3. Roll it out to the other 14, then the preset list, save window, menus and tooltips.
4. Review all 16 side by side, write down every fault, and fix them. Do at least three rounds.
5. Update the manual, the tests, the gallery and the demo reel.

## Checks before it is done

- [ ] **Blur:** with the picture blurred, the main control and the instrument still stand out first.
- [ ] **Name hidden:** each effect is recognisable from its faceplate alone.
- [ ] **Greyscale:** on, off and bypassed are still clear without colour.
- [ ] **Lined up:** a script confirms that labels, control centres and values share their lines.
- [ ] **Nothing cut off:** a script confirms that no label, value or preset name is squeezed or shortened at any window size.
- [ ] **Contrast:** a test checks every faceplate against the limits above.
- [ ] **No glows, pills or ghosted pictures** left in the code.
- [ ] **Speed:** the open window uses no more CPU than v0.5.0’s.
- [ ] **Sound:** output is identical to the build before the redesign.
- [ ] **Honest report:** say what was checked on real screens and what nobody has looked at on Windows or Mac yet.
