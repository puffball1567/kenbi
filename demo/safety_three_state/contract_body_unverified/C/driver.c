struct device { int (*read)(char *out, unsigned n); };

int flash_copy(char *out, unsigned n);   /* vendor library, no source */

static int flash_read(char *out, unsigned n) {
    return flash_copy(out, n);
}

void device_init(struct device *dev) {
    dev->read = flash_read;
}

int poll_irq(struct device *dev, char *out, unsigned n) {
    return dev->read(out, n);
}
