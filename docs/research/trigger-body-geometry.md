# Original trigger/body geometry

The native helper and offline verifier cover full unchanged
WTriggerManager.CheckCollideRB8030654C nondirectional shape2 and shape3 paths,
including actual virtual RigidBody radius, speed, position and velocity getters.
Type2 is spherical. Radius39BF8002 in GTrigger construction selects type3,
whose radial XZ test and vertical slab are distinct from a3D sphere.
Width5816C1FC is the type1 fallback and must not be mistaken for Radius.

Both native predicates retain original single-precision prediction/radius math
and inclusive/strict boundary choices. mw_trigger_body_speed uses the original
full3D velocity length, not the vehicle's absolute forward-speed cache.
The original Radius constructor doubles Radius into all shape parameters,
then doubles the middle parameter again for WTrigger height:4*Radius.

Offline comparisons pass1024type2cases and1024type3cases (489type3hits),
zero mismatches. Reports: free-roam-destinations/trigger-body-reference.json
and trigger-cylinder-reference.json under private port-research.
Host ASan/UBSan tests cover exact tangency, next-float-outside, prediction,
height boundaries and unchanged output on malformed input.

The live destination interaction preview uses the actual committed car radius
and native body pose with the verified type3 predicate at zero prediction time.
This is an instantaneous3DSinteraction query, not complete original manager
scheduling, directional triggers, actor registration, event latches, pursuit
eligibility or frontend-transition ownership. Race checkpoint preview remains
on its existing separate route detector. Those systems need their own tests.
