#include "panel_logic.h"

void link_health_result(link_health_t *l, bool ok, int64_t now)
{
    if (ok) {
        l->failures = 0;
        l->last_ok = now;
    } else {
        ++l->failures;
    }
}

bool link_health_offline(const link_health_t *l)
{
    return l->failures >= LINK_OFFLINE_FAILURES;
}

bool setup_should_close(bool cancelable, bool saved, int64_t opened_ms, int64_t now_ms)
{
    return cancelable && !saved && now_ms - opened_ms >= SETUP_IDLE_MS;
}
