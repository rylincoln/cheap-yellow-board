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

/* Setup opened from the panel closes itself if nobody saves, so a stray tap
   can't leave the parents without their numbers. First-run setup stays. */
static void test_setup_closes_itself(void)
{
    CHECK(!setup_should_close(true, false, 1000, 1000 + SETUP_IDLE_MS - 1));
    CHECK(setup_should_close(true, false, 1000, 1000 + SETUP_IDLE_MS));
    CHECK(!setup_should_close(false, false, 1000, 1000 + 10 * SETUP_IDLE_MS)); /* first run */
    CHECK(!setup_should_close(true, true, 1000, 1000 + SETUP_IDLE_MS)); /* saved: restarting */
    CHECK(SETUP_IDLE_MS == 10 * 60 * 1000);
}

int main(void)
{
    test_link_offline();
    test_setup_closes_itself();
    CHECK_DONE();
}
