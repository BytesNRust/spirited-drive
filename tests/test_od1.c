/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Over Drivin' PS1 car archives (core/formats/od1.c) on bytes the test builds: members by name, and what is not an archive. */
#include "formats/od1.h"
#include "od1_build.h"
#include "test.h"

#include <string.h>

static void reads_members_by_name(void)
{
    uint8_t file[256];
    const char *const names[] = { "BCNR.PDN", "bcnr.por", "BCNR.PBS" };
    const char *const data[] = { "phys", "mesh!", "specs" };
    const size_t size = od1_build(file, names, data, 3);
    Od1Member list[8];
    CHECK_EQ_INT(od1_members(file, size, list, 8), 3);
    CHECK(strcmp(list[1].name, "bcnr.por") == 0);
    CHECK_EQ_INT(list[1].size, 5);
    const uint8_t *p = NULL;
    size_t n = 0;
    CHECK_EQ_INT(od1_member(file, size, "BCNR.POR", &p, &n), 1);   /* the case of a name does not matter */
    CHECK_EQ_INT(n, 5);
    CHECK(p != NULL && memcmp(p, "mesh!", 5) == 0);
    CHECK_EQ_INT(od1_member(file, size, "BCNR.GRO", &p, &n), 0);
    CHECK_EQ_INT(od1_members(file, size, NULL, 0), 3);   /* just counts */
}

static void refuses_what_is_not_an_archive(void)
{
    uint8_t file[256];
    const char *const names[] = { "A.PDN" };
    const char *const data[] = { "phys" };
    const size_t size = od1_build(file, names, data, 1);
    Od1Member list[4];
    const uint8_t *p;
    size_t n;
    CHECK_EQ_INT(od1_members(file, size - 1, list, 4), 0);   /* a member runs past the end */
    CHECK_EQ_INT(od1_members(file, 5, list, 4), 0);          /* the header is cut */
    CHECK_EQ_INT(od1_members(NULL, 0, list, 4), 0);
    uint8_t bad[256];
    memcpy(bad, file, size);
    bad[0] = 'B';
    CHECK_EQ_INT(od1_members(bad, size, list, 4), 0);        /* not C0FB */
    memcpy(bad, file, size);
    bad[5] = 0;
    CHECK_EQ_INT(od1_members(bad, size, list, 4), 0);        /* no member */
    memcpy(bad, file, size);
    bad[5] = 200;
    CHECK_EQ_INT(od1_members(bad, size, list, 4), 0);        /* a count the header cannot hold */
    memcpy(bad, file, size);
    memset(bad + 12, 'x', size - 12);
    CHECK_EQ_INT(od1_members(bad, size, list, 4), 0);        /* a name with no end */
    CHECK_EQ_INT(od1_member(bad, size, "A.PDN", &p, &n), 0);
}

int main(void)
{
    reads_members_by_name();
    refuses_what_is_not_an_archive();
    return TEST_REPORT();
}
