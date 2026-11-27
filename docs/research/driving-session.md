# Original driving session ownership

`mw_driving_session` connects the existing original driving backend to its
source input producer and persistent wheel/world state. It belongs to the
current port, and does not create another application or driving model.

A tick stages the source owner/settings values, physical body initialization
fields, all four persistent WWorldPos states, sticky surfaces and tire heat.
The surface catalogue is copied into the session, and surface pointers are
rebound after every snapshot or commit. The original backend stays at its
stable address: copying its parameter structure would invalidate the engine
curve pointers. World providers retain ownership of original triangle/cache
storage, with separate trial storage until commit. No filesystem access or
allocation occurs in these session callbacks.

The numerical order is source begin flags, previous-force body integration,
source force/torque reset and next-interval gravity seeding, complete world
end-body phase, actual source owner/input production, four actual wheel
queries, chassis commands, Wheel::UpdateTime and the remaining source Physics
task tail. The existing backend commits each successful tick individually and
retains time debt for a rejected tick. Session abort restores its wheel, source
and initialization state and aborts the provider's external world/event trial.

Two required providers remain explicit integration boundaries. `end_body`
must run the complete source collider/contact/constraint, drag and sleep
phase, including supported OBB, ground, dynamic object and car-pair branches;
an unavailable branch must reject the tick. `end_physics` must apply the
remaining source tire-heat, chassis-sleep and owner/effect commands after the
wheel timers. Empty callbacks are not implementations of those systems.
Consequently this adapter alone does **not** activate source handling in the
playable app and does not establish complete original trajectory parity.

Open requires an already loaded and source-initialized backend, matching
physical/chassis identities, actual initial wheel/body state, an original
ordered triangle view, a complete surface catalogue including its unknown
surface and all external transaction providers. No flat road, visual tyre
proxy, invented material, planar controller or success fallback is supplied.

`python -m unittest discover -s tests -p test_driving_session.py` checks
rejected begins, failed body/tail phases, source force reset/gravity order,
duplicate admission/tail rejection, pointer ownership across copies, commit,
abort and close. Its world callbacks are explicit contract fixtures, not an
original collision implementation or a physics fidelity claim.
