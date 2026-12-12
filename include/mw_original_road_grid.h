#ifndef MW_ORIGINAL_ROAD_GRID_H
#define MW_ORIGINAL_ROAD_GRID_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* NRG1 borrows original CGrd/CGcn data. Source X dimension is the CGrd
   second dimension; source Z is the first. No regenerated spatial grid. */
typedef struct {
    const unsigned char *data;
    size_t bytes;
    uint32_t columns_x,rows_z,cell_count,node_count;
} MwOriginalRoadGrid;
enum {MW_ORIGINAL_ROAD_GRID_QUERY_MAX=441};
bool mw_original_road_grid_open(MwOriginalRoadGrid *,const void *,size_t);
/* Original FindNodesBox802F5CF8 and radius wrapper802F5C9C. Cell IDs are
   Z*columns_x+X, emitted X-outer/Z-inner, including cells with no stored node.
   Source truncation/clamping, endpoint swapping and >20-cell axis collapse
   are retained. Finite source-convertible inputs only. A capacity or input
   rejection preserves output/count; callers may use bounded441 IDs. */
bool mw_original_road_grid_box(const MwOriginalRoadGrid *,const float minimum[3],
    const float maximum[3],uint32_t *,size_t capacity,size_t *count);
bool mw_original_road_grid_find(const MwOriginalRoadGrid *,const float position[3],
    float radius,uint32_t *,size_t capacity,size_t *count);
/* Road-walker category3 static tail, unchanged big-endian4-byte references.
   A valid empty cell returns NULL/0. Interpret each low16 as signed source
   segment index. Dynamic object lists are not substituted for road data. */
bool mw_original_road_grid_segments(const MwOriginalRoadGrid *,uint32_t cell,
    const unsigned char **references,uint32_t *count);
#endif
