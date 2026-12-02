# Opening controller integration audit, December 2

The portable opening controller already implements the source five-event order,
source movie/NIS phases, player phone trigger with actual call-start8s+AI3s,
ordinary first-place rewards with postrace acknowledgment, final sabotage with
actual engine-blown1s, BMW-loss outro and first-car purchase. No source-evidenced
controller behavior bug was identified in this audit, and no completion gate
was relaxed to hide missing gameplay.

`tests/test_opening_career.py` now runs the existing full controller regression
under ASan/UBSan as an ordinary discoverable test. Additional cases exercise
all four source beginning cars: pending selection save/reload, one-unit-short
wallet rejection without mutation, exact-cost purchase, once-only debit and
owned-car save/reload. Explicit fixture wallets test an external producer
boundary; they do not award an invented bonus in gameplay.

Source starter costs remain GTI35000, IS30027000, Cobalt26000 and Punto27000.
Three original10000opening wins produce30000, so GTI is not affordable absent
another actual wallet producer. See opening-career.md and career-wallet.md
for original selector801A4CB0, event IDs, scripts, prize and frontend evidence.

The intermediate linked04B06F54 activity is a true NIS shell. The opening
controller already collapses it into EndingNis03 after the circuit postrace.
It is not a sixth race and must not be sent to ordinary course admission.
This is explicitly different from the general career-series queue, which
does not yet own all original special activities.

The remaining beginning-completion work is outside this pure controller:
original opponent/traffic motion, actual police trigger/roster/chase lifecycle,
force-AI movement during the partial-stage tail, complete NIS actor effects,
and the main app's media/race/result/save/world admission transaction. Safehouse,
shop and car-lot actor detection/UI ownership also need their live consumers.
Passing this module test does not mean a user can play the whole opening yet.
