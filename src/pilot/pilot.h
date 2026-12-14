// The ejected pilot, as plain C. Behind it: vacille's engine-free core (~/ai/vacille/src/core) on a Jolt
// world, its Skin mapping onto the ossature-rigged mesh, and elan's clips. World: Y up, metres.
#ifndef PILOT_H
#define PILOT_H
#ifdef __cplusplus
extern "C" {
#endif
enum { PL_NONE, PL_FALL, PL_CHUTE, PL_DOWN, PL_RISE, PL_UP, PL_DEAD, PL_WATER };
#define PL_PATCH 64         // height samples per side
#define PL_CELL 3.0         // metres between them
int pl_available(void);       // 0 in a build without vacille (stub.c): there is no bailing out
void pl_init(const char* skin_path);
void pl_reset(void);
// from an aircraft: position, forward, up, velocity
void pl_eject(double px, double py, double pz, double fx, double fy, double fz, double ux, double uy, double uz,
              double vx, double vy, double vz);
// the ground under him: when pl_patch_wanted, give all heights (row z, column x, centred on pl_patch_cx/cz)
int pl_patch_wanted(void);
double pl_patch_cx(void);
double pl_patch_cz(void);
void pl_patch_height(int k, double h);
void pl_patch_apply(void);
// advance; turn -1..1 steers canopy, dinghy or feet; open != 0 pulls the ripcord; brace != 0 hauls on the
// risers before touchdown (slows him for 1.5 s); walk -1..2 on foot and in the dinghy
void pl_step(double dt, double turn, int open, int brace, double walk);
int pl_phase(void);
double pl_x(void);
double pl_y(void);
double pl_z(void);
double pl_heading(void);     // radians, atan2(x, z) of the canopy's glide
double pl_agl(void);
double pl_vspeed(void);
double pl_speed(void);
double pl_health(void);
double pl_impact(void);      // speed at touchdown, m/s; 0 before
double pl_danger(void);      // the severity handed to vacille this tick, 0..1
double pl_slope(void);       // ground under the predicted touchdown, rise over run
double pl_fear(void);
const char* pl_reaction(void);
int pl_reactions(void);      // bit per reaction vacille has shown since ejecting
// drawing: interleaved pos, normal, linear rgb, 9 floats per vertex, relative to (pl_ox, 0, pl_oz)
const float* pl_mesh(int* vertices);
const float* pl_lines(int* segments);  // 6 floats each, same frame: the risers
double pl_ox(void);
double pl_oz(void);
#ifdef __cplusplus
}
#endif
#endif
