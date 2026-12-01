#include <stdlib.h>

struct device { int (*read)(char *out, unsigned n); };

static char small[16];
static char *big;

static int ram_read(char *out, unsigned n) {
    const char *src = small;
    if (n > sizeof small) {
        if (!big) big = malloc(64);
        if (!big) return -1;
        src = big;
    }
    for (unsigned i = 0; i < n && i < 64; i++) out[i] = src[i];
    return 0;
}

void device_init(struct device *dev) {
    dev->read = ram_read;
}

int poll_irq(struct device *dev, char *out, unsigned n) {
    return dev->read(out, n);
}
