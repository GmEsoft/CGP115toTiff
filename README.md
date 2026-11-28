CGP115toTiff
=============

Tandy CGP-115 Plotter-to-TIFF Emulator

![CGP-115](cgp115.png)

Description
-----------

CGP115toTiff is an emulator for the Tandy CGP-115 color graphics printer/plotter. It converts text and graphics printer data into a multi-page TIFF file.

The generated TIFF pages use a 4-bit-per-pixel palette and PackBits (Macintosh RLE) compression. The CGP-115 pen model is reproduced with selectable black, blue, green, and red pens.

The emulator is written in C++98 and has been compiled with Visual Studio 2022.


Features
--------

- CGP-115 text and graphics modes;
- Built-in CGP-115 character font;
- Normal and double character sizes;
- Black, blue, green, and red pen drawing;
- Absolute and relative graphics movements, solid and dashed lines, text in graphics mode, character rotation, character sizing, and axis drawing;
- Line feed, reverse line feed, carriage return, form feed, backspace, and horizontal tab handling;
- CR/LF conversion options compatible with BASIC and TRS-80 printer output;
- Optional 2-, 3-, or 4-column output with one full-width printable area in each column;
- Input from a file or standard input, so printer output can be piped directly from a TRS-80 emulator or another program;
- A self-test/demo mode.


Usage
-----

```
Usage:   CGP115toTiff [options] [-i:InputFile[.txt]] -o:OutputFile[.tif]
         -i:Inputfile[.txt]   input source file (default: stdin)
         -o:Outputfile[.tif]  output TIFF file
Options: -D         Self-test/Demo page and exit
         -Q         Draw test graphics patterns
         -F:format  Paper format (A4, A3, Letter, Legal, Tabloid)
         -T:n       Top Lines
         -S         Skip lines at eject
         -2         Print on 2 columns per page
         -3         Print on 3 columns per page
         -4         Print on 4 columns per page
         -L         Lines per page [120]
         -P         Size factor (1=normal, 2=double)
         -Wn        Dot Weight (1-3)
         -C         CR=CR (default: CR=CR+LF)
         -U         CR=CR, LF=CR+LF (default: CR=CR+LF, LF=LF)
         -Sn        Skip n lines at end of page
```

Command-line switches may use `-` or `/`. Options documented with `:n` accept the value immediately after the colon, although the parser also tolerates forms such as `-Ln` and `-Wn`.

For example:

```
CGP115toTiff -i:input.txt -o:output.tif
CGP115toTiff -i:input.txt -o:output.tif -L:120 -W:2
basicg.exe ... 3>&1 1>&2 2>&3 | CGP115toTiff -o:test.tif -P:1 -W:1 -U
```

With no input file, the program reads standard input. On Windows, the TRS-80 BasicG output can therefore be piped directly to this program as in `basicg_cgp115.bat`.


Page and Column Options
-----------------------

`-L:n` sets the number of text lines per page. The default is 120.

`-T:n` sets the number of top lines initially skipped.

`-S:n` sets the number of lines skipped at the page boundary.

`-P:n` sets the initial text/graphics size factor. `1` is normal size and `2` is double size. The graphics `S` command can select character sizes from 1 through 64.

`-W:n` sets the dot weight from 1 to 3.

`-C` makes carriage return advance only the horizontal position.

`-U` makes carriage return return the cursor only and makes line feed act as CR+LF.

`-2`, `-3`, and `-4` divide the page into the requested number of full-width printable columns. Text wraps and graphics are clipped to the active column. Form feed or vertical page overflow advances to the next column; after the final column, the physical page is emitted. A final partial page is emitted at end of input.


Text Control Codes
------------------

| Dec | Hex | Description |
|---:|:---:|:------------|
| 8 | `08` | Backspace one character position |
| 9 | `09` | Horizontal tab; emulation stops every seven character positions |
| 10 | `0A` | Line feed |
| 11 | `0B` | Reverse line feed |
| 12 | `0C` | Form feed / advance column or eject page |
| 13 | `0D` | Carriage return; optionally followed by line feed |
| 17 | `11` | Exit graphics mode |
| 18 | `12` | Enter graphics mode |
| 29 | `1D` | Rotate to the next pen: black, blue, green, red |
| 32-127 | `20-7F` | Printable CGP-115 character |

Other control characters are ignored or reported on standard error.


Graphics Control Codes
----------------------

Graphics mode is entered with character 18 (`0x12`) and exited with character 17 (`0x11`) or with the `A` graphics command.

Graphics commands are line-oriented. Send a CR or LF to terminate and execute the command line.

| Command | Description |
|:--------|:------------|
| `A` | Abort graphics mode, move the pen to the left margin, and reset the graphics origin |
| `C0` | Select the black pen |
| `C1` | Select the blue pen |
| `C2` | Select the green pen |
| `C3` | Select the red pen |
| `D...` | Draw an absolute graphics line |
| `J...` | Draw a relative graphics line |
| `H` | Move the pen to the graphics home position |
| `I` | Set the graphics origin at the current position |
| `Ln` | Set line style `n` (`0` solid, `1-15` dashed) |
| `M...` | Move to an absolute graphics position |
| `R...` | Move by a relative graphics offset |
| `P...` | Print text characters at the graphics pen position |
| `Qn` | Set print direction: `0` right, `1` up, `2` left, `3` down |
| `S[n]` | Set character size `n`; `n` may be 0-63 |
| `Xaxis,step,interval` | Draw an X or Y axis with graduation marks |

Absolute and relative movement commands accept comma-separated coordinates. Coordinates are in the CGP-115 plotting coordinate system, and Y coordinates increase upwards.

For `X`:

- `axis=1` draws a horizontal axis;
- `axis=0` draws a vertical axis;
- `step` is the distance between graduation marks, from `-999` to `999`;
- `interval` is the number of steps, from `1` to `255`;
- a negative step draws toward the left or down.


Output
------

The TIFF output contains one or more pages. Each page is a palette-color image with PackBits compression. The end of input causes the final page to be emitted.

The image resolution is 508 dpi (200 dots per centimeter). The default page size is A4; `-F:format` selects A3, Letter, Legal, or Tabloid instead.

The program reports the number of emitted pages on standard error and exits with status `9` if no page was produced.

### Piegraph chart example:
![Piegraph](piegraph.png)

### Curves example:
![Curves](curves.png)


Building
--------

Install Visual Studio 2017 or later, or Visual Studio Build Tools, with the C++ x86/x64 build tools, change to `CGP115toTiff`, and run:

```
mk_CGP115toTiff.bat
```

The build script locates an installed toolchain using `vswhere.exe`, sets up the x86 compiler environment, calls `cl /EHsc CGP115toTiff.cpp`, runs the demo, and writes test TIFF files.


GPLv3 License
-------------

Created by Michel Bernard (michel_bernard@icloud.com) - <https://github.com/GmEsoft/CGP115toTiff>

Copyright (c) 2026 Michel Bernard. All rights reserved.

This file is part of CGP115toTiff.

CGP115toTiff is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

CGP115toTiff is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with CGP115toTiff.  If not, see <https://www.gnu.org/licenses/>.
