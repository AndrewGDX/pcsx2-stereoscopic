# CRT-Guest-HD (AI-assisted)

The preset, Slang sources and four lookup textures are from
[libretro/slang-shaders](https://github.com/libretro/slang-shaders/tree/3f4b8a3570d77de3f954effe053f62e855350885/crt),
revision `3f4b8a3570d77de3f954effe053f62e855350885`. The shader sources retain
their author and license notices. Guest(r)'s HD passes use GPL-2.0-or-later.

PCSX2 applies the initial tuning through the parameter editor. Full-height
interpolation (`intres = 0`, `interm = 4`) preserves the fine staggered mask
on 448/480-line frames. Smart scanlines (`intres = 1`) give a coarser 224/240-line
pattern. Restore Defaults returns to the upstream shader values.

The preset uses the Ship of Harkinian ReShade profile's 1280×480 input grid and
800×600 glow and bloom targets. Stereo uses half the width for each eye
regardless of the final display layout. Each eye keeps its own history.
The fixed input size assumes the built-in TV filter is off.

The ReShade CGWG mask (`shadow_msk = 1`) corresponds to Slang
`shadowMask = 0`. The preset uses two-pixel mask cells, a stagger every
two rows and afterglow strength 0.2. ReShade's `SHARP` and `slotmask2`
map to Slang's `HSHARP` and `slotmask1`.
