# Third-party notices

ÄfÄX itself is freeware (see [LICENSE.txt](LICENSE.txt)). It is built with the
components below, each under its own license. Only the typeface is stored in
this repository (`assets/fonts`, with its license): CMake downloads the rest at
pinned versions when you configure the build.

## Shipped inside the plugins

| Component | Used for | License |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) 8.0.15 | Audio engine, plugin formats, user interface | [JUCE 8 End User License Agreement](https://juce.com/legal/juce-8-licence/), Starter tier (JUCE is also offered under AGPLv3, which ÄfÄX does not use) |
| VST 3 SDK, bundled with JUCE | VST3 plugin format | MIT, © Steinberg Media Technologies GmbH |
| Audio Unit SDK, bundled with JUCE (macOS) | AU plugin format | Apache 2.0, © Apple Inc. |
| HarfBuzz, bundled with JUCE | Text shaping | "Old MIT" license |
| SheenBidi, bundled with JUCE | Text direction | Apache 2.0 |
| zlib, libpng and the IJG JPEG library, bundled with JUCE | Compression and images | zlib license, zlib/libpng license, Independent JPEG Group license |
| FLAC and Ogg Vorbis, bundled with JUCE | Reading audio files, such as your own cabinet in Räyhääjä | BSD-style licenses |
| [IBM Plex Sans Condensed](https://github.com/IBM/plex) | All text in the window | SIL Open Font License 1.1, © 2017 IBM Corp. with Reserved Font Name "Plex". Included unmodified. |
| [CLAP](https://github.com/free-audio/clap) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | CLAP plugin format | MIT |
| FL Studio plugin SDK, from the [fpsdk](https://crates.io/crates/fpsdk) 1.0.3 package | Native FL Studio plugin (Windows) | Package: MIT, © Tonika. The SDK's C++ files are © Image-Line Software and are used as published for FL Studio plugin developers. |

The full license texts for the components bundled with JUCE are listed in
JUCE's [LICENSE.md](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md)
and sit next to each component in the JUCE source.

## Shipped inside the Windows installer

| Component | Used for | License |
|---|---|---|
| [Inno Setup](https://jrsoftware.org/isinfo.php) 6 | The installer and uninstaller themselves | Inno Setup License, © 1997-2026 Jordan Russell, portions © 2000-2026 Martijn Laan |

## Used only to build and test, not shipped

| Component | Used for | License |
|---|---|---|
| [Catch2](https://github.com/catchorg/Catch2) | Unit tests | Boost Software License 1.0 |
| [pluginval](https://github.com/Tracktion/pluginval) | Plugin checks in CI | GPLv3 (run as a separate program) |

## SIL Open Font License 1.1 (IBM Plex Sans Condensed)

```
Copyright © 2017 IBM Corp. with Reserved Font Name "Plex"

This Font Software is licensed under the SIL Open Font License, Version 1.1.

This license is copied below, and is also available with a FAQ at: http://scripts.sil.org/OFL


-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded,
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the corresponding
Copyright Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to promote, endorse or advertise any
Modified Version, except to acknowledge the contribution(s) of the
Copyright Holder(s) and the Author(s) or with their explicit written
permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM
OTHER DEALINGS IN THE FONT SOFTWARE.

```
