#pragma once
#include <stdbool.h>
#include <stddef.h>

#define HEADLINE_MAX 256

typedef struct {
    char headline[HEADLINE_MAX];
    volatile bool headline_ready;
    volatile bool got_ip;
} app_state_t;

void app_state_init(app_state_t *s);
void app_state_set_headline(app_state_t *s, const char *txt);
