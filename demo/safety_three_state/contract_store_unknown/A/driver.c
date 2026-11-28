struct device { int (*read)(char *out, unsigned n); };
typedef int (*read_fn)(char *out, unsigned n);

static int ram_read(char *out, unsigned n) {
    for (unsigned i = 0; i < n; i++) out[i] = 0;
    return 0;
}

read_fn pick_reader(void);

void device_init(struct device *dev) {
    dev->read = pick_reader();
}

int poll_irq(struct device *dev, char *out, unsigned n) {
    return dev->read(out, n);
}
