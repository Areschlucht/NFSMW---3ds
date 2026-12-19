# Original USA GameCube delete confirmation

This is the original memory-card controller path, using
`MC_Main_GC.fng`'s own message and buttons. It does not open
`Dialog.fng`, `GenericDialog_ThreeButton`, or the online/persona deletion
screen. Native SD storage remains a platform adaptation; this research
does not implement GameCube card tasks.

The original locale source is separate from frontend `english-textonly.bin`:
`MEMCARD\LOCALE_ENGLISH.LOC`, ZDIR key `21d83a59`, record offset 4296,
archive `ZZDATA1.BIN`, byte offset 277116928, length 5624. Its SHA-256 is
`7d6011941609a0f2c77ba2be53ed0af3a6cfb1a02306628dccafdb21461b8df8`.
It contains LOCH, LOCI and LOCL chunks with 40 indexed UTF-16LE strings.
Do not treat their IDs as frontend localization hashes or table row numbers.

`tools/frontend_memcard_confirmation_reference.py` verifies this locale,
MC_Main package and original USA DOL identities, decodes all 40 entries,
and checks original instruction words and all three button event tracks.
Its complete authored report belongs outside source Git.

## Correct warning and choices

Original `UpdateTaskTrcDeleteFile` at `80396e80` builds warning locale ID 37
at `80397110..80397134`, without an alias/filename parameter. Its text is:

> Deleting this file means you will lose any game related information stored in it.

There is a trailing space in the original string. Do not invent a formatted
alias name or use the online persona warning from the frontend language bank.

The original sets options integer `00000905` at `80397138`.
`GCMessage::_SetMsgOptions` (`8038cfd4..8038d048`) reads the low byte,
appends it, then shifts right eight bits. Therefore the exact choices are
locale IDs **5, then 9**, not generic Yes/No:

| Button | Group hash | Group GUID | Text hash | Locale ID | Original text |
| --- | --- | --- | --- | --- | --- |
| First, selected by default | `b8a7c6cc` | `000f7d55` | `f9363f30` | 5 | Continue without saving |
| Second | `b8a7c6cd` | `000f7d54` | `fb8b67d1` | 9 | Delete File |
| Third, hidden | `b8a7c6ce` | `000f7d53` | `fde09072` | — | — |

The first label is surprising but follows both the supplied locale and
original executable. It was independently checked by executing original
`LOCALE_create` (`8039944c`) and `LOCALE_getstrA` (`80399310`) under bounded
PowerPC Unicorn with the original locale. IDs 5/6/9/11/12/37 yielded their
actual strings; ID 6 is Cancel, but it is not the encoded first option.
Do not silently substitute it. The original memory-card string callback
is `MemoryCard::GetLocaleString` at `8013801c`.

The warning screen's body is `1e2640fa` (GUID `000f7cf7`), bound directly
as UTF-16 through `SetMessage`, rather than the frontend language hash.
`ShowMessage` at `8013dfc8` pops the list child, hides all buttons, binds the
body, binds the supplied two strings, calls `SetScreenVisible(true,2)` and
queues HIDE LOADER. `SetButtonText` at `8013d0e0` explicitly shows the
first two and hides the third, then selects `gButtonIDs[0]` at
`8013d1e0..8013d1f8`. Use the original two-button layout messages and
authored scripts, not replacement row coordinates.

## Original button dispatch and timing

Each button's `0c407210` response plays the accept sound, triggers its text
response, starts its own `ae59d884` script and disables input. That script
has length 300 original FEng units (0.25 seconds at 1,200 units/second):

| Time | Target | Event |
| --- | --- | --- |
| 0 | Game | `c502df5d` |
| 200 | Broadcast | `58b123f7` |
| 300 | Game | `0c407210` |

Preserve the originating button object in game-event callbacks.
`UIMemcardBase::NotificationMessage` at `8013ca48..8013ca58` sets the
button-animation flag and immediately calls `TranslateButton` on the
time-zero event. `TranslateButton` (`8013d5fc..8013d694`) ignores hidden
buttons, compares the group's name hash and calls `MessageDone(1/2/3)`.
The library therefore receives the selected choice at time zero. The
time-300 callback at `8013ca60..8013ca8c` clears the animation flag and
processes pending state. Pending library messages are held while the
button animation runs; do not replace the warning with an intermediate
message halfway through the authored press animation.

The delete task maps its first choice to cancel and second to delete:
`ConvertUmsgToOption` at `80397160..80397178` receives mask `24` (hex),
with returned value 4 cancelling and `20` (hex) continuing deletion.
The actual native SD erase must still respect the existing transaction
and confirmation boundary. This evidence does not authorize bypassing
errors, deleting on navigation, or treating animation completion alone
as a new independent acceptance.

MC_Main has no package Back `911ab364` response and no individual button
Back response. The recovered base controller also has no Back case here.
The original safe way out is its first option. A 3DS B-to-cancel shortcut
would be an explicit platform adaptation, not recovered original behavior.

## Response target details that matter here

Some authored button responses contain nonzero `Rt` on command 0. Original
`FEngine::ProcessResponses` at `8018814c..80188174` nevertheless only
finds/starts the script on the current response object. It never reads
the target field. Preserve this original behavior; do not interpret those
nonzero targets as cross-object script assignments.

Command 256 at `801881fc..8018823c` instead uses its **parameter as an
object GUID**, finds that object, and sets it as the current button.
Parameter zero clears the current button; a missing nonzero GUID does
nothing. SetCurrentButton performs the existing old/new focus messages.
It is not a name-hash lookup.

The MC_Main event handler `57689fdd` automatically chains INIT to CALL
`0013c37b`: at time 300 it broadcasts input enable and emits game
INITCOMPLETE `35f8620b`. Its exit scripts `001335f0` and `033113ac`
emit game EXITCOMPLETE `e1fde1d1` at 300. That is the parent memory-card
exit path; neither selected dialog button should bypass its own authored
press track or invent a GenericDialog exit sequence.

Recovered source references: `uiMemcardBase.cpp`, `uiMemcard.cpp`,
`MemoryCard.cpp`, `MemoryCardCallbacks.cpp` and `FEngine.cpp` in upstream
checkout `80993f35224c61d2f1b135beba76c6f8234c7940`. The GameCube locale
and delete-task implementation were recovered from supplied archive/DOL
because the corresponding upstream platform/library source files are empty.
