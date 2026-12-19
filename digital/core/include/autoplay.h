#ifndef AUTOPLAY_H
#define AUTOPLAY_H
#include "physics.h"
/* Steering policies, shared by tools/sweep.c and the SDL autoplay hook. */
enum { AUTOPLAY_GOOD, AUTOPLAY_WORST_EDGE, AUTOPLAY_NEVER_STEER, AUTOPLAY_RECKLESS };
/* Steering for demo_prepare(), limited to what a stick can do. */
int16_t autoplay_steer(int mode, const PhysicsObject *ball);
#endif
