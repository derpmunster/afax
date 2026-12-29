# Look and feel

ÄfÄX is **one instrument with twenty-four faceplates**. The controls sit in the same places on every effect; the plate, its colors and one working instrument change. The full brief is [docs/prompts/DESIGN.md](prompts/DESIGN.md).

Screenshots of every effect are in [docs/gallery](gallery). To make them again on Linux: `xvfb-run -a build/afax_screenshots docs/gallery`.

## Rules
- **One typeface**, IBM Plex Sans Condensed, in four sizes and three weights (`src/ui/Type.h`).
- **Eight colors per faceplate** in `src/effects/EffectRegistry.cpp`; every tint is mixed from them in `src/ui/Theme.cpp`. The signal color marks only what is on or sounding.
- **Flat.** No glows, gradients, drop shadows, pills, faded pictures behind the controls, or decoration that means nothing. A texture may carry the theme only where text stays readable.
- **One main control** per effect is larger than the rest (`mainControlOf` in `src/ui/Look.cpp`).
- **A knob shows what you set; a bead on its ring shows what it does.** While Amount or Motion hold a control somewhere else, the bead travels there and the pointer stays.
- **The chain along the top is neutral.** The strip is near black on every effect (`ChainBar::Colours`), and each tile wears its own effect's header color. The chosen one has a white frame, one that is off is gray with an empty square.
- **Instruments tell the truth.** An object from the theme shows one real value, beside a graph of the real sound or setting. Nothing moves by itself.
- **Humor lives in the words and the object**, never in the controls: "Pencils down (bypassed)", "Out for coffee (bypassed)".
- Everything lines up on a 24 px margin at 900 × 684 (84 for the chain, 600 for the effect), and scales as one drawing from 75 % to 200 %.

`tests/LookTests.cpp` checks contrast (7:1 for text, 4.5:1 for quiet text, 3:1 for signals), that no label or menu entry is cut off, and that no two controls overlap, for every effect in both views.

## The twenty-four
| Effect | Theme | Object | What it shows | Graph | Header edge |
|---|---|---|---|---|---|
| Monistaja | Office | An office copier | One sheet in the tray for every voice; the scanning light follows the chorus | Pitch of each voice | The printer's color bar |
| Kaikuu | Submarine | A sonar screen in a brass port | The sweep follows the delay time; each echo is a contact | The echoes, their level and timing | A riveted brass strip |
| Kaivo | A well | A cut through a stone well | The bucket hangs deeper the longer the decay | How the sound fades | A rope |
| Väpättäjä | Propeller cap | The cap, with its propeller | The propeller turns once per sweep | The notches of the comb right now | A red band |
| Piu-Pau | Retro laser gun | A tin ray gun | The rings leave the muzzle with the sweep | The phaser's notches right now | Three chrome lines |
| Räyhääjä | Suomirock | A valve amplifier whose scale goes to 11 | The needle follows Drive | The waveform after the amplifier | Orange stitching on leather |
| Murskaaja | Construction site | A ball breaker and a brick wall | The harder the crushing, the fewer bricks are left | The waveform after crushing | Barrier tape |
| Nakkimuki | The nakkimuki itself | A striped cup of little hot dogs | It fills with Fat | The waveform after fattening | A line of mustard |
| Kuri-Kalle | Accountant | An adding machine with its paper tape | It prints how much was cut | The level, with the cut part in red | Green-bar ledger paper with punched edges |
| Shhh! | Isolation room | A "Quiet please" studio sign | It turns red while something is hushed | The level, with the hushed part on top | Acoustic foam |
| PaineKompura | Tire compressor | A pressure dial, 0 to 20 dB | The needle is the gain reduction | Level and reduction over five seconds, with the threshold to drag | A chrome line |
| MultiKompro | Recycling center | A press with three sorted bales | Each bale gets flatter with its band's reduction | What is taken off each band | The three sorting colors |
| Maisteri | University | A book in green cloth | The curve is the instrument | Tonal balance and EQ | Two gold foil lines and a red ribbon |
| Iikuu | IQ test | Squared exam paper | The curve is the answer | Spectrum before and after, and EQ | The red margin |
| Löyly | Smoke sauna | A stove with stones and a thermometer | Warmth heats it from 60 to 110 °C; Grain makes the steam rise | The waveform, warmed | The edge of the bench |
| Suodatin | Car garage | Steel and tread plate | The curve is the instrument | Filter response and spectrum | Hazard tape |
| Peikko | Troll in the forest | A troll among the trees at night | It grows from goblin to giant with Formant, and Freeze brings the morning that turns it to stone | The note that comes in and the one that goes out; in Drums and Texture, the pieces and where they were taken from | Moss |
| Takakontti | Boot of a green car | Eetu's emerald saloon from behind, with a subwoofer in its boot and a Finnish number plate | The lid stands higher the more Boost asks for and shakes with the bass, and the cone moves with it | How much the lows are lifted, and the level of the bass and its overtones | A chrome bumper |
| Viritys | Tuned moped | The handlebar and tank of a moped, seen by its rider | The big hand of the speedometer is the note that comes out, the thin one the note that was sung; the throttle turns with the level, and the key is in the ignition while Find Key listens | The sung line and the tuned one over the notes of the scale | Racing stripes |
| Tuiske | Blizzard | A windsock on a fell, beside a red cabin | The sock fills and the snow flies with what is added at the top right now, so on an S both drop; the drift on the ground grows with Crush | What is added at every frequency, now and at most, with what S Guard holds back and Crush does beside it | Drifted snow |
| Portsari | Disco door | The street side of a disco: a wine-red door in a dark wall, the DISKO sign (dark while bypassed), a rope and a price list for the cloakroom | The bouncer, in a black polo with the yellow tag of a Finnish *järjestyksenvalvoja* (JV). A gloved palm held up and the door shut while the gate is; an arm out and the door as far open as the gate is | The level against the line at the door, colored while somebody gets in; drag the line to set Threshold | Velvet rope |
| Hanuri | Dance pavilion | A Finnish summer dance (*lavatanssit*): a pink evening plate, a dark green header with a string of bunting, and the stage by the lake | The accordion. Its bellows open as far as the pitch is moved, the button of the interval lights up, and one lamp of the string burns for every echo you can hear | Each echo in time and pitch: a dot for the left voice, a ring for the right | Bunting |
| Majakka | Lighthouse | A red and white lighthouse on a rock at night, with its lamp out and the sun up while bypassed | The beam goes round with the tremolo and points at you at its loudest; in Pan it points to the side where the sound is. The sea left and right is as bright as the lows there are loud, and the sky as bright as the highs | How much gets through over the whole way round, for lows and highs or left and right, with a line where the beam is now | A red band |
| Hella | Kitchen stove | An enamel stove from the seventies, with a red pot on it | Each knob has its ring: it glows with what it adds and goes blue with what it takes away. The pot stands on Drive and steams as far as Drive bends the sound; the four small knobs stand where the real ones do | The curve of all knobs, with Low and Low Cut alone beside it when both are up | The hem of a checked tea towel |

Each one is a file in `src/ui/faceplates/`. Icons are in `src/ui/Pictograms.cpp`, all drawn on the same 48-unit grid.

No theme uses a hockey club, a band's name, a logo or anyone else's artwork.
