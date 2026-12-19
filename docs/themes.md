# Themes

Each effect borrows **colours, city and mood only** from a Finnish hockey club. No logos, crests, wordmarks, mascots or official names appear in the UI artwork. All graphics are original. Tappara and Ilves are never used.

Starting palettes live in `src/effects/EffectRegistry.cpp`. **Verify each against the club's official colours before release** and record the source here.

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
