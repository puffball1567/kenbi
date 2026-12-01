static int ticks;

void tick_irq(void) {
    ticks++;
}
