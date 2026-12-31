# Third-party notices

Poljin is built with the components below, each under its own license.

## Shipped inside the plugins and the app

| Component | Used for | License |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) 8.0.15 | Audio engine, plugin formats, window | [JUCE 8 End User License Agreement](https://juce.com/legal/juce-8-licence/), Starter tier (JUCE is also offered under AGPLv3, which Poljin does not use) |
| VST 3 SDK, bundled with JUCE | VST3 plugin format | MIT, © Steinberg Media Technologies GmbH |
| Audio Unit SDK, bundled with JUCE (macOS) | AU plugin format | Apache 2.0, © Apple Inc. |
| HarfBuzz, bundled with JUCE | Text shaping | "Old MIT" license |
| SheenBidi, bundled with JUCE | Text direction | Apache 2.0 |
| zlib, libpng and the IJG JPEG library, bundled with JUCE | Compression and images | zlib license, zlib/libpng license, Independent JPEG Group license |
| FLAC and Ogg Vorbis, bundled with JUCE | Reading audio files, such as your own cabinet | BSD-style licenses |
| [Inter](https://github.com/rsms/inter), a subset | All text in the window | SIL Open Font License 1.1, text below |
| [CLAP](https://github.com/free-audio/clap) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | CLAP plugin format | MIT |
| [Neural Amp Modeler Core](https://github.com/sdatkinson/NeuralAmpModelerCore) 0.6.2 | Playing your own amp capture | MIT, © 2023 Steven Atkinson, text below |
| [JSON for Modern C++](https://github.com/nlohmann/json) 3.12.0 | Reading captures | MIT, © Niels Lohmann, text below |
| [Eigen](https://gitlab.com/libeigen/eigen) 5.0.1 | Arithmetic for captures | [Mozilla Public License 2.0](https://www.mozilla.org/MPL/2.0/). Its files are unchanged, and their source is at [this commit](https://gitlab.com/libeigen/eigen/-/tree/bc3b39870ecb690a623a3f49149a358b95c5781d) |
| FL Studio plugin SDK, from the [fpsdk](https://crates.io/crates/fpsdk) 1.0.3 package | Native FL Studio plugin (Windows) | Package: MIT, © Tonika. The SDK's C++ files are © Image-Line Software and are used as published for FL Studio plugin developers. |

The full license texts for the components bundled with JUCE are listed in JUCE's
[LICENSE.md](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md) and sit next to each component in the JUCE source.

## Shipped inside the Windows installer

| Component | Used for | License |
|---|---|---|
| [Inno Setup](https://jrsoftware.org/isinfo.php) 6 | The installer and uninstaller themselves | Inno Setup License, © 1997-2026 Jordan Russell, portions © 2000-2026 Martijn Laan |

## Used only to build and test, not shipped

| Component | Used for | License |
|---|---|---|
| [pluginval](https://github.com/Tracktion/pluginval) | Plugin checks | GPLv3 (run as a separate program) |
| [ngspice](https://ngspice.sourceforge.io) | Reference curves of circuits | BSD |
| [Guitar-TECHS](https://zenodo.org/records/14963133) | Guitar recordings for measuring | CC BY 4.0 |

## MIT License (Neural Amp Modeler Core, JSON for Modern C++)

Copyright (c) 2023 Steven Atkinson

Copyright (c) 2013-2025 Niels Lohmann

```
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## SIL Open Font License 1.1 (Inter)

```
Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter)

SIL OPEN FONT LICENSE

Version 1.1 - 26 February 2007

PREAMBLE

The goals of the Open Font License (OFL) are to stimulate worldwide development of collaborative font projects, to support the font creation efforts of academic and linguistic communities, and to provide a free and open framework in which fonts may be shared and improved in partnership with others.

The OFL allows the licensed fonts to be used, studied, modified and redistributed freely as long as they are not sold by themselves. The fonts, including any derivative works, can be bundled, embedded, redistributed and/or sold with any software provided that any reserved names are not used by derivative works. The fonts and derivatives, however, cannot be released under any other type of license. The requirement for fonts to remain under this license does not apply to any document created using the fonts or their derivatives.

DEFINITIONS

"Font Software" refers to the set of files released by the Copyright Holder(s) under this license and clearly marked as such. This may include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the copyright statement(s).

"Original Version" refers to the collection of Font Software components as distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting, or substituting — in part or in whole — any of the components of the Original Version, by changing formats or by porting the Font Software to a new environment.

"Author" refers to any designer, engineer, programmer, technical writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS

Permission is hereby granted, free of charge, to any person obtaining a copy of the Font Software, to use, study, copy, merge, embed, modify, redistribute, and sell modified and unmodified copies of the Font Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components, in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled, redistributed and/or sold with any software, provided that each copy contains the above copyright notice and this license. These can be included either as stand-alone text files, human-readable headers or in the appropriate machine-readable metadata fields within text or binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font Name(s) unless explicit written permission is granted by the corresponding Copyright Holder. This restriction only applies to the primary font name as presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font Software shall not be used to promote, endorse or advertise any Modified Version, except to acknowledge the contribution(s) of the Copyright Holder(s) and the Author(s) or with their explicit written permission.

5) The Font Software, modified or unmodified, in part or in whole, must be distributed entirely under this license, and must not be distributed under any other license. The requirement for fonts to remain under this license does not apply to any document created using the Font Software.

TERMINATION

This license becomes null and void if any of the above conditions are not met.

DISCLAIMER

THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM OTHER DEALINGS IN THE FONT SOFTWARE.
```
