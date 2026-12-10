# Map-load data abort: 10 December 2026

The physical console reported a data abort at PC `00185AE4` using the private
3 December build. Its exact retained ELF SHA-256 is
`5fe3313c427de915ff2a57028e3616ca8a0b507c998cbcc40c0f9315325b428a`.
The executable SHA-256 is
`2ef63516e94f91059fb96ef59f262ff7643dbe93983b2ded5a2f6a03909cf464`.

Pinned SDK addr2line resolves the PC to `C3D_TexGetType`, texture.h:132, inlined
in `C3D_TexBind`. Disassembly shows the failing instruction is
`ldr ip, [r1, #12]`, at `C3D_TexBind+0x18`, after testing unit ID > 0.
Citro3D 1.7.1 does not permit NULL on texture units 1/2: it examines the texture
kind before storing the binding. Unit 0 has a separate path supporting NULL.

The GPU intensity pass bound NULL on units 1 and 2, despite only using unit 0
in its TEV graph. Replace those calls with the already live filtered texture.
The diagnostic copy path similarly keeps its scene texture bound on unit 1.
Unused TEV sources stay unused; this does not change the treatment graph or
remove lighting/shadows. The standalone fast visual probe had the same bug
and uses its live pattern texture on units 1/2 now.

Azahar previously allowed the low-address read, so its successful rendering
was insufficient to detect this hardware failure. A source contract check now
rejects literal NULL/zero binds on secondary units across application and
probe sources. This check does not prove arbitrary dynamic pointers valid.

The corrected streamed target compiles/links with the pinned SDK. A private
emulator profile with synthetic saves loads Explore Rockport and renders the
map. Hardware confirmation is still required; no missing-asset diagnosis,
stack-size change, audio disable or save reset was used as a substitute.
