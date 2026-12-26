/* The player's controller (00401400): steering, pedals and gear keys from
 * the input word, and the autopilot before the start and after the finish. */
#ifndef TNFS_CAR_CONTROL_H
#define TNFS_CAR_CONTROL_H

#include "game/race/car.h"
#include "game/race/car_specs.h"
#include "game/race/race_state.h"

/* 00401400: the controller 00509dd4 index 1. */
void car_player_control(Car *car, const CarSpecs *specs, RaceState *race);

/* port (pedals_hud): what the game gets from a player's controls this tick, as car_player_control reads the input word: the pedals
 * 0..100 and the steering -100 (full left) .. 100. */
typedef struct {
    int gas, brake, steer;
} CarInputShown;

CarInputShown car_input_shown(const RaceState *race, int player);

/* 00440afc: 1 before the start, 2 past the finish, else 0. Before the
 * start of a stage it keeps the car past z 0x120000. */
int car_race_window(Car *car, RaceState *race);

/* 00401010: the turn from the car's heading to a point six nodes on, moved
 * two units to the side the car is already on (24-bit angle, signed). */
int32_t car_road_aim(const Car *car, const RaceState *race);

/* 00440bf4: how far past the finish the car is: on a circuit its node once
 * its lap count is past the race's laps, on a stage its node past the lap's
 * nodes; else 0. */
int32_t car_past_finish(const Car *car, const RaceState *race);

/* 00438b70 (watcall car, target): the throttle (+0x3b1) towards target, by
 * at most specs +0x33c up or +0x340 down a call; within a step it lands. */
void car_throttle_towards(Car *car, const CarSpecs *specs, int32_t target);

/* 00438bc8 (watcall car, target): the brake (+0x3b9) towards target; up by
 * specs +0x344 (+0x348 from a brake of 0x90) plus a quarter of it (signed
 * / 4), down by +0x34c (+0x350 from 0x90); within a step it lands. */
void car_brake_towards(Car *car, const CarSpecs *specs, int32_t target);

#endif
