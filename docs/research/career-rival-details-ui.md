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
An isolated emulator run entered Sonny's details, rendered the source header
fields, paged to his complete biography and returned to the rival screen with
Back. A temporary startup hook selected this screen without loading or changing
a career save; it was removed after the check. Captures are private under
`/workspace/toolchains/azahar/state/nfsmw-qa-070ffb5-tyxjfkc_` as
`rival-details-opened.png`, `rival-details-biography.png` and
`rival-details-back.png`. Actual pending career-flow/save interaction still
needs a post-purchase save check. This change does not establish complete
original frontend or story parity.
