#include <stdlib.h>

static char *pending;

static char *copy_packet(const char *src, unsigned len) {
    char *p = malloc(len);
    if (!p) return NULL;
    for (unsigned i = 0; i < len; i++) p[i] = src[i];
    return p;
}

void uart_irq(const char *rx, unsigned len) {
    pending = copy_packet(rx, len);
}
