struct device { void (*on_rx)(int byte); };

void rx_irq(struct device *dev, int byte) {
    dev->on_rx(byte);
}
