# Credits of the shipped shaders

The shaders of this folder are part of MapMap, under the GNU General Public License version 3 or later (see the file `LICENSE` of MapMap). Some take code from other free software, under the licences below, which allow it. Each such shader names its sources in the key `CREDIT` of its header.

| Shader | Takes code from |
|---|---|
| `color-adjustment.fs` | Levels: the levels control of Romain Dura (ISC License), as GPUImage took it. Channels: RGB EQ by VIDVOX (ISF-Files, MIT License). |
| `invert.fs` | Channels: RGB Invert by VIDVOX (ISF-Files, MIT License). |
| `colorize.fs` | False Color by zoidberg (ISF-Files, MIT License). |
| `posterize.fs` | Posterize by VIDVOX and Luminance Posterize by zoidberg (ISF-Files, MIT License), with the conversions between RGB and HSV of Sam Hocevar that the latter gives. |
| `kaleidoscope.fs` | Kaleidoscope by VIDVOX (ISF-Files, MIT License). |
| `mirror.fs` | Mirror by VIDVOX (ISF-Files, MIT License). |
| `transform.fs` | Zoom, Rotate and Quad Tile by VIDVOX (ISF-Files, MIT License). |
| `pixelate.fs` | Pixellate by VIDVOX (ISF-Files, MIT License). |
| `rgb-shift.fs` | Chromatic Aberration by VIDVOX (ISF-Files, MIT License). |
| `edges.fs` | Edges by VIDVOX (ISF-Files, MIT License). |
| `gradient.fs` | Linear Gradient and Radial Gradient by Carter Rosenberg (ISF-Files, MIT License). Palette: the OKLab colour space of Björn Ottosson (MIT License). |
| `noise.fs` | Smooth: Simplex Noise by VIDVOX (ISF-Files, MIT License), with the simplex noise of Ashima Arts and Stefan Gustavson (webgl-noise, MIT License). Cells: Worley Cells by VIDVOX (ISF-Files, MIT License). Blend: the OKLab colour space of Björn Ottosson (MIT License). |
| `reaction-diffusion.fs` | The model of Gray and Scott, its rates, diffusion and step, and the feed and kill of its regimes but Maze: grayscott of jsexp by P. M. Neila (BSD 3-Clause License). Maze takes the values of the coral of the tutorial on reaction-diffusion of Karl Sims (karlsims.com/rd.html), numbers only. The rhythm of the rain: the Poisson mix of Sofian Audry, A Mixed Timing Method for Designing Natural Rhythms in Real-Time Media (mXlab, 2025), as the oscillators of Plaquette compute it (GNU GPL version 3). Palette: the OKLab colour space of Björn Ottosson (MIT License). |

## Romain Dura, ISC License

```
Copyright (c) 2012, Romain Dura romain@shazbits.com

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY
SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR
IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
```

## VIDVOX, ISF-Files, MIT License

From github.com/Vidvox/ISF-Files.

```
MIT License

Copyright (c) 2018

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

## Ashima Arts and Stefan Gustavson, webgl-noise, MIT License

From github.com/ashima/webgl-noise.

```
Copyright (C) 2011 by Ashima Arts (Simplex noise)
Copyright (C) 2011-2016 by Stefan Gustavson (Classic noise and others)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## Björn Ottosson, OKLab, MIT License

From bottosson.github.io/posts/oklab: the matrices that turn linear sRGB into OKLab and back.

```
Copyright (c) 2021 Björn Ottosson

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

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

## P. M. Neila, jsexp, BSD 3-Clause License

From github.com/pmneila/jsexp: the simulation of grayscott/index.html and the presets of grayscott/grayscott.js.

```
Copyright (c) 2012-2015, P. M. Neila
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.

* Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

* Neither the name of the copyright holder nor the names of its
  contributors may be used to endorse or promote products derived from
  this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
