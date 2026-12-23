/* The lane marks of an NFS III track looked up by place (core/formats/nfs3_marks.c), on marks made here. No CD files. */
#include "formats/nfs3_marks.h"
#include "test.h"

#include <math.h>

int main(void)
{
    /* two marks 0.5 m wide and 6 m long: one along z at x 0, its short sides first; one along x at z 100, its long sides first */
    Nfs3Quad quads[5] = {
        { .corner = { { -0.25f, 1, 0 }, { 0.25f, 1, 0 }, { 0.25f, 1, 6 }, { -0.25f, 1, 6 } } },
        { .corner = { { 50, 0, 100.5f }, { 56, 0, 100.5f }, { 56, 0, 100 }, { 50, 0, 100 } } },
        /* damaged ones, left out of the grid: not a number, out of any track, and far too long for a mark */
        { .corner = { { NAN, 0, 0 }, { 1, 0, 0 }, { 1, 0, 6 }, { 0, 0, 6 } } },
        { .corner = { { -1e30f, 0, -1e30f }, { 1, 0, 0 }, { 1, 0, 6 }, { 0, 0, 6 } } },
        { .corner = { { -500, 0, 0 }, { 500, 0, 0 }, { 500, 0, 6 }, { -500, 0, 6 } } },
    };
    Nfs3Frd frd = { .marks = quads, .mark_count = 5 };
    Nfs3Marks *marks = nfs3_marks_new(&frd);
    CHECK(marks != NULL);
    int mark = -1;
    double across = -1;
    CHECK(nfs3_marks_at(marks, 0.125, 3, 1, &mark, &across) && mark == 0 && fabs(across - 0.75) < 0.01);
    CHECK(nfs3_marks_at(marks, -0.125, 5.9, 2.5, &mark, &across) && mark == 0 && fabs(across - 0.25) < 0.01);
    CHECK(nfs3_marks_at(marks, 53, 100.125, 0, &mark, &across) && mark == 1 && (fabs(across - 0.25) < 0.01 || fabs(across - 0.75) < 0.01));
    CHECK(!nfs3_marks_at(marks, 0.3, 3, 1, &mark, &across));       /* past its side */
    CHECK(!nfs3_marks_at(marks, 0, 6.1, 1, &mark, &across));       /* past its end */
    CHECK(!nfs3_marks_at(marks, 0, 3, 4, &mark, &across));         /* a road above */
    CHECK(!nfs3_marks_at(marks, 1000, 1000, 0, &mark, &across));
    CHECK(!nfs3_marks_at(marks, 200, 3, 0, &mark, &across));       /* none of the damaged */
    nfs3_marks_free(marks);
    Nfs3Frd none = { 0 };
    marks = nfs3_marks_new(&none);
    CHECK(marks != NULL && !nfs3_marks_at(marks, 0, 0, 0, &mark, &across));
    nfs3_marks_free(marks);
    return TEST_REPORT();
}
