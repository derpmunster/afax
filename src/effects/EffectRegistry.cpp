#include "EffectRegistry.h"

namespace afax
{

// clang-format off
static const std::array<EffectInfo, numEffects> effects {{
    //  id                          key              name                                            type                      theme                     plate       header      headerInk   ink         signal      second      third       knob
    { EffectId::iikuu,         "iikuu",         "Iikuu",                                        "Parametric EQ",          "IQ test",              { 0xfff5f7fa, 0xff24408e, 0xffffffff, 0xff1a2238, 0xff2447c5, 0xffd13b35, 0xfff0b429, 0xff22304f } },
    { EffectId::moltibandi,    "moltibandi",    "MultiKompro",                                  "Multiband Compressor",   "Recycling center",     { 0xffd5d8d3, 0xff2b5d3f, 0xffffffff, 0xff1c211e, 0xff1d6b41, 0xff2f6fb3, 0xff7a4a2b, 0xff262b28 } },
    { EffectId::masteri,       "masteri",       "Maisteri",                                     "Mastering Suite",        "University",           { 0xff1f4034, 0xff162e25, 0xfff0d998, 0xfff5f0e0, 0xffe6bd5c, 0xfff5f0e0, 0xffa83232, 0xffe9dfc6 } },
    { EffectId::presoori,      "presoori",      "PaineKompura",                                 "Compressor",             "Tire compressor",      { 0xff9a1f1a, 0xff741410, 0xfffff6ea, 0xfffff3e6, 0xffffd24a, 0xfff3efe6, 0xff1d1d1f, 0xfff1ebe0 } },
    { EffectId::diilei,        "diilei",        "Kaikuu",                                       "Delay",                  "Submarine sonar",      { 0xff1e2a2a, 0xff2f403e, 0xffe9f1ea, 0xffdfe9e2, 0xff74e39a, 0xffc9a25a, 0xffe8563a, 0xffb9c4bd } },
    { EffectId::riiverbi,      "riiverbi",      "Kaivo",                                        "Reverb",                 "Stone well",           { 0xff1f2831, 0xff131920, 0xfff0f4f7, 0xffe8edf2, 0xffa9cdf0, 0xff6d8a5c, 0xffe7b765, 0xffc3cad1 } },
    { EffectId::flainsari,     "flainsari",     "V\xc3\xa4p\xc3\xa4tt\xc3\xa4j\xc3\xa4",        "Retro Flanger",          "Propeller cap",        { 0xff1c52a2, 0xfff4c52f, 0xff1b1b1f, 0xffffffff, 0xffffd23a, 0xffe23d34, 0xff37b06a, 0xfff7f7f5 } },
    { EffectId::feisseri,      "feisseri",      "Piu-Pau",                                      "Phaser",                 "Retro laser gun",      { 0xffbfe0d3, 0xffcf3a2c, 0xffffffff, 0xff14302b, 0xffbd2f20, 0xff71848d, 0xfff4c33c, 0xff1f2f2c } },
    { EffectId::dissari,       "dissari",       "R\xc3\xa4yh\xc3\xa4\xc3\xa4j\xc3\xa4",         "Distortion",             "Suomirock",            { 0xff2b4566, 0xff191512, 0xfff4ecdb, 0xfff6f0e2, 0xfff5a02e, 0xffc9b48a, 0xffc4392f, 0xffe9dcbc } },
    { EffectId::bittikrassari, "bittikrassari", "Murskaaja",                                    "Bitcrusher",             "Construction site",    { 0xff2f2f2e, 0xfff3b61d, 0xff191817, 0xfff4f1ea, 0xfff3b61d, 0xffb4552f, 0xffe9e6de, 0xffd8d4ca } },
    { EffectId::nakkimuki,     "nakkimuki",     "Nakkimuki",                                    "Fattener",               "Hot dog cup",          { 0xfff5efe2, 0xffc42a20, 0xfffff8ea, 0xff2a1613, 0xffc42a20, 0xffefb321, 0xffa85a34, 0xff2a1613 } },
    { EffectId::limitteri,     "limitteri",     "Kuri-Kalle",                                   "Hard Limiter",           "Accountant's ledger",  { 0xffeaf1e4, 0xff234a39, 0xfff3f7ee, 0xff1c2a22, 0xffb3261e, 0xffb9d3b4, 0xffc99a2e, 0xff26352d } },
    { EffectId::diiassari,     "diiassari",     "Shhh!",                                        "De-Esser",               "Isolation room",       { 0xff3b3e42, 0xff292b2e, 0xfff0efec, 0xfff0efec, 0xffe8e2d2, 0xff232527, 0xffe8574a, 0xff1b1d1f } },
    { EffectId::chorus,        "chorus",        "Monistaja",                                    "Chorus",                 "Office",               { 0xffdedbd2, 0xff4c5156, 0xffffffff, 0xff202326, 0xff0a6f9e, 0xffc43a7e, 0xffd9a400, 0xff2a2d30 } },
    { EffectId::loyly,         "loyly",         "L\xc3\xb6yly",                                 "Analog Warmth & Grain",  "Finnish sauna",        { 0xff4a2f1e, 0xff2b1a10, 0xfffff0dc, 0xfffff0dc, 0xfff2a74c, 0xff8a5a34, 0xffe9602f, 0xffd9b98a } },
    { EffectId::suodatin,      "suodatin",      "Suodatin",                                     "Filter",                 "Car garage",           { 0xff3a4047, 0xff1c1f22, 0xfff1f2ee, 0xfff1f2ee, 0xffff9336, 0xffffcf24, 0xffc8cdd2, 0xff15181b } },
    { EffectId::peikko,        "peikko",        "Peikko",                                       "Pitch & Formant",        "Troll in the forest",  { 0xff392a52, 0xff20162f, 0xfff2ebdd, 0xfff5f0e6, 0xffffb84d, 0xff7fa650, 0xffb79a6d, 0xffd9cde8 } },
    { EffectId::takakontti,    "takakontti",    "Takakontti",                                   "Bass Booster",           "Boot of a green car",  { 0xffdcb163, 0xff075741, 0xfff6ead2, 0xff1d140e, 0xff7c1712, 0xffc9cdd0, 0xff9c6f2b, 0xff241a14 } },
    { EffectId::viritys,       "viritys",       "Viritys",                                      "Pitch Correction",       "Tuned moped",          { 0xfff2a04e, 0xff2a2320, 0xfffff3e2, 0xff160e0a, 0xff0f4470, 0xffc9cdd0, 0xff8f3a12, 0xff241a14 } },
    { EffectId::tuiske,        "tuiske",        "Tuiske",                                       "Vocal Air",              "Blizzard",             { 0xffd3e0e9, 0xff1d3247, 0xfff4f9fc, 0xff0f1d2b, 0xffb63a12, 0xfff8fbfd, 0xff5b7f99, 0xff1b2c3d } },
    { EffectId::portsari,      "portsari",      "Portsari",                                     "Gate",                   "Bouncer at the door",  { 0xff4b1c2c, 0xff17131a, 0xfff8ece6, 0xfff8ece6, 0xffff8fb0, 0xffcfa65a, 0xff7a4038, 0xffeadccb } },
    { EffectId::hanuri,        "hanuri",        "Hanuri",                                       "Detune & Pitch Echo",    "Dance pavilion",       { 0xfff2b8a0, 0xff1f4a3c, 0xfffff6e6, 0xff2a1210, 0xff93162c, 0xfffbf1da, 0xff1f4a3c, 0xff3a1a18 } },
    { EffectId::majakka,       "majakka",       "Majakka",                                      "Tremolo",                "Lighthouse",           { 0xff14505e, 0xfff2ece0, 0xff12303a, 0xfff4f7f5, 0xffffd45e, 0xffd8402f, 0xff9bd6df, 0xfff2ece0 } },
    { EffectId::hella,         "hella",         "Hella",                                        "Vintage EQ",             "Kitchen stove",        { 0xff454d20, 0xfff1ead6, 0xff22260f, 0xfff9f5e6, 0xffffb35c, 0xfff1ead6, 0xffff6a2a, 0xfff1ead6 } },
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
