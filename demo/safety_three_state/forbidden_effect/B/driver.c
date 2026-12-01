#include <stdlib.h>

static char small[32];
static char *pending;

void uart_irq(const char *rx, unsigned len) {
    char *packet = small;
    if (len > sizeof small) packet = malloc(len);
    if (!packet) return;
    for (unsigned i = 0; i < len; i++) packet[i] = rx[i];
    pending = packet;
}
