/* One bank of controls per device model: a wheel's bindings are not a gamepad's, each model keeps its own file, the keyboard and the device choice stay the
 * player's, and a controls.cfg of before becomes the bank of the device it was made with. */
#include "game/sys/control_banks.h"
#include "test.h"

#include "game/platform/platform.h"

#include <stdlib.h>
#include <string.h>

/* the player's folder in memory */
static struct { char name[128]; uint8_t data[4096]; size_t size; } files[8];
static int file_count;

static int find(const char *name)
{
    for (int i = 0; i < file_count; i++)
        if (strcmp(files[i].name, name) == 0) return i;
    return -1;
}

uint8_t *platform_read_user_file(const char *name, size_t *size)
{
    const int i = find(name);
    if (i < 0) return NULL;
    uint8_t *copy = malloc(files[i].size + 1);
    memcpy(copy, files[i].data, files[i].size);
    copy[files[i].size] = '\0';
    *size = files[i].size;
    return copy;
}

bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    int i = find(name);
    if (i < 0) i = file_count++;
    snprintf(files[i].name, sizeof files[i].name, "%s", name);
    memcpy(files[i].data, data, size);
    files[i].size = size;
    return true;
}

void platform_free_file(uint8_t *data) { free(data); }
bool platform_user_file_exists(const char *name) { return find(name) >= 0; }

/* the one pattern the banks ask for: "*" and then the end of the name */
char **platform_list_user_files(const char *pattern, int *count)
{
    char **names = calloc(9, sizeof *names);
    const size_t tail = strlen(pattern + 1);
    *count = 0;
    for (int i = 0; i < file_count; i++) {
        const size_t n = strlen(files[i].name);
        if (n >= tail && strcmp(files[i].name + n - tail, pattern + 1) == 0) names[(*count)++] = strdup(files[i].name);
    }
    return names;
}

void platform_free_names(char **names)
{
    for (int i = 0; names != NULL && names[i] != NULL; i++) free(names[i]);
    free(names);
}

static const ControlsModel WHEEL = { 0x046d, 0xc24f, "Racing Wheel", "030000006d0400004fc2000000000000", 1 };
static const ControlsModel PAD = { 0x054c, 0x0ce6, "Game Pad", "030000004c050000e60c000000000000", 0 };

static void fresh(void)
{
    file_count = 0;
    control_banks_reset();
}

static void put(const char *name, const char *text) { platform_write_user_file(name, (const uint8_t *)text, strlen(text)); }

static const char *text_of(const char *name)
{
    const int i = find(name);
    if (i < 0) return "";
    static char out[4097];
    memcpy(out, files[i].data, files[i].size);
    out[files[i].size] = '\0';
    return out;
}

static ControlSource button(int i) { return (ControlSource){ .kind = SRC_BUTTON, .index = (uint8_t)i }; }

static void test_a_wheel_s_bindings_are_not_a_gamepad_s(void)
{
    fresh();
    PortControls w = control_banks_get(&WHEEL);
    w.bind[ACT_GEAR_UP][0] = button(7), w.custom = 1, w.deadzone = 3;
    control_banks_set(&WHEEL, &w);
    const PortControls defaults = port_controls_defaults();
    const PortControls p = control_banks_get(&PAD);
    CHECK_EQ_INT(p.bind[ACT_GEAR_UP][0].index, defaults.bind[ACT_GEAR_UP][0].index);
    CHECK_EQ_INT(p.custom, 0);
    CHECK_EQ_INT(p.deadzone, defaults.deadzone);
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, 7);
}

static void test_each_model_is_saved_in_its_own_file_and_read_again(void)
{
    fresh();
    PortControls w = control_banks_get(&WHEEL);
    w.bind[ACT_GEAR_UP][0] = button(7), w.custom = 1, w.ffb_strength = 40;
    control_banks_set(&WHEEL, &w);
    CHECK(find("Racing Wheel (046d-c24f).controls") < 0);   /* not before the save */
    CHECK(control_banks_save());
    const char *const text = text_of("Racing Wheel (046d-c24f).controls");
    CHECK(strstr(text, "gear_up=button7") != NULL);
    CHECK(strstr(text, "pad_device") == NULL);   /* nothing of the player's or this computer's: the file can be shared */
    CHECK(strstr(text, "key_") == NULL);
    control_banks_reset();
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, 7);
    CHECK_EQ_INT(control_banks_get(&WHEEL).ffb_strength, 40);
    CHECK_EQ_INT(control_banks_get(&WHEEL).custom, 1);
}

static void test_a_file_received_works_for_the_same_model_under_another_name(void)
{
    fresh();
    put("My G29 setup (046d-c24f).controls", "gear_up=button9\n");
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, 9);
}

static void test_what_is_not_saved_is_forgotten_on_reset(void)
{
    fresh();
    PortControls w = control_banks_get(&WHEEL);
    const int before = w.bind[ACT_GEAR_UP][0].index;
    w.bind[ACT_GEAR_UP][0] = button(12), w.custom = 1;
    control_banks_set(&WHEEL, &w);
    control_banks_reset();
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, before);
}

static void test_the_keyboard_and_the_choice_are_the_same_for_every_device(void)
{
    fresh();
    PortControls w = control_banks_get(&WHEEL);
    w.keys_custom = 1, w.key[PKEY_NITRO] = 30;
    snprintf(w.pad_guid, sizeof w.pad_guid, "%s", WHEEL.guid);
    control_banks_set(&WHEEL, &w);
    CHECK(control_banks_save());
    control_banks_reset();
    const PortControls p = control_banks_get(&PAD), none = control_banks_get(NULL);
    CHECK_EQ_INT(p.key[PKEY_NITRO], 30);
    CHECK_EQ_INT(none.key[PKEY_NITRO], 30);
    CHECK(strcmp(p.pad_guid, WHEEL.guid) == 0);
    CHECK(strstr(text_of("controls.cfg"), "pad_device=030000006d04") != NULL);
}

static void test_the_file_of_before_goes_to_the_chosen_device_and_to_no_other(void)
{
    fresh();
    put("controls.cfg", "gear_up=button5\ndeadzone=4\npad_device=030000004c050000e60c000000000000\npad_name=Game Pad\n");
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, port_controls_defaults().bind[ACT_GEAR_UP][0].index);
    CHECK_EQ_INT(control_banks_get(&PAD).bind[ACT_GEAR_UP][0].index, 5);
    CHECK(find("Game Pad (054c-0ce6).controls") >= 0);
    CHECK(strstr(text_of("controls.cfg"), "gear_up=button5") != NULL);   /* an older version of the game still finds it */
}

static void test_with_no_choice_the_file_of_before_goes_to_the_kind_its_bindings_tell(void)
{
    fresh();
    put("controls.cfg", "gear_up=button5\ngas=axis2@32767\n");   /* a pedal resting at an end: a wheel's */
    CHECK_EQ_INT(control_banks_get(&PAD).bind[ACT_GEAR_UP][0].index, port_controls_defaults().bind[ACT_GEAR_UP][0].index);
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, 5);
    fresh();
    put("controls.cfg", "gear_up=button5\n");
    CHECK_EQ_INT(control_banks_get(&WHEEL).bind[ACT_GEAR_UP][0].index, port_controls_defaults().bind[ACT_GEAR_UP][0].index);
    CHECK_EQ_INT(control_banks_get(&PAD).bind[ACT_GEAR_UP][0].index, 5);
}

static void test_the_file_of_before_is_taken_once(void)
{
    fresh();
    put("controls.cfg", "gear_up=button5\n");
    CHECK_EQ_INT(control_banks_get(&PAD).bind[ACT_GEAR_UP][0].index, 5);
    const ControlsModel other = { 0x045e, 0x028e, "Other Pad", "", 0 };
    CHECK_EQ_INT(control_banks_get(&other).bind[ACT_GEAR_UP][0].index, port_controls_defaults().bind[ACT_GEAR_UP][0].index);
}

static void test_a_name_that_is_no_file_name_is_made_one(void)
{
    fresh();
    const ControlsModel odd = { 0, 0, "A/B: \"wheel\"?", "", 0 };
    PortControls c = control_banks_get(&odd);
    c.deadzone = 7;
    control_banks_set(&odd, &c);
    CHECK(control_banks_save());
    CHECK(find("A_B_ _wheel__ (0000-0000).controls") >= 0);
    const ControlsModel twin = { 0, 0, "Another", "", 0 };
    CHECK_EQ_INT(control_banks_get(&twin).deadzone, port_controls_defaults().deadzone);   /* unknown models are told apart by name */
}

int main(void)
{
    test_a_wheel_s_bindings_are_not_a_gamepad_s();
    test_each_model_is_saved_in_its_own_file_and_read_again();
    test_a_file_received_works_for_the_same_model_under_another_name();
    test_what_is_not_saved_is_forgotten_on_reset();
    test_the_keyboard_and_the_choice_are_the_same_for_every_device();
    test_the_file_of_before_goes_to_the_chosen_device_and_to_no_other();
    test_with_no_choice_the_file_of_before_goes_to_the_kind_its_bindings_tell();
    test_the_file_of_before_is_taken_once();
    test_a_name_that_is_no_file_name_is_made_one();
    return TEST_REPORT();
}
