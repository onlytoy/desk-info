#include "clock_face.h"

/* This adapter is scoped to the exported factory launcher and libcommonui build. */
enum {
    HOME_CREATE_RETURN = 0x14070,
    HOME_SELECT_RETURN = 0x14084,
    HOME_HEADBAR_RETURN = 0x140bc,
    HOME_CLICK_INDEX_RETURN = 0x12b5c,
    HOME_TOUCH_TARGET_RETURN = 0x13008,
    LAUNCH_QUEUED_MODULE_RETURN = 0x148c4,
    LAUNCH_MODULE_RETURN = 0x148ec,
    HEADBAR_PAINT_OFFSET = 0xf41c,
    HEADBAR_RTC_RETURN_OFFSET = 0xe25c,
    IDLE_BOX_SAVER_RETURN_OFFSET = 0x176d4,
    SLIDE_BITMAP_ARRAY_OFFSET = 0x30
};

struct native_time {
    int32_t hour, minute, second;
};

struct native_date {
    int32_t year, month, day, weekday, flags;
};

struct native_bitmap {
    uint16_t width, height, bytes_per_pixel, padding;
    uint8_t *pixels;
};

struct native_slide {
    int32_t canvas;
    uint8_t *state;
};

extern void *dlsym(void *handle, const char *symbol);
extern int open(const char *path, int flags, ...);
extern int read(int fd, void *buffer, unsigned size);
extern int close(int fd);
extern int strcmp(const char *left, const char *right);
extern char *strcpy(char *destination, const char *source);
extern int unsetenv(const char *name);
#define NEXT ((void *)(intptr_t)-1)
#define NATIVE_EXPORT __attribute__((visibility("default")))

__attribute__((constructor))
static void scope_preload_to_launcher(void)
{
    /* The wrapper loads only this adapter. Native child commands need their own loader environment. */
    unsetenv("LD_PRELOAD");
}

static struct native_slide *home;
static int home_painted;
static int return_to_clock;
static uint8_t *last_pixels;
static struct clock_time last_time;
static char current_weather[32];
static int last_weather_poll = -1;

#ifdef DESK_SINGLE_HOME
extern void *dlopen(const char *file, int mode);
extern int write(int fd, const void *buffer, unsigned size);
extern int rename(const char *old_path, const char *new_path);
extern int unlink(const char *path);

enum {
    HOME_FILES = 1, HOME_SETTINGS, HOME_TOGGLE_COLORS, HOME_TOGGLE_CITIES, HOME_FIRST_SWATCH,
    HOME_FIRST_CITY = HOME_FIRST_SWATCH + HOME_COLOR_COUNT
};
static const char color_path[] = "/var/upgrade/desk-clock-color";
static const char color_temp_path[] = "/var/upgrade/desk-clock-color.tmp";
static const char breathing_light_path[] = "/var/upgrade/desk-clock-breathing-light";
static const char breathing_light_temp_path[] = "/var/upgrade/desk-clock-breathing-light.tmp";

struct native_slide_options {
    int16_t left, top, right, bottom;
    void *pictures, *labels;
    int count, flags;
    void (*activate)(struct native_slide *, int, void *);
    void *context;
};

struct native_touch {
    int type, x, y, action;
};

static void (*activate_home_app)(struct native_slide *, int, void *);
static void *home_app_context;
static int pressed_button;
static int requested_button;
static struct home_status last_status = { .battery = -1 };
static int selected_color;
static int stored_color = -1;
static int selected_city = -1;
static int preferences_loaded;
static enum home_picker picker;
static struct native_bitmap *home_picture;
static int brightness_range_active;
static int stored_breathing_light = -1;
static int breathing_light_restore_attempts;

static struct native_bitmap *clock_bitmap(void);
NATIVE_EXPORT int slide_view_paint(struct native_slide *view);

static int read_saved_brightness(void)
{
    int (*get_flag)(const char *, char *, int) = dlsym(NEXT, "get_flag");
    char saved[3] = {0};
    if (!get_flag || get_flag("BL", saved, sizeof(saved)) != 0) return -1;
    int value = 0;
    for (unsigned i = 0; i < sizeof(saved) && saved[i]; ++i) {
        if (saved[i] < '0' || saved[i] > '9') return -1;
        value = value * 10 + saved[i] - '0';
    }
    return value;
}

static void restore_saved_brightness(const int *steps)
{
    int level = read_saved_brightness();
    if (level == 100) level = steps[0];
    int index = 0;
    while (index < 5 && steps[index] != level) ++index;
    if (index == 5) return;

    /* Restore the level without changing screen power or the body key backlight. */
    const int fd = open("/sys/class/backlight/owl_backlight/brightness", 1);
    if (fd < 0) return;
    const char digits[] = {'0' + level / 100, '0' + level / 10 % 10, '0' + level % 10};
    const int offset = level < 100;
    write(fd, digits + offset, sizeof(digits) - offset);
    close(fd);
}

static void set_brightness_range(void)
{
    if (brightness_range_active) return;
    /* The native read, apply, and save functions share this writable preset table. */
    int *steps = dlsym(NEXT, "bl_level");
    if (steps && steps[0] == 100 && steps[1] == 150 && steps[2] == 200 &&
        steps[3] == 320 && steps[4] == 640) {
        steps[0] = 50;
        brightness_range_active = 1;
        restore_saved_brightness(steps);
    }
}

NATIVE_EXPORT int lcd_read_brightness(int *index)
{
    int (*read_index)(int *) = dlsym(NEXT, "lcd_read_brightness");
    if (!read_index) return -1;
    const int result = read_index(index);
    if (result == 0 && index && *index == 2 && brightness_range_active) {
        /* A device that saved the previous minimum should still select the leftmost step. */
        if (read_saved_brightness() == 100) *index = 0;
    }
    return result;
}

NATIVE_EXPORT int systime_enter_screensaver(void)
{
    const uintptr_t headbar_paint = (uintptr_t)dlsym(NEXT, "headbar_paint");
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (home && headbar_paint &&
        caller == headbar_paint - HEADBAR_PAINT_OFFSET + IDLE_BOX_SAVER_RETURN_OFFSET) {
        int (*get_config)(const char *, void *, unsigned) = dlsym(NEXT, "get_config");
        int timeout = -1;
        if (get_config && get_config("BACKLIGHT_DURATION", &timeout, sizeof(timeout)) == sizeof(timeout) &&
            timeout == 0) return 0;
    }
    int (*enter)(void) = dlsym(NEXT, "systime_enter_screensaver");
    return enter ? enter() : -1;
}

static int load_choice(const char *path, int count)
{
    const int fd = open(path, 0);
    if (fd < 0) return -1;
    char value[3];
    const int size = read(fd, value, sizeof(value));
    close(fd);
    return size == 2 && value[1] == '\n' && value[0] >= '0' && value[0] < '0' + count ? value[0] - '0' : -1;
}

static void load_preferences(void)
{
    if (preferences_loaded) return;
    preferences_loaded = 1;
    stored_color = load_choice(color_path, HOME_COLOR_COUNT);
    if (stored_color >= 0) selected_color = stored_color;
    selected_city = load_choice(WEATHER_CITY_PREF, WEATHER_CITY_COUNT);
    stored_breathing_light = load_choice(breathing_light_path, 2);
    if (stored_breathing_light >= 0) breathing_light_restore_attempts = 4;
}

static int save_choice(const char *path, const char *temp_path, int index)
{
    /* O_WRONLY | O_CREAT | O_TRUNC for the target Linux firmware. */
    const int fd = open(temp_path, 01101, 0600);
    if (fd < 0) return 0;
    const char value[] = {'0' + index, '\n'};
    const int size = write(fd, value, sizeof(value));
    const int closed = close(fd);
    if (size == sizeof(value) && closed == 0 && rename(temp_path, path) == 0) return 1;
    unlink(temp_path);
    return 0;
}

static int (*native_breathing_light_setter(void))(int)
{
    int (*set_enabled)(int) = dlsym(NEXT, "led_shut_down");
    if (set_enabled) return set_enabled;
    static void *library;
    /* The native LED API may not be loaded until the original Settings scene opens. */
    if (!library) library = dlopen("libmqtt_custom_api.so", 1);
    return library ? dlsym(library, "led_shut_down") : 0;
}

NATIVE_EXPORT int led_shut_down(int enabled)
{
    int (*set_enabled)(int) = native_breathing_light_setter();
    if (!set_enabled) return -1;
    const int result = set_enabled(enabled);
    if (result >= 0 && (enabled == 0 || enabled == 1)) {
        breathing_light_restore_attempts = 0;
        if (enabled != stored_breathing_light &&
            save_choice(breathing_light_path, breathing_light_temp_path, enabled))
            stored_breathing_light = enabled;
    }
    return result;
}

static void restore_breathing_light(void)
{
    if (breathing_light_restore_attempts == 0) return;
    --breathing_light_restore_attempts;
    int (*set_enabled)(int) = native_breathing_light_setter();
    if (set_enabled && set_enabled(stored_breathing_light) >= 0)
        breathing_light_restore_attempts = 0;
}

static void repaint_home(void)
{
    struct native_bitmap *bitmap = clock_bitmap();
    if (!bitmap) return;
    clock_draw_home(bitmap->pixels, &last_time, current_weather, &last_status, selected_color, picker, selected_city);
    void (*refresh)(void) = dlsym(NEXT, "gui_screen_update");
    if (slide_view_paint(home) && refresh) refresh();
}

static int read_device_value(const char *path, char *buffer, int capacity)
{
    buffer[0] = '\0';
    const int fd = open(path, 0);
    if (fd < 0) return 0;
    int size = read(fd, buffer, capacity - 1);
    close(fd);
    if (size < 1) return 0;
    while (size > 0 && (buffer[size - 1] == '\n' || buffer[size - 1] == '\r')) --size;
    buffer[size] = '\0';
    return size;
}

static int read_battery(void)
{
    char buffer[8];
    const int size = read_device_value("/sys/class/power_supply/battery/capacity", buffer, sizeof(buffer));
    if (size < 1 || size > 3) return -1;
    int value = 0;
    for (int i = 0; i < size; ++i) {
        if (buffer[i] < '0' || buffer[i] > '9') return -1;
        value = value * 10 + buffer[i] - '0';
    }
    return value <= 100 ? value : -1;
}

static int device_value_is(const char *path, const char *wanted)
{
    char value[24];
    return read_device_value(path, value, sizeof(value)) && strcmp(value, wanted) == 0;
}

static enum home_power read_power(void)
{
    if (!device_value_is("/sys/class/power_supply/atc260x-usb/online", "1") &&
        !device_value_is("/sys/class/power_supply/atc260x-wall/online", "1")) return HOME_ON_BATTERY;
    return device_value_is("/sys/class/power_supply/battery/status", "Charging") ?
           HOME_CHARGING : HOME_EXTERNAL_POWER;
}

static enum home_wifi read_wifi(void)
{
    char value[24];
    if (read_device_value("/sys/class/net/wlan0/carrier", value, sizeof(value)) == 1) {
        if (value[0] == '1') return HOME_WIFI_CONNECTED;
        if (value[0] == '0') return HOME_WIFI_DISCONNECTED;
    }
    if (!read_device_value("/sys/class/net/wlan0/operstate", value, sizeof(value)) ||
        strcmp(value, "unknown") == 0) return HOME_WIFI_UNKNOWN;
    return strcmp(value, "up") == 0 ? HOME_WIFI_CONNECTED : HOME_WIFI_DISCONNECTED;
}

static int home_button(const struct native_touch *event)
{
    if (event->x >= HOME_WEATHER_LEFT && event->x < HOME_WEATHER_RIGHT &&
        event->y >= HOME_WEATHER_TOP && event->y < HOME_WEATHER_BOTTOM) return HOME_TOGGLE_CITIES;

    if (picker == HOME_PICKER_CITIES) {
        if (event->x >= HOME_CITY_CLOSE_LEFT && event->x < HOME_TIME_RIGHT &&
            event->y >= HOME_CITY_CLOSE_TOP && event->y < HOME_CITY_CLOSE_BOTTOM) return HOME_TOGGLE_CITIES;
        for (int i = 0; i < WEATHER_CITY_COUNT; ++i) {
            const int left = HOME_CITY_LEFT + i % HOME_CITY_COLUMNS * HOME_CITY_STEP_X;
            const int top = HOME_CITY_TOP + i / HOME_CITY_COLUMNS * HOME_CITY_STEP_Y;
            if (event->x >= left && event->x < left + HOME_CITY_WIDTH &&
                event->y >= top && event->y < top + HOME_CITY_HEIGHT) return HOME_FIRST_CITY + i;
        }
    } else if (event->x >= HOME_TIME_LEFT && event->x < HOME_TIME_RIGHT &&
        event->y >= HOME_TIME_TOP && event->y < HOME_TIME_BOTTOM) return HOME_TOGGLE_COLORS;

    if (picker == HOME_PICKER_COLORS && event->y >= HOME_COLOR_TOP - 3 && event->y < HOME_COLOR_BOTTOM + 3) {
        for (int i = 0; i < HOME_COLOR_COUNT; ++i) {
            const int left = HOME_COLOR_FIRST + i * HOME_COLOR_STEP;
            if (event->x >= left && event->x < left + HOME_COLOR_WIDTH) return HOME_FIRST_SWATCH + i;
        }
    }
    if (event->y < HOME_BUTTON_TOP || event->y >= HOME_BUTTON_BOTTOM) return 0;
    if (event->x >= HOME_FILES_LEFT && event->x < HOME_FILES_LEFT + HOME_BUTTON_WIDTH) return HOME_FILES;
    if (event->x >= HOME_SETTINGS_LEFT && event->x < HOME_SETTINGS_LEFT + HOME_BUTTON_WIDTH) return HOME_SETTINGS;
    return 0;
}

NATIVE_EXPORT int slide_view_proc_gui(struct native_slide *view, const struct native_touch *event)
{
    int (*process)(struct native_slide *, const struct native_touch *) = dlsym(NEXT, "slide_view_proc_gui");
    if (!view || view != home || !event || event->type != 1)
        return process ? process(view, event) : 0;

    const int button = home_button(event);
    if (event->action == 0) {
        pressed_button = button;
    } else if (event->action == 2 && pressed_button != button) {
        pressed_button = 0;
    } else if (event->action == 1) {
        const int selected = button == pressed_button ? button : 0;
        pressed_button = 0;
        if (selected == HOME_TOGGLE_COLORS || selected == HOME_TOGGLE_CITIES) {
            const enum home_picker next = selected == HOME_TOGGLE_COLORS ? HOME_PICKER_COLORS : HOME_PICKER_CITIES;
            picker = picker == next ? HOME_PICKER_CLOSED : next;
            repaint_home();
        } else if (selected >= HOME_FIRST_CITY) {
            const int city = selected - HOME_FIRST_CITY;
            if (city == selected_city || save_choice(WEATHER_CITY_PREF, WEATHER_CITY_PREF ".tmp", city)) {
                selected_city = city;
                picker = HOME_PICKER_CLOSED;
                repaint_home();
            }
        } else if (selected >= HOME_FIRST_SWATCH) {
            selected_color = selected - HOME_FIRST_SWATCH;
            if (selected_color != stored_color && save_choice(color_path, color_temp_path, selected_color))
                stored_color = selected_color;
            picker = HOME_PICKER_CLOSED;
            repaint_home();
        } else if (selected && activate_home_app) {
            requested_button = selected;
            activate_home_app(view, 2, home_app_context);
            requested_button = 0;
        }
    }
    return 1;
}

NATIVE_EXPORT int gui_canvas_get_top(const struct native_touch *event)
{
    int (*get_top)(const struct native_touch *) = dlsym(NEXT, "gui_canvas_get_top");
    const int top = get_top ? get_top(event) : -1;
    if (!home || !home_app_context || !event || event->type != 1 ||
        (uintptr_t)__builtin_return_address(0) != HOME_TOUCH_TARGET_RETURN) return top;

    const uint8_t *scene = home_app_context;
    const uint8_t *volume = *(const uint8_t *const *)(scene + 0x118);
    const int *dialog = *(const int *const *)(scene + 0x11c);
    /* The foreground clock owns touch input when the native overlays are absent. */
    if ((volume && top == *(const int *)(volume + 0x10)) || (dialog && top == *dialog)) return top;
    return home->canvas;
}

NATIVE_EXPORT int slide_view_get_current(struct native_slide *view)
{
    if (view && view == home && requested_button &&
        (uintptr_t)__builtin_return_address(0) == HOME_CLICK_INDEX_RETURN) return requested_button;
    int (*current)(struct native_slide *) = dlsym(NEXT, "slide_view_get_current");
    return current ? current(view) : -1;
}

NATIVE_EXPORT void *headbar_create(void *options, void *callback)
{
    void *(*create)(void *, void *) = dlsym(NEXT, "headbar_create");
    uint8_t *bar = create ? create(options, callback) : 0;
    if (bar && home && (uintptr_t)__builtin_return_address(0) == HOME_HEADBAR_RETURN) {
        void (*hide)(int) = dlsym(NEXT, "gui_canvas_hide");
        if (hide) hide(*(int *)(bar + 0x10));
    }
    return bar;
}
#endif

static struct native_bitmap *clock_bitmap(void)
{
    if (!home || !home->state) return 0;
#ifdef DESK_SINGLE_HOME
    struct native_bitmap *bitmap = home_picture;
#else
    struct native_bitmap **items = *(struct native_bitmap ***)
        (home->state + SLIDE_BITMAP_ARRAY_OFFSET);
    struct native_bitmap *bitmap = items ? items[0] : 0;
#endif
    if (!bitmap || bitmap->width != CLOCK_WIDTH || bitmap->height != CLOCK_HEIGHT ||
        bitmap->bytes_per_pixel != CLOCK_BYTES_PER_PIXEL || !bitmap->pixels) return 0;

    const uint8_t *p = bitmap->pixels;
    return p[0] == 0xe1 && p[1] == 0x5c && p[2] == 0 ? bitmap : 0;
}

static int update_weather(const struct native_time *rtc)
{
    if (rtc->second < 0 || rtc->second > 59) return 0;
    const int poll = (rtc->hour * 60 + rtc->minute) * 12 + rtc->second / 5;
    if (poll == last_weather_poll) return 0;
    last_weather_poll = poll;

    int fd = open("/tmp/desk-home-weather", 0);
    if (fd < 0) return 0;
    char next[sizeof(current_weather)];
    const int size = read(fd, next, sizeof(next));
    close(fd);
    if (size <= 1 || size >= (int)sizeof(next) || next[size - 1] != '\n') return 0;
    next[size - 1] = '\0';
    if (strcmp(current_weather, next) == 0) return 0;
    strcpy(current_weather, next);
    return 1;
}

static int update_clock(const struct native_time *rtc, const struct native_date *date)
{
    struct native_bitmap *bitmap = clock_bitmap();
    if (!bitmap) return 0;

    const struct clock_time now = {date->year, date->month, date->day, rtc->hour, rtc->minute};
    if (!clock_time_valid(&now)) return 0;
    int changed = 0;
#ifdef DESK_SINGLE_HOME
    const int previous_poll = last_weather_poll;
#endif
    changed = update_weather(rtc);
#ifdef DESK_SINGLE_HOME
    if (previous_poll != last_weather_poll) {
        restore_breathing_light();
        const struct home_status status = {read_battery(), read_power(), read_wifi()};
        changed |= status.battery != last_status.battery || status.power != last_status.power ||
                   status.wifi != last_status.wifi;
        last_status = status;
    }
#endif
    if (!changed && last_pixels == bitmap->pixels && now.year == last_time.year &&
        now.month == last_time.month && now.day == last_time.day &&
        now.hour == last_time.hour && now.minute == last_time.minute) return 0;

#ifdef DESK_SINGLE_HOME
    clock_draw_home(bitmap->pixels, &now, current_weather, &last_status, selected_color, picker, selected_city);
#else
    clock_draw(bitmap->pixels, &now, current_weather);
#endif
    last_time = now;
    last_pixels = bitmap->pixels;
    return 1;
}

NATIVE_EXPORT struct native_slide *slide_view_create(void *options)
{
    struct native_slide *(*create)(void *) = dlsym(NEXT, "slide_view_create");
    if (!create) return 0;
    if ((uintptr_t)__builtin_return_address(0) != HOME_CREATE_RETURN) return create(options);
#ifdef DESK_SINGLE_HOME
    if (!options) return 0;
    const struct native_slide_options *old = options;
    struct native_bitmap *(*make_bitmap)(void *) = dlsym(NEXT, "gui_create_bitmap");
    void (*delete_bitmap)(struct native_bitmap *) = dlsym(NEXT, "gui_delete_bitmap");
    if (!make_bitmap || !delete_bitmap || !old->pictures) return 0;
    void **pictures = old->pictures;
    struct native_bitmap *picture = make_bitmap(pictures[0]);
    if (!picture) return 0;
    /* The native slider limits its own images to half the canvas width. */
    void *placeholder[] = {pictures[1]};
    struct native_slide_options frame = {0, 0, CLOCK_WIDTH - 1, CLOCK_HEIGHT - 1,
        placeholder, old->labels, 1, old->flags, old->activate, old->context};
    activate_home_app = old->activate;
    home_app_context = old->context;
    pressed_button = 0;
    requested_button = 0;
    picker = HOME_PICKER_CLOSED;
    load_preferences();
    set_brightness_range();
    struct native_slide *view = create(&frame);
    if (!view) {
        delete_bitmap(picture);
        return 0;
    }
    home_picture = picture;
#else
    struct native_slide *view = create(options);
#endif
    if (!view) return 0;

    home = view;
    home_painted = 0;
    last_pixels = 0;
    struct native_time time;
    struct native_date date;
    int (*get_time)(struct native_time *, struct native_date *) = dlsym(NEXT, "systime_get_rtc_time");
    if (get_time && get_time(&time, &date) == 0) update_clock(&time, &date);
    return view;
}

NATIVE_EXPORT int slide_view_paint(struct native_slide *view)
{
#ifdef DESK_SINGLE_HOME
    if (view && view == home && clock_bitmap()) {
        int (*get_dc)(int) = dlsym(NEXT, "gui_dc_get");
        void (*draw)(int, struct native_bitmap *, int, int) = dlsym(NEXT, "gui_dc_draw_bitmap");
        if (get_dc && draw) {
            const int dc = get_dc(view->canvas);
            if (dc >= 0) {
                draw(dc, home_picture, 0, 0);
                home_painted = 1;
                return 1;
            }
        }
    }
#endif
    int (*paint)(struct native_slide *) = dlsym(NEXT, "slide_view_paint");
    int result = paint ? paint(view) : 0;
    if (view && view == home && result) home_painted = 1;
    return result;
}

NATIVE_EXPORT int slide_view_set_current(struct native_slide *view, int index)
{
    int (*select_page)(struct native_slide *, int) = dlsym(NEXT, "slide_view_set_current");
    if (view && view == home &&
#ifndef DESK_SINGLE_HOME
        return_to_clock &&
#endif
        (uintptr_t)__builtin_return_address(0) == HOME_SELECT_RETURN) {
        return_to_clock = 0;
        index = 0;
    }
    return select_page ? select_page(view, index) : -1;
}

NATIVE_EXPORT int applib_run_module(const char *command)
{
    int (*run_module)(const char *) = dlsym(NEXT, "applib_run_module");
    if (!run_module) return 0;

    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const char *requested_app = 0;
    char queued_app[1024];
    if (caller == LAUNCH_MODULE_RETURN) {
        requested_app = command;
    } else if (!command && caller == LAUNCH_QUEUED_MODULE_RETURN) {
        /* The native manager queues voice wakeups before launching with a null command. */
        int (*get_config)(const char *, void *, unsigned) = dlsym(NEXT, "get_config");
        if (get_config) {
            queued_app[0] = '\0';
            get_config("APPLIB_NEXT_APP", queued_app, sizeof(queued_app));
            requested_app = queued_app;
        }
    }
    const int dialogue = requested_app && requested_app[0] == 'w' && requested_app[1] == 'i' &&
        requested_app[2] == 'k' && requested_app[3] == 'i' &&
        (requested_app[4] == ' ' || requested_app[4] == '\0');
    const int result = run_module(command);
    if (dialogue && result) return_to_clock = 1;
    return result;
}

NATIVE_EXPORT int slide_view_delete(struct native_slide *view)
{
    int (*destroy)(struct native_slide *) = dlsym(NEXT, "slide_view_delete");
    if (view && view == home) {
#ifdef DESK_SINGLE_HOME
        void (*delete_bitmap)(struct native_bitmap *) = dlsym(NEXT, "gui_delete_bitmap");
        if (home_picture && delete_bitmap) delete_bitmap(home_picture);
        home_picture = 0;
#endif
        home = 0;
        home_painted = 0;
        last_pixels = 0;
    }
    return destroy ? destroy(view) : 0;
}

NATIVE_EXPORT int systime_get_rtc_time(struct native_time *time, struct native_date *date)
{
    int (*get_time)(struct native_time *, struct native_date *) = dlsym(NEXT, "systime_get_rtc_time");
    if (!get_time) return -1;

    const int result = get_time(time, date);
    if (result || !time || !date || !home) return result;

    const uintptr_t headbar_paint = (uintptr_t)dlsym(NEXT, "headbar_paint");
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (!headbar_paint || caller != headbar_paint - HEADBAR_PAINT_OFFSET + HEADBAR_RTC_RETURN_OFFSET)
        return result;

    if (!update_clock(time, date) || !home_painted) return result;

    int (*current)(struct native_slide *) = dlsym(NEXT, "slide_view_get_current");
    int (*backlight_enabled)(void) = dlsym(NEXT, "systime_is_backlight_enabled");
#ifdef DESK_SINGLE_HOME
    int (*paint)(struct native_slide *) = slide_view_paint;
#else
    int (*paint)(struct native_slide *) = dlsym(NEXT, "slide_view_paint");
#endif
    void (*screen_update)(void) = dlsym(NEXT, "gui_screen_update");
    if (current && backlight_enabled && paint && screen_update && backlight_enabled()) {
        const int page = current(home);
        if (page == 0 || page == 1) {
            paint(home);
            screen_update();
        }
    }
    return result;
}
