void uart_irq(const char *rx, unsigned len, char *out, unsigned cap) {
    if (len > cap) return;
    for (unsigned i = 0; i < len; i++) out[i] = rx[i];
}
