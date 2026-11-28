void board_ack(int line);
void board_trace(int line);

void timer_irq(int line) {
    board_ack(line);
    board_trace(line);
}
