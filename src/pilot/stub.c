// Built instead of pilot.cpp where vacille (private) is not checked out: the game flies, nobody bails out.
#include "pilot.h"
int pl_available(void) { return 0; }
void pl_init(const char* skin_path) {}
void pl_reset(void) {}
void pl_eject(double px, double py, double pz, double fx, double fy, double fz, double ux, double uy, double uz, double vx, double vy, double vz) {}
int pl_patch_wanted(void) { return 0; }
double pl_patch_cx(void) { return 0; }
double pl_patch_cz(void) { return 0; }
void pl_patch_height(int k, double h) {}
void pl_patch_apply(void) {}
void pl_step(double dt, double turn, int open, int brace, double walk) {}
int pl_phase(void) { return 0; }
double pl_x(void) { return 0; }
double pl_y(void) { return 0; }
double pl_z(void) { return 0; }
double pl_heading(void) { return 0; }
double pl_agl(void) { return 0; }
double pl_vspeed(void) { return 0; }
double pl_speed(void) { return 0; }
double pl_health(void) { return 0; }
double pl_impact(void) { return 0; }
double pl_danger(void) { return 0; }
double pl_slope(void) { return 0; }
double pl_fear(void) { return 0; }
const char* pl_reaction(void) { return ""; }
int pl_reactions(void) { return 0; }
const float* pl_mesh(int* vertices) { *vertices = 0; return 0; }
const float* pl_lines(int* segments) { *segments = 0; return 0; }
double pl_ox(void) { return 0; }
double pl_oz(void) { return 0; }
