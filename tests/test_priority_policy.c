/* TNFS_PRIORITY: on by default, off only for "0". */
#include "game/platform/priority_policy.h"
#include "test.h"

int main(void)
{
    CHECK_EQ_INT(priority_policy_wanted(NULL), 1);
    CHECK_EQ_INT(priority_policy_wanted(""), 1);
    CHECK_EQ_INT(priority_policy_wanted("1"), 1);
    CHECK_EQ_INT(priority_policy_wanted("0"), 0);
    CHECK_EQ_INT(priority_policy_wanted("00"), 1);
    return TEST_REPORT();
}
