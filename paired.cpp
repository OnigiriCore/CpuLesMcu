#include "Vpaired.h"
#include <cstdio>
#include <cstdlib>

static Vpaired d;
static int ticks;

static void check(bool ok) {
    if (ok) return;
    std::fprintf(stderr, "fail t=%d cs=%d sck=%d gpio=%d pwm=%d tx=%d/%d\n",
                 ticks, d.cs_n, d.sck, d.gpio, d.pwm, d.tx0, d.tx1);
    std::abort();
}

static void tick(int count = 1) {
    while (count--) {
        d.clk = 0;
        d.eval();
        d.clk = 1;
        d.eval();
        ++ticks;
        check(d.tx0 == d.tx1);
    }
}

static void frame(unsigned word, int count = 16) {
    d.cs_n = 0;
    tick(8);
    for (int i = 0; i < count; ++i) {
        d.mosi = i < 16 ? ((word >> (15 - i)) & 1u) : 0;
        tick(6);
        d.sck = 1;
        tick(6);
        d.sck = 0;
        tick(6);
    }
    d.cs_n = 1;
}

static int wait_for_start() {
    int latency = 0;
    while (d.tx0 && latency < 10) {
        tick();
        ++latency;
    }
    check(latency > 0 && latency < 10 && !d.tx0);
    return latency;
}

int main() {
    constexpr int div = 1667;
    d.cs_n = 1;
    d.rst = 1;
    tick();
    d.rst = 0;
    tick(10);
    check(d.gpio == 0 && !d.pwm && d.tx0);
    frame(0x10a5);
    tick(8);
    check(d.gpio == 0xa5 && d.tx0);
    frame(0x2080);
    tick(512);
    int highs = 0;
    for (int i = 0; i < 256; ++i) {
        highs += d.pwm;
        tick();
    }
    check(highs == 128 && d.gpio == 0xa5 && d.tx0);

    // The 17-edge case has a fully valid 16-bit prefix.
    for (int n = 15; n <= 17; n += 2) {
        frame(0x30a6, n);
        tick(16);
        check(d.tx0);
    }
    frame(0x30a6);
    const int latency = wait_for_start();
    for (int b = 0; b < 10; ++b) {
        bool bit = b == 0 ? false : b == 9 ? true : (0xa6 >> (b - 1)) & 1;
        for (int i = 0; i < div; ++i) {
            check(d.tx0 == bit);
            tick();
        }
    }
    check(d.tx0 && d.gpio == 0xa5);

    // Issue another UART request and valid non-UART commands while TX is busy.
    frame(0x3000);
    wait_for_start();
    const int start = ticks;
    frame(0x30ff);
    tick(8);
    frame(0x105a);
    tick(8);
    frame(0x20ff);
    tick(264);
    check(d.gpio == 0x5a && d.pwm && !d.tx0);
    while (ticks - start < 9 * div) {
        check(!d.tx0 && d.pwm);
        tick();
    }
    // A queued second byte would pull TX low after the first stop bit.
    while (ticks - start < 12 * div) {
        check(d.tx0);
        tick();
    }
    std::printf("Both SPI-to-UART models: 0xa6 at %d clocks/bit; CS-to-start "
                "%d ticks; short/long refused; GPIO and PWM updated during TX; "
                "busy byte dropped\n", div, latency);
}
