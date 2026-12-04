/* test_args_expand (tests/test_args.h): "@list" stands for the lines of a file, so a CD test with thousands of paths starts on Windows (a command line holds 32 767
 * characters there). Other arguments are left alone. */
#include "test.h"
#include "test_args.h"
#include "test_tmp.h"

#include <unistd.h>

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

int main(void)
{
    char dir[256];
    test_tmp_template(dir, sizeof dir, "tnfs_args_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char list[320];
    snprintf(list, sizeof list, "%s/list.txt", dir);

    write_file(list, "C:/cd/A.QFS\r\n\nC:/cd/B dir/B.FSH\nlast-without-newline");
    char at[330];
    snprintf(at, sizeof at, "@%s", list);
    char *argv_in[] = { "prog", at, NULL };
    char **argv = argv_in;
    int argc = 2;
    CHECK_EQ_INT(test_args_expand(&argc, &argv), 1);
    CHECK_EQ_INT(argc, 4);
    CHECK(strcmp(argv[0], "prog") == 0);
    CHECK(strcmp(argv[1], "C:/cd/A.QFS") == 0);   /* the CR of a CRLF is dropped */
    CHECK(strcmp(argv[2], "C:/cd/B dir/B.FSH") == 0);   /* a space is part of the name; the empty line is skipped */
    CHECK(strcmp(argv[3], "last-without-newline") == 0);
    CHECK(argv[4] == NULL);

    /* thousands of paths: well over a Windows command line */
    FILE *big = fopen(list, "wb");
    CHECK(big != NULL);
    for (int i = 0; big != NULL && i < 5000; i++) fprintf(big, "C:/some/long/folder/of/the/cd/FILE%05d.QFS\n", i);
    if (big != NULL) fclose(big);
    argv = argv_in;
    argc = 2;
    CHECK_EQ_INT(test_args_expand(&argc, &argv), 1);
    CHECK_EQ_INT(argc, 5001);
    CHECK(strcmp(argv[5000], "C:/some/long/folder/of/the/cd/FILE04999.QFS") == 0);

    /* other arguments are not touched; a missing list is an error; an empty list leaves the program name alone */
    char *plain[] = { "prog", "a.QFS", "b.QFS", NULL };
    argv = plain;
    argc = 3;
    CHECK_EQ_INT(test_args_expand(&argc, &argv), 0);
    CHECK_EQ_INT(argc, 3);
    char *one[] = { "prog", "x.QFS", NULL };
    argv = one;
    argc = 2;
    CHECK_EQ_INT(test_args_expand(&argc, &argv), 0);
    char *gone_in[] = { "prog", "@/no/such/list", NULL };
    argv = gone_in;
    argc = 2;
    CHECK_EQ_INT(test_args_expand(&argc, &argv), -1);
    write_file(list, "");
    argv = argv_in;
    argc = 2;
    CHECK_EQ_INT(test_args_expand(&argc, &argv), 1);
    CHECK_EQ_INT(argc, 1);

    unlink(list);
    rmdir(dir);
    return TEST_REPORT();
}
