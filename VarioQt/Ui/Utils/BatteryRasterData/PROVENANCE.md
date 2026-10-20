# Battery percentage glyph data

Pixel Operator Regular **2016.04.25**, by Jayvee Enaguas (HarvettFox96),
(C) 2009–2016. Font-derived data is licensed under **SIL OFL 1.1**, separately
from the application rendering code. The complete original license, copyright
header, reserved font name and disclaimer are in `PixelOperator-LICENSE.txt`.

Original distribution: https://dl.dafont.com/dl/?f=pixel_operator_old4
Author page: https://www.dafont.com/pixel-operator.font

Original TTF SHA-256:
`6c1e0e484c8352f2673dd82e08e4f7a9531e686e3c8f63a0dde5a604d5f38636`

Original LICENSE.txt SHA-256:
`febe9d3265551ed6e7b975bb36ea45d77f216ea0286c38b8e3681205da61d546`

Reserved font name: Pixel Operator (previously known as the 8-bit Operator).
This extraction is identified internally as battery glyph data, not as a new
font distributed under the reserved name. Attribution implies no endorsement.

`Glyphs.h` contains only the approved twelve glyphs `0123456789%-`. B2-A
extracted these from the exact TTF with Pillow 11.1.0 / FreeType 2.13.3,
`ImageFont.truetype(file,16,layout_engine=ImageFont.Layout.BASIC)` and
`getmask2(character,mode='1',anchor='ls')`. Integer source-outline rasterization
independently matched every glyph. Only horizontal blank side bearings were
removed; every ink pixel and baseline-relative top offset is retained.

Layout uses baseline y=10, exactly one blank column between glyph ink bounds,
and x=floor((24-packedWidth)/2). Digits/percent have top −9; dash has top −5.
There is no runtime font lookup, text drawing, scaling or replacement font.

B2-A glyph-mask JSON SHA-256:
`950f294111f80fa6dbe01f844710a6ceca3c4f0bc3b61441ad8c5a907d9ce8b2`

Canonical twelve-mask contract SHA-256:
`ecbf764126ae99a7d6b35972b7891dcad55934f48f1470b2e5ab74f7a9cdb675`

The complete original license and this notice are embedded by `licenses.qrc`
in every application target including `VarioQt.pro`, at:

- `:/licenses/battery/PixelOperator-OFL.txt`
- `:/licenses/battery/PixelOperator-PROVENANCE.md`

Do not remove those resources from distributed binaries containing the glyphs.
No full TTF is included in this data directory. The approved 2016 data has not
been relicensed as CC0. See the B2-C font-provenance audit for release evidence.
