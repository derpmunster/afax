# Themes

Each effect borrows **colours, city and mood only** from a Finnish hockey club. No logos, crests, wordmarks, mascots or official names appear in the UI artwork. All graphics are original. Tappara and Ilves are never used.

Starting palettes live in `src/effects/EffectRegistry.cpp`. **Verify each against the club's official colours before release** and record the source here.

Screenshots of every theme: `docs/gallery/` (regenerate with `xvfb-run build/afax_screenshots docs/gallery` on Linux, or run `afax_screenshots` directly on Windows/macOS).

## Shared hockey elements
- Controls come first. They sit on a dark ice surface with only faint markings (centre red line, blue lines, centre circle, faceoff circles) and the effect's jersey number painted in the corner.
- The header scoreboard shows the jersey number and name, plus a live readout: gain reduction, LUFS, delay time, assistant advice, "ON ICE", or "IN THE PENALTY BOX (BYPASSED)".
- The effect selector is an LED scoreboard panel (amber text, dot grid, team-colour frame).
- Red goal lamp in the header lights when the effect is active.
- Header is a jersey band with shoulder stripes; crossed-sticks mark beside the wordmark.
- Every control has a jersey nameplate label in the team colour. Knobs are pucks with knurled edges.
- Toggle buttons are pills with a faceoff dot that lights red when on.
- Gain reduction shows on a scoreboard readout over a bar.
- Global controls (Input, Delta, Mix, Output, meters) sit on the dasher boards (glass edge, team stripes, yellow kick plate).
- Every effect has a jersey number (#01 to #14) and is shown as "Name (Type)".

| Effect | Club | Direction | Signature element (planned) | Verified |
|---|---|---|---|---|
| Iikuu | HIFK | Red, navy, white; big-city arena glow | Spotlight sweep over the EQ curve | ☐ |
| MultiKompro | Kärpät | Black, yellow; northern cold, precise | Frost-edged band dividers | ☐ |
| Maisteri | Leijonat | Blue, white, gold | Gold lion-crest frame, flag-cross layout | ☐ |
| PaineKompura | Ässät | Red, black, white | Playing-card frame around the GR meter | ☐ |
| Kaikuu | TPS | Black, white; old port city | Tape reels / archival film look | ☐ |
| Kaivo | Lukko | Blue, white, red accent; seaside old town | Wood-panel texture, wave-shaped decay view | ☐ |
| Väpättäjä | Jokerit (90s) | Retro 90s arena | CRT scanlines, jester-inspired pattern | ☐ |
| Piu-Pau | Pelicans | Blues and white; lakeside | Swirling water ripple LFO display | ☐ |
| Räyhääjä | JYP | Red, black; industrial heat | Glowing filament drive meter | ☐ |
| Murskaaja | KooKoo | Orange, black; playful | Pixel/8-bit scoreboard display | ☐ |
| Nakkimuki | KalPa | Yellow, black; warm, greasy | Grill-smoke animation on the Fat knob | ☐ |
| Kuri-Kalle | SaiPa | Yellow, black; brick wall | Goaltender "wall" ceiling line | ☐ |
| Shhh! | Vaasan Sport | Red, white; coastal, surgical | Clean spectral sibilance highlight | ☐ |
| Monistaja | Jukurit | Blue, yellow; lakeside summer night | Rows of singers, one per voice | ☐ |
| Löyly | Finnish sauna (not a club) | Smoke-darkened wood, amber lantern light, glowing stove | Wall boards, bench top under the controls, thermometer readout, stove stones as the on/off light | ☑ |
| Suodatin | Car mechanic's garage (not a club) | Gunmetal steel, oil-filter orange, hazard yellow | Pegboard wall, hazard stripes, workbench and diamond plate, dashboard readout with a cutoff needle, check-engine lamp, oil-filter icon | ☑ |

All text/background pairs must meet WCAG AAA contrast (enforced by `RegistryTests`).
