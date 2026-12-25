#include <core/common_defines.h>
#include <furi_hal_resources.h>
#include <furi_hal_light.h>
#include <lp5562.h>
#include <stdint.h>
#include <momentum/momentum.h>
#include <rgb_backlight.h>

#define LED_CURRENT_RED   (50u)
#define LED_CURRENT_GREEN (50u)
#define LED_CURRENT_BLUE  (50u)
#define LED_CURRENT_WHITE (150u)

static bool rainbow_running = false;
static uint8_t rgb_values[3] = {0, 0, 0};

/*
 * LP5562 instruction helpers. The ramp timings use the same encoding as
 * lp5562_execute_ramp(); delays use the driver's 32x prescaler.
 */
static uint16_t rainbow_delay(uint8_t milliseconds) {
    uint16_t ticks = ((uint16_t)milliseconds * 2U + 31U) / 32U;
    if(ticks == 0) ticks = 1;
    if(ticks > 0x3F) ticks = 0x3F;
    return (uint16_t)(0x4000U | (ticks << 8));
}

static void furi_hal_light_rainbow_stop_locked(void) {
    if(!rainbow_running) return;

    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine1);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine2);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine3);
    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);
    rainbow_running = false;
}

static void furi_hal_light_rainbow_start_locked(void) {
    if(rainbow_running) return;

    /*
     * Each LP5562 engine controls one RGB channel. The three triangle waves
     * have equal cycle lengths and staggered phase delays, producing a
     * continuously changing rainbow without MCU-side polling.
     */
    const uint16_t ramp_step = 7U; /* approximately one second for 0..255 */
    uint16_t red_program[16] = {0};
    uint16_t green_program[16] = {0};
    uint16_t blue_program[16] = {0};

    /* SET PWM 0, phase delay, RAMP UP, RAMP DOWN, matching delay, GOTO 0. */
    red_program[0] = 0x4000U;
    red_program[1] = rainbow_delay(0);
    red_program[2] = (uint16_t)((ramp_step << 8) | 0x7FU);
    red_program[3] = (uint16_t)((ramp_step << 8) | 0xFFU);
    red_program[4] = rainbow_delay(667);
    red_program[5] = 0x0000U;

    green_program[0] = 0x4000U;
    green_program[1] = rainbow_delay(333);
    green_program[2] = (uint16_t)((ramp_step << 8) | 0x7FU);
    green_program[3] = (uint16_t)((ramp_step << 8) | 0xFFU);
    green_program[4] = rainbow_delay(334);
    green_program[5] = 0x0000U;

    blue_program[0] = 0x4000U;
    blue_program[1] = rainbow_delay(667);
    blue_program[2] = (uint16_t)((ramp_step << 8) | 0x7FU);
    blue_program[3] = (uint16_t)((ramp_step << 8) | 0xFFU);
    blue_program[4] = rainbow_delay(0);
    blue_program[5] = 0x0000U;

    lp5562_execute_program(
        &furi_hal_i2c_handle_power, LP5562Engine3, LP5562ChannelRed, red_program);
    lp5562_execute_program(
        &furi_hal_i2c_handle_power, LP5562Engine2, LP5562ChannelGreen, green_program);
    lp5562_execute_program(
        &furi_hal_i2c_handle_power, LP5562Engine1, LP5562ChannelBlue, blue_program);

    rainbow_running = true;
}

void furi_hal_light_init(void) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);

    lp5562_reset(&furi_hal_i2c_handle_power);

    lp5562_set_channel_current(&furi_hal_i2c_handle_power, LP5562ChannelRed, LED_CURRENT_RED);
    lp5562_set_channel_current(&furi_hal_i2c_handle_power, LP5562ChannelGreen, LED_CURRENT_GREEN);
    lp5562_set_channel_current(&furi_hal_i2c_handle_power, LP5562ChannelBlue, LED_CURRENT_BLUE);
    lp5562_set_channel_current(&furi_hal_i2c_handle_power, LP5562ChannelWhite, LED_CURRENT_WHITE);

    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelRed, 0x00);
    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelGreen, 0x00);
    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelBlue, 0x00);
    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelWhite, 0x00);

    lp5562_enable(&furi_hal_i2c_handle_power);
    lp5562_configure(&furi_hal_i2c_handle_power);

    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);

    furi_hal_light_rainbow_start_locked();
    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_set(Light light, uint8_t value) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);

    if(light & (LightRed | LightGreen | LightBlue)) {
        furi_hal_light_rainbow_stop_locked();
        lp5562_set_channel_src(
            &furi_hal_i2c_handle_power,
            LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
            LP5562Direct);
    }

    if(light & LightRed) {
        rgb_values[0] = value;
        lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelRed, value);
    }
    if(light & LightGreen) {
        rgb_values[1] = value;
        lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelGreen, value);
    }
    if(light & LightBlue) {
        rgb_values[2] = value;
        lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelBlue, value);
    }

    if((light & (LightRed | LightGreen | LightBlue)) &&
       (rgb_values[0] == 0) && (rgb_values[1] == 0) && (rgb_values[2] == 0)) {
        furi_hal_light_rainbow_start_locked();
    }

    if(light & LightBacklight) {
        if(momentum_settings.rgb_backlight) {
            rgb_backlight_update(value, false);
        } else {
            uint8_t prev =
                lp5562_get_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelWhite);
            lp5562_execute_ramp(
                &furi_hal_i2c_handle_power, LP5562Engine1, LP5562ChannelWhite, prev, value, 100);
        }
    }
    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_blink_start(Light light, uint8_t brightness, uint16_t on_time, uint16_t period) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);
    furi_hal_light_rainbow_stop_locked();
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine1);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine2);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine3);
    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);
    LP5562Channel led_ch = 0;
    if(light & LightRed) led_ch |= LP5562ChannelRed;
    if(light & LightGreen) led_ch |= LP5562ChannelGreen;
    if(light & LightBlue) led_ch |= LP5562ChannelBlue;
    lp5562_execute_blink(
        &furi_hal_i2c_handle_power, LP5562Engine2, led_ch, on_time, period, brightness);
    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_blink_stop(void) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);
    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine2);
    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_blink_set_color(Light light) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);
    LP5562Channel led_ch = 0;
    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);
    if(light & LightRed) led_ch |= LP5562ChannelRed;
    if(light & LightGreen) led_ch |= LP5562ChannelGreen;
    if(light & LightBlue) led_ch |= LP5562ChannelBlue;
    lp5562_set_channel_src(&furi_hal_i2c_handle_power, led_ch, LP5562Engine2);
    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_sequence(const char* sequence) {
    do {
        switch(*sequence) {
        case 'R':
            furi_hal_light_set(LightRed, 0xFF);
            break;
        case 'r':
            furi_hal_light_set(LightRed, 0x00);
            break;
        case 'G':
            furi_hal_light_set(LightGreen, 0xFF);
            break;
        case 'g':
            furi_hal_light_set(LightGreen, 0x00);
            break;
        case 'B':
            furi_hal_light_set(LightBlue, 0xFF);
            break;
        case 'b':
            furi_hal_light_set(LightBlue, 0x00);
            break;
        case 'W':
            furi_hal_light_set(LightBacklight, 0xFF);
            break;
        case 'w':
            furi_hal_light_set(LightBacklight, 0x00);
            break;
        case '.':
            furi_delay_ms(250);
            break;
        case '-':
            furi_delay_ms(500);
            break;
        default:
            break;
        }
        sequence++;
    } while(*sequence != 0);
}
