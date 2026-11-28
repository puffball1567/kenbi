static int ticks;

static void settle(void) {
    __asm__ volatile("nop");
}

void tick_irq(void) {
    settle();
    ticks++;
}
