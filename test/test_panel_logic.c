#include "check.h"
#include "panel_logic.h"

static void test_link_offline(void)
{
    link_health_t l = {0};
    link_health_result(&l, false, 0);
    link_health_result(&l, false, 5000);
    CHECK(!link_health_offline(&l));
    link_health_result(&l, false, 10000);
    CHECK(link_health_offline(&l));
    link_health_result(&l, true, 15000);
    CHECK(!link_health_offline(&l) && l.last_ok == 15000);
}

int main(void)
{
    test_link_offline();
    CHECK_DONE();
}
