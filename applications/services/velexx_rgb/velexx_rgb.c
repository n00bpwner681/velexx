#include <furi.h>
#include <furi_hal_light.h>

static void rainbow_tick(void* ctx) {
    UNUSED(ctx);
    static uint16_t hue = 0;
    hue = (hue + 4) % 1536;

    uint8_t part = hue / 256;
    uint8_t up = hue % 256;
    uint8_t down = 255 - up;
    uint8_t r = 0, g = 0, b = 0;

    switch(part) {
    case 0:
        r = 255;
        g = up;
        break;
    case 1:
        r = down;
        g = 255;
        break;
    case 2:
        g = 255;
        b = up;
        break;
    case 3:
        g = down;
        b = 255;
        break;
    case 4:
        r = up;
        b = 255;
        break;
    default:
        r = 255;
        b = down;
        break;
    }

    furi_hal_light_set(LightRed, r);
    furi_hal_light_set(LightGreen, g);
    furi_hal_light_set(LightBlue, b);
}

int32_t velexx_rgb_service(void* p) {
    UNUSED(p);

    FuriTimer* timer = furi_timer_alloc(rainbow_tick, FuriTimerTypePeriodic, NULL);
    furi_timer_start(timer, 40); // ~25 FPS

    // Keep the service alive forever
    while(1) {
        furi_delay_ms(1000);
    }

    return 0;
}
