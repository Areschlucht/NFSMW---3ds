# Original WGrid resource and road-walker queries

The original grid is present in the already supplied `L2RA.BUN`, in the same
aligned CARP resource as the road network. No new input or regenerated grid is
needed. CARP's CDat group contains:

| Record | Directory offset | Original data offset | Extent |
| --- | ---: | ---: | --- |
| CGcn | 431744 | 431936 | 2779 variable nodes, 210740 bytes |
| CGrd | 431760 | 642688 | One 36-byte grid descriptor |

The source L2RA SHA256 is
`73d4a98efcd366e6dc1e13a3fdc1f1494e8763edac05b7f911dc66b62c2c072d`.
The descriptor's origin is (-4800,0,-1664,1), cell size64 and reciprocal1/64.
Its source first dimension103 bounds Z; the second dimension92 bounds X.
`WGrid::Init802F595C` resolves these original fields, constructs the grid and
installs each packed node at its source cell index. `WGridNode::TotalSize802F775C`
is20 plus four times the sum of its four category counts.

`build_original_road_grid.py` exports the unchanged first32 descriptor bytes,
the complete original packed CGcn nodes and a bounded native offset table.
NRG1's private packet is248772bytes, SHA256
`e8bc15d5baabaefe368570eecfd3f5a25fccf72d1f5c8774cd63aac725360ba0`, at
`/workspace/port-research/race-ai/original-road-grid.nrg`.
The original descriptor's stale process pointer is not serialized as a usable
pointer. Native open checks CRC, extents, source dimensions, every node/category
offset, unique source cell identities and every offset-table entry; extra
interior pointers cannot create unchecked phantom nodes.

## Exact query and segment ownership

`mw_original_road_grid_find` implements the original radius overload802F5C9C,
which creates an X/Z box and calls `FindNodesBox802F5CF8`. The complete source
box query converts to grid coordinates with separately rounded single-float
subtraction/multiplication and truncation toward zero, unsigned-clamps the
coordinates, swaps reversed endpoints, and collapses any axis spanning more
than20 cells to its first coordinate. It emits `Z*92+X` cell IDs in X-outer,
Z-inner order, including empty cells. The maximum441 IDs are bounded without
allocation. Invalid input or insufficient capacity leaves output/count intact.
Nonfinite or source integer-conversion-indefinite inputs are rejected rather
than claiming original FPSCR behavior.

The road walker reads the static category3 tail: count byte+0xB, offset ushort
+0x12, data at node+0x14+offset. The API returns that unchanged big-endian4-byte
array; callers interpret each low16 as the signed source segment index. All
9476 cells are represented, with6697 empty and2779 stored nodes, and17718
original category3 references. No fitted road-node search is substituted.

## Verification

`road_grid_reference.py` executes the unchanged original grid constructor and
8192 complete cell queries (4096 radius,4096 box). The original allocation is
an explicit supplied-memory boundary. The original constructor produces the
same descriptor fields and zeroed pointer table. Every returned source query
sequence matches, covering actual25-unit walker radius, grid boundaries,
outside-grid positions, reversed boxes/radii, and the large-span collapse.
All9476 cell access results and17718 road references also match the freshly
re-exported original arrays. Report:
`/workspace/port-research/race-ai/original-road-grid-verification.json`.

`test_original_road_grid.py` passes ASan/UBSan with source-order, negative and
positive clamping, radius/box equivalence, empty/static tails, insufficient
capacity, nonfinite-input rejection, truncated/corrupt packet handling and
CRC-repaired malicious metadata/interior-pointer rejection.

This provider supplies the actual road walker's cell query and static segment
candidate references. The distinct full segment-overlap FindNodes overload at
802F5FF8 and dynamic object-list updates are not implemented here. Road-walker
projection/traversal, AI owner scheduling and main opponent activation remain
separate consumers; this module alone does not establish a playable race.
