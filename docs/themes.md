# Themes

Each effect borrows **colours, city and mood only** from a Finnish hockey club. No logos, crests, wordmarks, mascots or official names appear in the UI artwork. All graphics are original. Tappara and Ilves are never used.

Starting palettes live in `src/effects/EffectRegistry.cpp`. **Verify each against the club's official colours before release** and record the source here.

Screenshots of every theme: `docs/gallery/` (regenerate with `xvfb-run build/afax_screenshots docs/gallery` on Linux, or run `afax_screenshots` directly on Windows/macOS).

## Shared hockey elements
- Effect panel is a top-down rink: boards, kick plate, red goal lines, blue lines, dashed centre red line, centre circle, faceoff circles with hash marks, creases and nets, skate scratches.
- Hanging arena jumbotron shows the jersey number and name; reads "ON ICE", or "IN THE PENALTY BOX (BYPASSED)" when bypassed.
- Red goal lamp in the header lights when the effect is active.
- Header is a jersey band with shoulder stripes; crossed-sticks mark beside the wordmark.
- Knobs are pucks with knurled edges; controls sit on the dasher boards (glass edge, team stripes, yellow kick plate).
- Every effect has a jersey number (#01 to #13) and is shown as "Name (Type)".
- Crowd dots in the stands use the team colours.

| Effect | Club | Direction | Signature element (planned) | Verified |
|---|---|---|---|---|
| Iikuu | HIFK | Red, navy, white; big-city arena glow | Spotlight sweep over the EQ curve | ☐ |
| Moltibändi | Kärpät | Black, yellow; northern cold, precise | Frost-edged band dividers | ☐ |
| Mästeri | Leijonat | Blue, white, gold | Gold lion-crest frame, flag-cross layout | ☐ |
| Presööri | Ässät | Red, black, white | Playing-card frame around the GR meter | ☐ |
| Diilei | TPS | Black, white; old port city | Tape reels / archival film look | ☐ |
| Riiverbi | Lukko | Blue, white, red accent; seaside old town | Wood-panel texture, wave-shaped decay view | ☐ |
| Fläinsäri | Jokerit (90s) | Retro 90s arena | CRT scanlines, jester-inspired pattern | ☐ |
| Feisseri | Pelicans | Blues and white; lakeside | Swirling water ripple LFO display | ☐ |
| Dissari | JYP | Red, black; industrial heat | Glowing filament drive meter | ☐ |
| Bittikrässäri | KooKoo | Orange, black; playful | Pixel/8-bit scoreboard display | ☐ |
| Makkarafätti | KalPa | Yellow, black; warm, greasy | Grill-smoke animation on the Fat knob | ☐ |
| Limitteri | SaiPa | Yellow, black; brick wall | Goaltender "wall" ceiling line | ☐ |
| Diiässäri | Vaasan Sport | Red, white; coastal, surgical | Clean spectral sibilance highlight | ☐ |

All text/background pairs must meet WCAG AAA contrast (enforced by `RegistryTests`).
