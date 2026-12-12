# Camera grounded provider

December 2 recovery closes the identity of the ordinary SuspensionRacer
grounded provider; it does not change correct numerical behavior.

The original virtual call at CDActionDrive8006D174..8006D188 uses suspension
interface slot+A4. The normal SuspensionRacer getter80268ECC is exactly a
read of owner+0x104. DoWheelForces8024A568 counts accepted wheels into its
stack+0x160:8024AB50..8024AB8C increments only when source compression>0 and
normal/body-up projection>.2. The count is published to suspension+0x104 by
8024B160..8024B164. The camera checks getter result>0 at8006D18C and sets its
anchor+C4 at8006D19C.

The native mapping already preserves that distinction:
mw_physics_suspension_load produces has_contact from those two conditions;
mw_vehicle_runtime_chassis_commands counts only those four suspension flags;
runtime_step commits co.contact_count to state.previous_contact_count; and
mw_driving_app_view uses that committed count>0. Separate rigid-body ground
contacts are not included. The word "previous" describes the retained count
for the next physics tick, not an extra camera-frame delay after commitment.

tools/verify_camera_grounded_provider.py executes the unchanged original
count-admission, publish, getter and virtual camera-dispatch stages across
128 cases with zero mismatches. Cases include all16 wheel-contact masks,
compression at/below/above zero, projection immediately below/equal/above the
original float .2, and all valid pre-increment counts. Private report:
port-research/camera-fidelity/grounded-provider-dec02.json.

This evidence is bounded: compression/projection producers and whole frame
ordering/clearing of anchor+C4 are separate. Getter families for spline,
traffic, trailer and simple suspension must not inherit this proof. No source
executable bytes are copied into runtime or committed tooling.
