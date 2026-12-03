# Old and New 3DS performance direction

User preference: maintain distinct Old/New 3DS performance profiles, optionally
separate build/install targets, so New 3DS capability is not capped by the Old
3DS configuration. Keep gameplay, source physics and save semantics shared.
Complete the opening integration before broad performance tuning; desired
targets remain 60 FPS New and 30 FPS Old, not measured guarantees.

The pinned libctru `3ds/thread.h` documents these actual process restrictions:

- Core0 is the application core and is always available.
- Core1 is the system core; `APT_SetAppCpuTimeLimit` can permit a single app
  thread there with a system-controlled CPU time budget.
- New-exclusive core2 requires the application's exheader kernel flag0x2000.
- Normal applications cannot create threads on core3. BASE-memory-region
  system processes are a different case and are not this homebrew app.
- Affinity -2 selects the default CPU; -1 selects the process's permitted CPUs.

Current movie/audio worker creation uses affinity -2, so existing asynchronous
workers are not evidence that separate hardware cores are being used. A `.3dsx`
inherits loader/process capabilities; it cannot grant itself an exheader
permission. Query New hardware, actual app memory and successful worker
creation rather than assuming all four cores or all physical RAM are usable.
Old-compatible fallbacks must survive failure to start an extra-core worker.

Suitable first candidates are asset I/O/decompression, audio/video preparation
and read-only visibility work with bounded immutable snapshots. Keep PICA/GPU
submission on its owning thread. Preserve source ordering and shared state in
physics, collision, AI RNG and career transactions; parallel worker completion
must not silently reorder those operations or change numerical behavior.

New can use supported clock/L2 speedup, larger measured cache budgets and an
available extra app core. Old needs its own bounded memory/texture/visibility
budgets. Shared job code should select those capabilities at startup, with
quality changes explicit and hardware FPS measured after integration.

Existing caller-owned navigation workspaces already reduce ARM stack frames
without changing source outputs. Further threading should follow stage timings;
extra CPU threads do not by themselves remove a GPU-bound rendering cost.

Test saves such as `UNLOCK QA` remain private fixtures. Release packaging must
include only the native asset manifest and selected executable/documentation,
never Alias, NCS/NPS, pending, backup, QA or diagnostic files. A first-run player
creates their own Alias; no test Alias is a release default.
