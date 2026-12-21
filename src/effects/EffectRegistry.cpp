#include "EffectRegistry.h"

namespace afax
{

// clang-format off
static const std::array<EffectInfo, numEffects> effects {{
    //  id                          key              name                                category                       inspiration        bg          panel       primary     secondary   accent      text
    { EffectId::iikuu,          "iikuu",         "Iikuu",                            "Parametric EQ",               "HIFK",            { 0xff0b1430, 0xff16224a, 0xffd2122e, 0xff1d3f8f, 0xffffffff, 0xffffffff } },
    { EffectId::moltibandi,     "moltibandi",    "MultiKompro",                        "Multiband Compressor",        "K\xc3\xa4rp\xc3\xa4t", { 0xff0d0d0d, 0xff1c1c1c, 0xffffcc00, 0xff3a3a3a, 0xffffffff, 0xfff2f2f2 } },
    { EffectId::masteri,        "masteri",       "Maisteri",                         "Mastering Suite",             "Leijonat",        { 0xff061a40, 0xff0c2a63, 0xff1e5bd8, 0xfff5f7fb, 0xffd4af37, 0xffffffff } },
    { EffectId::presoori,       "presoori",      "PaineKompura",                     "Compressor",                  "\xc3\x84ss\xc3\xa4t", { 0xff120707, 0xff241010, 0xffd71920, 0xff111111, 0xfff4f4f4, 0xfff4f4f4 } },
    { EffectId::diilei,         "diilei",        "Kaikuu",                           "Delay",                       "TPS",             { 0xff0a0a0a, 0xff1e1e1e, 0xfff0f0f0, 0xff5a5a5a, 0xffc8b27a, 0xfff0f0f0 } },
    { EffectId::riiverbi,       "riiverbi",      "Kaivo",                            "Reverb",                      "Lukko",           { 0xff07182e, 0xff0f2b4f, 0xff2a6fdb, 0xffe8eef7, 0xffc9302c, 0xffffffff } },
    { EffectId::flainsari,      "flainsari",     "V\xc3\xa4p\xc3\xa4tt\xc3\xa4j\xc3\xa4", "Retro Flanger",               "Jokerit (90s)",   { 0xff120a18, 0xff22142e, 0xffe0262f, 0xff7a3fb0, 0xff00e5ff, 0xfff7f0ff } },
    { EffectId::feisseri,       "feisseri",      "Piu-Pau",                          "Phaser",                      "Pelicans",        { 0xff081a2b, 0xff0f2d47, 0xff3fa9f5, 0xff1b4f8a, 0xffffffff, 0xffeef7ff } },
    { EffectId::dissari,        "dissari",       "R\xc3\xa4yh\xc3\xa4\xc3\xa4j\xc3\xa4", "Distortion",                  "JYP",             { 0xff100606, 0xff1f0c0c, 0xffe2231a, 0xff0d0d0d, 0xffff8a00, 0xfff7eeee } },
    { EffectId::bittikrassari,  "bittikrassari", "Murskaaja",                        "Bitcrusher",                  "KooKoo",          { 0xff101010, 0xff1e1e1e, 0xffff6a13, 0xff2b2b2b, 0xff7cff4f, 0xfff5f5f5 } },
    { EffectId::nakkimuki,   "nakkimuki",  "Nakkimuki",                     "Fattener",                    "KalPa",           { 0xff15110a, 0xff2a2114, 0xffffc20e, 0xff111111, 0xffd9622b, 0xfffff6e0 } },
    { EffectId::limitteri,      "limitteri",     "Kuri-Kalle",                       "Hard Limiter",                "SaiPa",           { 0xff0e0e0e, 0xff1d1d1d, 0xfff7d117, 0xff2c2c2c, 0xffffffff, 0xfff5f5f5 } },
    { EffectId::diiassari,      "diiassari",     "Shhh!",                            "De-Esser",                    "Vaasan Sport",    { 0xff1a0b0d, 0xff2c1418, 0xffd2232a, 0xfff4f4f4, 0xff8fb8de, 0xffffffff } },
    { EffectId::chorus,         "chorus",        "Monistaja",                        "Chorus",                      "Jukurit",         { 0xff071226, 0xff0e2144, 0xffffd200, 0xff1f4fa3, 0xff6cc0ff, 0xffffffff } },
    { EffectId::loyly,          "loyly",         "L\xc3\xb6yly",                    "Analog Warmth & Grain",       "Finnish sauna",   { 0xff1a110b, 0xff2e1e13, 0xffe8913a, 0xff7a4a2a, 0xffff5a1f, 0xfffff0dc } },
    { EffectId::suodatin,       "suodatin",      "Suodatin",                        "Filter",                      "Car garage",      { 0xff141618, 0xff262a2f, 0xffff7a1a, 0xff5b6673, 0xffffd21f, 0xfff2f2ee } },
}};
// clang-format on

const std::array<EffectInfo, numEffects>& getAllEffects() { return effects; }

const EffectInfo& getEffectInfo (EffectId id)
{
    return effects[static_cast<size_t> (id)];
}

std::string getFullDisplayName (EffectId id)
{
    const auto& info = getEffectInfo (id);
    return std::string (info.displayName) + " (" + std::string (info.category) + ")";
}

} // namespace afax
