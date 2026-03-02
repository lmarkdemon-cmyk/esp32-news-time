#include "app_state.h"
#include <string.h>

void app_state_init(app_state_t *s)
{
    memset(s, 0, sizeof(*s));
    strncpy(s->headline, "Connecting...", sizeof(s->headline));
    s->headline[sizeof(s->headline) - 1] = 0;
}

void app_state_set_headline(app_state_t *s, const char *txt)
{
    if (!s || !txt) return;
    strncpy(s->headline, txt, sizeof(s->headline));
    s->headline[sizeof(s->headline) - 1] = 0;
    s->headline_ready = true;
}
