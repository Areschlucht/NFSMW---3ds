# Original rival text in the career frontend

The rival screen now exposes `RIVAL DETAILS` for the current Blacklist bin.
It uses the staged original biography, alias, car and strengths text through
the existing paginated source-text renderer.

This is a read-only visit. Finishing its pages or pressing Back returns to the
rival screen without changing saved progression, acknowledging a challenge
message, unlocking an event or completing a pending career flow. The mandatory
post-rival biography retains its existing save-backed completion path and
cannot be dismissed with Back. Challenge messages retain their separate
read-and-save behavior.

The pending rival-completion screen allows this optional visit without
replacing it on the next frame. The existing original-ledger flow still owns
rewards, region unlocks, movies and the next rival; this UI adds no new story
flags or invented introductory movie.

Validation: the source rival packet unit test and the full 3DS SDK build pass.
The optional details page still needs an emulator or hardware check on a
post-purchase career save. This change does not establish complete original
frontend or story parity.
