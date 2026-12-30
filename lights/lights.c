/*
 * Copyright (C) 2026 The LineageOS Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * Lights HAL for Xiaomi Redmi Note 4 MTK (nikel):
 *   backlight                       -> /sys/class/leds/lcd-backlight/brightness
 *   buttons                         -> /sys/class/leds/button-backlight/brightness
 *   battery/notifications/attention -> /sys/class/leds/{red,green,blue}
 *                                      (priority: attention > notifications > battery)
 */

#define LOG_TAG "lights.nikel"

#include <log/log.h>

#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <hardware/hardware.h>
#include <hardware/lights.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static struct light_state_t g_battery;
static struct light_state_t g_notification;
static struct light_state_t g_attention;

#define LCD_BRIGHTNESS_FILE     "/sys/class/leds/lcd-backlight/brightness"
#define BUTTON_BRIGHTNESS_FILE  "/sys/class/leds/button-backlight/brightness"

#define RED_LED_DIR             "/sys/class/leds/red"
#define GREEN_LED_DIR           "/sys/class/leds/green"
#define BLUE_LED_DIR            "/sys/class/leds/blue"

static int write_str(const char *path, const char *str)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        ALOGE("write_str failed to open %s (%s)", path, strerror(errno));
        return -errno;
    }
    size_t len = strlen(str);
    ssize_t written = write(fd, str, len);
    close(fd);
    return (written == (ssize_t)len) ? 0 : -errno;
}

static int write_int(const char *path, int value)
{
    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%d\n", value);
    return write_str(path, buffer);
}

static int is_lit(const struct light_state_t *state)
{
    return state->color & 0x00ffffff;
}

static int rgb_to_brightness(const struct light_state_t *state)
{
    int color = state->color & 0x00ffffff;
    return ((77 * ((color >> 16) & 0xff)) + (150 * ((color >> 8) & 0xff)) +
            (29 * (color & 0xff))) >> 8;
}

static int set_light_backlight(struct light_device_t *dev __unused,
                               const struct light_state_t *state)
{
    int err;
    int brightness = rgb_to_brightness(state);

    pthread_mutex_lock(&g_lock);
    err = write_int(LCD_BRIGHTNESS_FILE, brightness);
    pthread_mutex_unlock(&g_lock);
    return err;
}

static int set_light_buttons(struct light_device_t *dev __unused,
                             const struct light_state_t *state)
{
    int err;
    int brightness = rgb_to_brightness(state);

    pthread_mutex_lock(&g_lock);
    err = write_int(BUTTON_BRIGHTNESS_FILE, brightness);
    pthread_mutex_unlock(&g_lock);
    return err;
}

static void set_channel_led(const char *dir, int level, int blink, int on_ms, int off_ms)
{
    char path[96];

    if (level <= 0) {
        snprintf(path, sizeof(path), "%s/delay_off", dir);
        if (access(path, W_OK) == 0)
            write_int(path, 0);
        snprintf(path, sizeof(path), "%s/brightness", dir);
        write_int(path, 0);
        return;
    }

    if (blink && on_ms > 0 && off_ms > 0) {
        snprintf(path, sizeof(path), "%s/delay_on", dir);
        if (access(path, W_OK) != 0) {
            snprintf(path, sizeof(path), "%s/trigger", dir);
            write_str(path, "timer\n");
        }
        snprintf(path, sizeof(path), "%s/delay_on", dir);
        write_int(path, on_ms);
        snprintf(path, sizeof(path), "%s/delay_off", dir);
        write_int(path, off_ms);
        snprintf(path, sizeof(path), "%s/brightness", dir);
        write_int(path, level);
    } else {
        snprintf(path, sizeof(path), "%s/delay_off", dir);
        if (access(path, W_OK) == 0)
            write_int(path, 0);
        snprintf(path, sizeof(path), "%s/brightness", dir);
        write_int(path, level);
    }
}

static int apply_rgb_led_locked(const struct light_state_t *state)
{
    int color = state->color & 0x00ffffff;
    int r = (color >> 16) & 0xff;
    int g = (color >> 8) & 0xff;
    int b = color & 0xff;
    int blink = (state->flashMode == LIGHT_FLASH_TIMED ||
                 state->flashMode == LIGHT_FLASH_HARDWARE) &&
                state->flashOnMS > 0 && state->flashOffMS > 0;

    /* Clear all channels first to keep RGB blink phases aligned and avoid bleed */
    set_channel_led(RED_LED_DIR, 0, 0, 0, 0);
    set_channel_led(GREEN_LED_DIR, 0, 0, 0, 0);
    set_channel_led(BLUE_LED_DIR, 0, 0, 0, 0);

    if (color == 0)
        return 0;

    if (r > 0)
        set_channel_led(RED_LED_DIR, r, blink, state->flashOnMS, state->flashOffMS);
    if (g > 0)
        set_channel_led(GREEN_LED_DIR, g, blink, state->flashOnMS, state->flashOffMS);
    if (b > 0)
        set_channel_led(BLUE_LED_DIR, b, blink, state->flashOnMS, state->flashOffMS);

    return 0;
}

static int refresh_rgb_led_locked(void)
{
    if (is_lit(&g_attention))
        return apply_rgb_led_locked(&g_attention);
    if (is_lit(&g_notification))
        return apply_rgb_led_locked(&g_notification);
    return apply_rgb_led_locked(&g_battery);
}

static int set_light_battery(struct light_device_t *dev __unused,
                             const struct light_state_t *state)
{
    int err;
    pthread_mutex_lock(&g_lock);
    g_battery = *state;
    err = refresh_rgb_led_locked();
    pthread_mutex_unlock(&g_lock);
    return err;
}

static int set_light_notifications(struct light_device_t *dev __unused,
                                   const struct light_state_t *state)
{
    int err;
    pthread_mutex_lock(&g_lock);
    g_notification = *state;
    err = refresh_rgb_led_locked();
    pthread_mutex_unlock(&g_lock);
    return err;
}

static int set_light_attention(struct light_device_t *dev __unused,
                               const struct light_state_t *state)
{
    int err;
    pthread_mutex_lock(&g_lock);
    g_attention = *state;
    err = refresh_rgb_led_locked();
    pthread_mutex_unlock(&g_lock);
    return err;
}

static int close_lights(struct light_device_t *dev)
{
    free(dev);
    return 0;
}

static int open_lights(const struct hw_module_t *module, const char *name,
                       struct hw_device_t **device)
{
    int (*set_light)(struct light_device_t *dev,
                     const struct light_state_t *state);
    struct light_device_t *dev;

    if (!strcmp(LIGHT_ID_BACKLIGHT, name))
        set_light = set_light_backlight;
    else if (!strcmp(LIGHT_ID_BUTTONS, name))
        set_light = set_light_buttons;
    else if (!strcmp(LIGHT_ID_BATTERY, name))
        set_light = set_light_battery;
    else if (!strcmp(LIGHT_ID_NOTIFICATIONS, name))
        set_light = set_light_notifications;
    else if (!strcmp(LIGHT_ID_ATTENTION, name))
        set_light = set_light_attention;
    else
        return -EINVAL;

    dev = calloc(1, sizeof(*dev));
    if (!dev)
        return -ENOMEM;

    dev->common.tag = HARDWARE_DEVICE_TAG;
    dev->common.version = LIGHTS_DEVICE_API_VERSION_2_0;
    dev->common.module = (struct hw_module_t *)module;
    dev->common.close = (int (*)(struct hw_device_t *))close_lights;
    dev->set_light = set_light;

    *device = (struct hw_device_t *)dev;
    return 0;
}

static struct hw_module_methods_t lights_module_methods = {
    .open = open_lights,
};

struct hw_module_t HAL_MODULE_INFO_SYM = {
    .tag = HARDWARE_DEVICE_TAG,
    .version_major = 1,
    .version_minor = 0,
    .id = LIGHTS_HARDWARE_MODULE_ID,
    .name = "nikel lights module",
    .author = "The LineageOS Project",
    .methods = &lights_module_methods,
};
