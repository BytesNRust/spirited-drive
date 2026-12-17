/* The Handling step's editor: the understood numbers of a car kit's specs/specs.tsv (the PBS performance record), each as a setting in the unit a person reads (percent, a gear's
 * ratio, rpm). A change is written at once, row by row: every byte it does not own stays. The checksum is left (Build seals it). One change is one step to undo (edit_seq.h).
 * Never written: the slots of shift_rpm outside the forward gears (the last one is the reverse gear's drive_ratio), and every row not listed here. */
#ifndef TNFS_EDITOR_CAR_HANDLING_H
#define TNFS_EDITOR_CAR_HANDLING_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CH_POWER, CH_IDLE_RPM, CH_RPM_FALL, CH_RPM_RISE, CH_RPM_DROP, CH_RPM_CATCH_UP, CH_ENGINE_BRAKE,
    CH_GEARS, CH_FINAL_DRIVE, CH_SHIFT_TICKS, CH_SHIFT_RPM,
    CH_RATIO_R, CH_RATIO_1, CH_RATIO_2, CH_RATIO_3, CH_RATIO_4, CH_RATIO_5, CH_RATIO_6,
    CH_DRIVE_1, CH_DRIVE_2, CH_DRIVE_3, CH_DRIVE_4, CH_DRIVE_5, CH_DRIVE_6,
    CH_SHIFT_1, CH_SHIFT_2, CH_SHIFT_3, CH_SHIFT_4, CH_SHIFT_5,
    CH_FRONT_DRIVE, CH_FRONT_BRAKE, CH_MASS, CH_DRAG, CH_GRIP_FRONT, CH_GRIP_REAR,
    CH_COUNT
} CarHandlingId;

typedef enum { CH_GROUP_ENGINE, CH_GROUP_GEARBOX, CH_GROUP_DRIVE, CH_GROUP_BODY, CH_GROUPS } CarHandlingGroup;

typedef struct {
    CarHandlingGroup group;
    const char *label;
    const char *help;      /* the (?) */
    double min, max;       /* what a value is held to */
    int decimals;
} CarHandlingInfo;

const CarHandlingInfo *car_handling_info(int id);
const char *car_handling_group_name(int group);

typedef struct CarHandling CarHandling;

/* The kit's specs/specs.tsv; the percent settings count from what it holds now. NULL with `why`. */
CarHandling *car_handling_open(const char *kit, char *why, size_t why_cap);
void car_handling_free(CarHandling *h);

/* 1 with *value; 0 when the car has no such setting (a gear past its box, a row the file has not got). */
int car_handling_get(const CarHandling *h, int id, double *value);

/* Sets it, held to the info's min and max, and writes the file. 1 when the file changed; 0 when it was the same or refused (`why`, the file as it was). */
int car_handling_set(CarHandling *h, int id, double value, char *why, size_t why_cap);

/* Puts the rows of a group back as `specs` (another car's specs.tsv text) has them, one step. 1 when something changed. */
int car_handling_reset_group(CarHandling *h, int group, const char *specs, size_t size, char *why, size_t why_cap);

/* The car this one was cloned from, to compare with and go back to: `name` is what the panel calls it, `specs` its specs.tsv text (copied). 0 when out of memory. */
int car_handling_set_base(CarHandling *h, const char *name, const char *specs, size_t size);
/* The same, from the kit's studio/origin.ini and the game's files `cd`: 0 when the kit records no base, the base is not a car of the game's or the files are not there. */
int car_handling_load_base(CarHandling *h, const char *kit, const char *cd);
/* the base's name, NULL without one */
const char *car_handling_base(const CarHandling *h);
/* what car_handling_get and car_handling_curve would give for the base; percents count from this car's file as opened. 0 without a base or the setting. */
int car_handling_base_get(const CarHandling *h, int id, double *value);
int car_handling_base_curve(const CarHandling *h, int *torque, int max);
/* 1 when car_handling_to_base would change nothing: every cell it takes (all gears for CH_SHIFT_RPM) is the base's already */
int car_handling_at_base(const CarHandling *h, int id);
/* one setting (the curve) as the base has it, one step. 1 when the file changed. */
int car_handling_to_base(CarHandling *h, int id, char *why, size_t why_cap);
int car_handling_curve_to_base(CarHandling *h, char *why, size_t why_cap);

int car_handling_undo(CarHandling *h);
int car_handling_redo(CarHandling *h);
void car_handling_drop_redo(CarHandling *h);
/* the number of the step Undo (Redo) would take, 0 for none */
unsigned long car_handling_undo_seq(const CarHandling *h);
unsigned long car_handling_redo_seq(const CarHandling *h);

/* The torque curve: a torque per 200 rpm from *start_rpm (the first word of each pair in torque_curve), torque_points of them; the rpm words are never written.
 * 0 points when the car's file has none. */
enum { CAR_HANDLING_CURVE = 58, CAR_HANDLING_TORQUE_MAX = 2000, CAR_HANDLING_RPM_STEP = 200 };
int car_handling_curve(const CarHandling *h, int *torque, int max, int *start_rpm);
/* All the points at once, one step; `count` is what car_handling_curve gave. Each held to 1..CAR_HANDLING_TORQUE_MAX. */
int car_handling_set_curve(CarHandling *h, const int *torque, int count, char *why, size_t why_cap);
/* Point by point, the smallest and largest torque of the eight cars of `cd`; how many points have one. */
int car_handling_curve_range(const char *cd, int *lo, int *hi, int max);

/* The smallest and largest the eight cars of the game's files `cd` show for a setting; 0 for none (percent settings have no range: each car counts from its own). */
int car_handling_range(const char *cd, int id, double *lo, double *hi);

#ifdef __cplusplus
}
#endif

#endif
