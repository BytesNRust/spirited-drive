/* The controls screen's port pages (controls_plus.c): capturing a binding, clearing, adding, the tuning rows, Defaults,
 * how the pages are left, and how they are drawn (the clean configuration background, the title and the headers, no
 * panel). Driven through fake ops with a key script and a pad script. */
#include "controls_plus_fake.h"

int main(void)
{
    int checks = 0, failures = 0;
    failures += controls_plus_tuning_tests(&checks);
    failures += controls_plus_drawing_tests(&checks);
    failures += controls_plus_keyboard_tests(&checks);
    failures += controls_plus_help_tests(&checks);
    test_checks = checks, test_failures = failures;
    return TEST_REPORT();
}
