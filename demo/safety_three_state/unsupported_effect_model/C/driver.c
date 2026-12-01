static int ticks;

void cpu_settle(void);   /* written in assembly, in a file outside the checked sources */

void tick_irq(void) {
    cpu_settle();
    ticks++;
}
