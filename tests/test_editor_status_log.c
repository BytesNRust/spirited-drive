/* The status bar's messages and the naming of a stall (editor/status_log.c). */
#include "status_log.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

static void test_a_status_is_kept_once_while_it_stays(void)
{
    static StatusLog log;
    status_log_status(&log, "", 1);
    CHECK(status_log_at(&log, 0) == NULL);
    status_log_status(&log, "saved", 2);
    status_log_status(&log, "saved", 3);
    CHECK(log.count == 1);
    status_log_status(&log, "built", 4);
    CHECK(strcmp(status_log_at(&log, 0)->text, "built") == 0 && status_log_at(&log, 0)->when == 4);
    CHECK(strcmp(status_log_at(&log, 1)->text, "saved") == 0);
    CHECK(status_log_at(&log, 2) == NULL && status_log_at(&log, -1) == NULL);
}

static void test_only_the_newest_are_kept(void)
{
    static StatusLog log;
    char text[32];
    for (int i = 0; i < STATUS_LOG_KEPT + 7; ++i) {
        snprintf(text, sizeof text, "message %d", i);
        status_log_status(&log, text, i);
    }
    CHECK(log.count == STATUS_LOG_KEPT);
    snprintf(text, sizeof text, "message %d", STATUS_LOG_KEPT + 6);
    CHECK(strcmp(status_log_at(&log, 0)->text, text) == 0);
    CHECK(strcmp(status_log_at(&log, STATUS_LOG_KEPT - 1)->text, "message 7") == 0);
}

static void test_a_short_turn_is_no_stall(void)
{
    static StatusLog log;
    status_work_begin("Saving", 10.0);
    status_work_end(10.1);
    CHECK(!status_log_turn(&log, 0.2, 1));
    CHECK(log.slow[0] == '\0' && log.count == 0);
}

static void test_a_stall_is_named_by_the_work_that_took_most_of_it(void)
{
    static StatusLog log;
    status_work_begin("Reading the masks", 10.0);
    status_work_end(10.1);
    status_work_begin("Repainting the 3D model", 10.1);
    status_work_end(11.3);
    CHECK(status_log_turn(&log, 1.35, 7));
    CHECK(strcmp(log.slow, "Repainting the 3D model stopped the window for 1.4 s") == 0 || strcmp(log.slow, "Repainting the 3D model stopped the window for 1.3 s") == 0);
    CHECK(strcmp(status_log_at(&log, 0)->text, log.slow) == 0 && status_log_at(&log, 0)->when == 7);
}

static void test_a_stall_with_no_named_work_says_only_that(void)
{
    static StatusLog log;
    status_work_begin("Saving", 1.0);
    status_work_end(1.05);
    CHECK(status_log_turn(&log, 2.0, 1));
    CHECK(strcmp(log.slow, "The window stopped for 2.0 s") == 0);
    CHECK(status_log_turn(&log, 0.5, 2));   /* the work above was forgotten with its turn */
    CHECK(strcmp(log.slow, "The window stopped for 0.5 s") == 0);
}

static void test_nested_work_is_named_by_the_inner_one_that_took_the_time(void)
{
    static StatusLog log;
    status_work_begin("Opening the project", 0.0);
    status_work_begin("Reading the masks", 0.1);
    status_work_end(1.1);
    status_work_end(1.2);
    CHECK(status_log_turn(&log, 1.2, 1));
    CHECK(strncmp(log.slow, "Reading the masks stopped", 25) == 0);
}

int main(void)
{
    test_a_status_is_kept_once_while_it_stays();
    test_only_the_newest_are_kept();
    test_a_short_turn_is_no_stall();
    test_a_stall_is_named_by_the_work_that_took_most_of_it();
    test_a_stall_with_no_named_work_says_only_that();
    test_nested_work_is_named_by_the_inner_one_that_took_the_time();
    return TEST_REPORT();
}
