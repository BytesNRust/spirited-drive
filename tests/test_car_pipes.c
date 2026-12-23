/* Where each car's exhaust pipes end (core/formats/car_pipes.h): the value's form, and the file every car of the CD has in data/car_pipes. */
#include "formats/car_pipes.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

static void test_a_value_is_one_to_four_points(void)
{
    CarPipes p;
    CHECK(car_pipes_parse("0.45,0.40,0.30", &p));
    CHECK_EQ_INT(p.count, 1);
    CHECK(p.at[0][0] == 0.45f && p.at[0][1] == 0.40f && p.at[0][2] == 0.30f);
    CHECK(car_pipes_parse(" 0.5,0.3,0.9 ; -0.5, 0.3, 0.9", &p));
    CHECK_EQ_INT(p.count, 2);
    CHECK(p.at[1][0] == -0.5f);
    CHECK(car_pipes_parse("0,0,0;0,0,0;0,0,0;0,0,0", &p));
    CHECK_EQ_INT(p.count, 4);
}

static void test_what_is_not_a_value_is_refused(void)
{
    static const char *const bad[] = { "", "1,2", "0,0,0;", "0,0,0;0,0,0;0,0,0;0,0,0;0,0,0", "a,0,0", "0,0,0x", "1.6,0,0", "0,-0.1,0", "0,1.6,0", "0,0,-1.1", "0,0,3.1", "nan,0,0" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CarPipes p = { .count = 7 };
        CHECK(!car_pipes_parse(bad[i], &p));
        CHECK_EQ_INT(p.count, 7);   /* untouched */
    }
}

static void test_format_writes_what_parse_reads(void)
{
    CarPipes p, back;
    CHECK(car_pipes_parse("0.5,0.3,0.9;-0.55,0.3,1", &p));
    char text[128];
    CHECK(car_pipes_format(&p, text, sizeof text));
    CHECK(strcmp(text, "0.50,0.30,0.90;-0.55,0.30,1.00") == 0);
    CHECK(car_pipes_parse(text, &back));
    CHECK(memcmp(&p, &back, sizeof p) == 0);
    char small[8];
    CHECK(!car_pipes_format(&p, small, sizeof small));
}

static void test_a_file_is_the_pipes_line_with_comments(void)
{
    const char *const text = "# the twin pipes\r\npipes = 0.5,0.3,0.9;-0.5,0.3,0.9\r\n";
    CarPipes p;
    CHECK(car_pipes_file(text, strlen(text), &p));
    CHECK_EQ_INT(p.count, 2);
    CHECK(!car_pipes_file("# nothing\n", 10, &p));
    CHECK(!car_pipes_file("pipes=9,9,9\n", 12, &p));
}

/* the eight cars of the CD and the Warrior each have theirs */
static void test_every_car_of_the_cd_has_its_pipes(void)
{
    static const char *const stem[] = { "TSupra", "LDiabl", "P911", "CZR1", "F512TR", "DVIPER", "ANSX", "MRX7", "Traffc" };
    for (size_t i = 0; i < sizeof stem / sizeof stem[0]; i++) {
        char path[1024], text[2048];
        snprintf(path, sizeof path, TNFS_SOURCE_DIR "/data/car_pipes/%s.txt", stem[i]);
        FILE *const f = fopen(path, "rb");
        CHECK(f != NULL);
        if (f == NULL) continue;
        const size_t n = fread(text, 1, sizeof text, f);
        fclose(f);
        CarPipes p;
        CHECK(car_pipes_file(text, n, &p));
    }
}

int main(void)
{
    test_a_value_is_one_to_four_points();
    test_what_is_not_a_value_is_refused();
    test_format_writes_what_parse_reads();
    test_a_file_is_the_pipes_line_with_comments();
    test_every_car_of_the_cd_has_its_pipes();
    return TEST_REPORT();
}
