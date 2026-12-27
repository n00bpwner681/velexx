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
static bool blink_running = false;
static uint8_t rgb_values[3] = {0, 0, 0};

static bool furi_hal_light_rgb_is_idle(void) {
    return (rgb_values[0] == 0) && (rgb_values[1] == 0) && (rgb_values[2] == 0);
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
    if(!momentum_settings.rainbow_led || rainbow_running || blink_running ||
       !furi_hal_light_rgb_is_idle())
        return;

    /*
     * Each engine drives one RGB channel. The channels are phase-shifted
     * by 120 degrees so at least two channels remain lit during transitions.
     * Initial waits run only once; each infinite branch loops over the ramps.
     *
     * LP5562 Ramp/Wait: prescale=0, step_time=10, increment=127 (128 steps).
     * A branch loop count of zero means repeat forever.
     */
    const uint16_t ramp_up = 0x0A7FU;
    const uint16_t ramp_down = 0x0AFFU;
    const uint16_t phase_wait = 0x7600U; /* ~842 ms */

    uint16_t red_program[16] = {0};
    uint16_t green_program[16] = {0};
    uint16_t blue_program[16] = {0};

    red_program[0] = 0x4000U; /* PWM = 0 */
    red_program[1] = 0x0100U; /* short wait */
    red_program[2] = ramp_up;
    red_program[3] = ramp_up;
    red_program[4] = ramp_down;
    red_program[5] = ramp_down;
    red_program[6] = 0xA002U; /* Infinite loop to ramp at step 2 */

    green_program[0] = 0x4000U;
    green_program[1] = phase_wait;
    green_program[2] = phase_wait;
    green_program[3] = ramp_up;
    green_program[4] = ramp_up;
    green_program[5] = ramp_down;
    green_program[6] = ramp_down;
    green_program[7] = 0xA003U; /* Infinite loop to ramp at step 3 */

    blue_program[0] = 0x4000U;
    blue_program[1] = phase_wait;
    blue_program[2] = phase_wait;
    blue_program[3] = phase_wait;
    blue_program[4] = phase_wait;
    blue_program[5] = ramp_up;
    blue_program[6] = ramp_up;
    blue_program[7] = ramp_down;
    blue_program[8] = ramp_down;
    blue_program[9] = 0xA005U; /* Infinite loop to ramp at step 5 */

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

void furi_hal_light_rainbow_set(bool enabled) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);

    furi_hal_light_rainbow_stop_locked();
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine1);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine2);
    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine3);
    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);

    blink_running = false;
    rgb_values[0] = 0;
    rgb_values[1] = 0;
    rgb_values[2] = 0;
    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelRed, 0);
    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelGreen, 0);
    lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelBlue, 0);

    if(enabled) {
        furi_hal_light_rainbow_start_locked();
    }

    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_set(Light light, uint8_t value) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);

    if(light & (LightRed | LightGreen | LightBlue)) {
        furi_hal_light_rainbow_stop_locked();

        if(!blink_running) {
            lp5562_set_channel_src(
                &furi_hal_i2c_handle_power,
                LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
                LP5562Direct);
        }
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

    furi_hal_light_rainbow_start_locked();

    if(light & LightBacklight) {
        if(momentum_settings.rgb_backlight) {
            rgb_backlight_update(value, false);
        } else {
            lp5562_set_channel_src(&furi_hal_i2c_handle_power, LP5562ChannelWhite, LP5562Direct);
            lp5562_set_channel_value(&furi_hal_i2c_handle_power, LP5562ChannelWhite, value);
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
    blink_running = true;

    furi_hal_i2c_release(&furi_hal_i2c_handle_power);
}

void furi_hal_light_blink_stop(void) {
    furi_hal_i2c_acquire(&furi_hal_i2c_handle_power);

    lp5562_stop_program(&furi_hal_i2c_handle_power, LP5562Engine2);
    lp5562_set_channel_src(
        &furi_hal_i2c_handle_power,
        LP5562ChannelRed | LP5562ChannelGreen | LP5562ChannelBlue,
        LP5562Direct);
    blink_running = false;
    furi_hal_light_rainbow_start_locked();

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
