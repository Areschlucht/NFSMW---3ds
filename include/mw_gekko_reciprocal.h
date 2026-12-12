#ifndef MW_GEKKO_RECIPROCAL_H
#define MW_GEKKO_RECIPROCAL_H
/* Functional Gekko reciprocal estimate for a single-precision ps_res lane.
 * Includes signedzero/infinity, quiet NaN, small-input saturation and large
 * input flush behavior. Does not emulate FPSCR or exception flags. */
float mw_gekko_reciprocal_estimate(float value);
#endif
