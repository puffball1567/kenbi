static int ticks;

void tick_irq(void) {
    __asm__ volatile("nop");
    ticks++;
}
