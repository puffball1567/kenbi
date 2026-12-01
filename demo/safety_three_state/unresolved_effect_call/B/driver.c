void rx_irq(void (*on_rx)(int byte), int byte) {
    on_rx(byte);
}
