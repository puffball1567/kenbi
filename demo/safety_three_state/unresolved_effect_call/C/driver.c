static int last;

static void store_byte(int byte) { last = byte; }

static void deliver(void (*on_rx)(int byte), int byte) {
    on_rx(byte);
}

void rx_irq(int byte) {
    deliver(store_byte, byte);
}
