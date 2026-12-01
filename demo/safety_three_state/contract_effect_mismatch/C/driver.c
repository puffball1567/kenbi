#include <stdlib.h>

struct device { int (*read)(char *out, unsigned n); };

static char cache[64];

static int ram_read(char *out, unsigned n) {
    for (unsigned i = 0; i < n && i < 64; i++) out[i] = cache[i];
    return 0;
}

void device_init(struct device *dev) {
    dev->read = ram_read;
}

int poll_irq(struct device *dev, char *out, unsigned n) {
    return dev->read(out, n);
}
