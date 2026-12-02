# Career-owned original baseline unlock history

The saved career profile now owns the recovered mutable part-unlock bank when
the paired original baseline/award packs are supplied. It starts with the
source `Default` bank, records each actually consumed baseline bin command,
and commits the next bank together with the career bin and generation. Missing
award data or any rejected operation preserves the previous profile and the
caller's output. An old save without this state remains explicitly unknown;
its current bin or won-event list is never used to invent an unlock history.

## Initial source admission

The initial bin15 baseline is **not awarded by car purchase**. The unchanged
original `uiRepSheetRivalBio` constructor starts at80127760. In frontend career
context it reads `FEDatabase` (global8041C484), checks field+1C0 bit0x20000 at
801277B0..BC, and checks the active profile pointer+20's CurrentBin byte+EC.
Only CurrentBin16 enters `EEnterBin(CurrentBin-1)` at801277D8..801277F0, before
the rest of the biography setup. Other values skip that initial transition.
The inspected instructions establish this constructor boundary; they do not
prove that first purchase automatically forces the original biography screen.
The bit belongs to frontend context, not a new native profile flag or a license
to forge an original flag merely to enable execution.

The existing native ledger starts at15. A newly source-owned unlock bank
therefore separately records `unlock_initial_pending=true`, representing the
unconsumed original16-to15 transition. It saves the source default bank with
no baseline entries consumed. The application must actually admit the initial
career biography under its real source context and call
`mw_career_profile_enter_initial_bin`, save the returned trial, then publish it.
That API applies baseline15 exactly once and clears the pending marker.
Fresh pending profiles cannot begin a bin15 race before that admission. This
is an explicit transition gate, not a silent grant on purchase or reload.

For subsequent bins, the existing explicit rival-accept path corresponds to
`EEnterBin(CurrentBin-1)` at80126FDC..80126FE4. A profile with known bank history
applies that actual next-bin baseline in the same trial as the ledger's bin
advance. Profiles loaded from old saves continue to carry unknown bank state;
they do not start reconstructing a partial history at the next rival.

## Save compatibility and validation

NPS1 version2 is23,104bytes. The original22,528-byte ledger/reward/garage
layout remains at its original offsets; a576-byte NUB1 trailer records the
baseline and award source CRCs, consumed-bin mask, initial-pending marker,
456mutable entity-record bytes and57maxima bytes. Header offsets112..127
identify the trailer and its presence. The trailer and outer profile each have
their own CRC. No pointers, struct padding or native boolean representation
are serialized.

The loader still accepts actual NPS1 version1 at22,528bytes. It leaves all
unlock fields zero/absent even when original shop packs are available. Saving
that profile as version2 preserves its absence; it does not reset or infer
the bank. A version2 profile with a bank requires its paired original packs.
The profile source validator accounts for the differing source-hash order:
NSB/NSA use DOL/GAMEPLAY/ATTR, while career progression uses GAMEPLAY/ATTR/DOL.

Known bank histories are validated by replaying the **explicitly recorded**
baseline commands from the original default bank, in their recorded descending
bin order, and comparing every mutable record/maxima byte. This validation is
not used to initialize a missing old history. Extra award producers and
per-part new-status consumption are not modeled by this baseline-only history;
they need corresponding source-owned history/state before being activated.

## Verification

The full existing career-profile fixture now runs under ASan/UBSan with actual
original opening/progression/reward/catalog/rival/series and baseline/award
packets. It covers pending-bank save/reload; initial biography admission;
once-only source baseline15; baseline14 and ledger advance in one transaction;
full bank save/reload; preserved source opening save; rival rewards, cash,
garage ownership, Alias binding and failed save/output rollback. It also checks
actual version1 compatibility, preserved unknown bank state after resaving,
and rejection of bank, source-CRC and history-mask corruptions with repaired
inner and outer CRCs.

This adds durable unlock ownership. It does not implement compatible-part
selection, purchase/install transactions, installed attribute profile generation
or the general EAwardUpgrade car-award branch. It does not establish a complete
playable opening or original frontend flow.
