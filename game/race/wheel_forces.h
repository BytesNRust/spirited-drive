/* A wheel's modern forces (port; owner 12-19: a wheel feels like a modern game, the classic driving untouched): read-only
 * functions of values the physics already has, so replays, netplay and the handling are not touched. The torque is the
 * steering force: the front axle's sideways force, in the legacy vector's sign (Invert FFB turns it), gone at standstill
 * and lighter as the front tyres let go. The centring is the wheel's own spring, by speed. */
#ifndef TNFS_WHEEL_FORCES_H
#define TNFS_WHEEL_FORCES_H

#include <stdint.h>

/* -100..100 from the front axle's sideways force (the physics' units), the car's speed and skid_front (how far past grip) */
int32_t wheel_torque(int32_t front_lateral, int32_t speed, int32_t skid_front);
/* 0..100: the spring's strength; 0 at standstill */
int32_t wheel_centring(int32_t speed);
/* the weight when slow: the wheel's own damper and friction, 0..100 each. Full at a standstill; the friction is gone and a little damping is left at speed (against the wobble
 * of a wheel let go on a straight) */
typedef struct WheelWeight { int32_t damper, friction; } WheelWeight;
WheelWeight wheel_weight(int32_t speed);
/* one tick's step of *state toward target (half the way, so it arrives; no overshoot); returns the new *state */
int32_t wheel_smooth(int32_t *state, int32_t target);

/* the slip vibration (W5b): one periodic effect on a wheel, the strongest cue winning: brake lock, ABS pulses, wheelspin, the front
 * tyres sliding, the rear tyres sliding. strength 0..100 (0: none), hz the rate. None at standstill. lock: the brake is past the locking
 * point with no ABS; abs: the ABS is working; the skids are the Car's skid_front and skid_rear. */
typedef struct WheelSlip {
    int32_t strength, hz;
    int32_t road;   /* 1: this is the road's texture (W5c), which the Road row sets; 0: a slip, which the Tyre slip row sets */
} WheelSlip;
WheelSlip wheel_slip(int32_t speed, int32_t skid_front, int32_t skid_rear, int wheelspin, int lock, int abs);
/* the road's texture (W5c): a light, fast buzz that rises with the speed, the lightest cue (the race sends it when no slip plays); none at low speed. road is 1 */
WheelSlip wheel_texture(int32_t speed);
/* the shoulder's rumble (the car off the road's surface): well past the texture, a slower beat, from a crawl; road is 1 (the Road row sets it) */
WheelSlip wheel_shoulder(int32_t speed);

/* the centring spring's coefficient for the device (0..0x3000) from the centring already scaled by the force strength (0..100):
 * 0 only when the end-stop spring runs on a device with one spring slot (SDL's Logitech driver); elsewhere both springs run */
int32_t wheel_spring_coeff(int32_t centring, int stop_spring_on, int single_slot);

#endif
