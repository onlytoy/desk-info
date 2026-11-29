#ifndef DESK_HOME_CLOCK_FACE_H
#define DESK_HOME_CLOCK_FACE_H

#include <stdint.h>

#ifdef DESK_SINGLE_HOME
#include "../../weather_cities.h"

enum home_picker { HOME_PICKER_CLOSED, HOME_PICKER_COLORS, HOME_PICKER_CITIES };
enum home_power { HOME_ON_BATTERY, HOME_CHARGING, HOME_EXTERNAL_POWER };
enum home_wifi { HOME_WIFI_UNKNOWN, HOME_WIFI_DISCONNECTED, HOME_WIFI_CONNECTED };
struct home_status {
    int battery;
    enum home_power power;
    enum home_wifi wifi;
};
enum {
    CLOCK_WIDTH = 800, CLOCK_HEIGHT = 480, CLOCK_BYTES_PER_PIXEL = 3,
    HOME_TIME_LEFT = 139, HOME_TIME_TOP = 110, HOME_TIME_RIGHT = 661, HOME_TIME_BOTTOM = 282,
    HOME_COLOR_FIRST = 158, HOME_COLOR_STEP = 72, HOME_COLOR_WIDTH = 52,
    HOME_COLOR_TOP = 340, HOME_COLOR_BOTTOM = 379, HOME_COLOR_COUNT = 7,
    HOME_WEATHER_LEFT = 30, HOME_WEATHER_TOP = 21, HOME_WEATHER_RIGHT = 308, HOME_WEATHER_BOTTOM = 105,
    HOME_CITY_COLUMNS = 4, HOME_CITY_LEFT = 152, HOME_CITY_TOP = 167,
    HOME_CITY_STEP_X = 126, HOME_CITY_STEP_Y = 61, HOME_CITY_WIDTH = 116, HOME_CITY_HEIGHT = 51,
    HOME_CITY_CLOSE_LEFT = 540, HOME_CITY_CLOSE_TOP = 111, HOME_CITY_CLOSE_BOTTOM = 157,
    HOME_BUTTON_TOP = 386, HOME_BUTTON_BOTTOM = 444, HOME_BUTTON_WIDTH = 180,
    HOME_FILES_LEFT = 213, HOME_SETTINGS_LEFT = 407
};
#else
enum { CLOCK_WIDTH = 378, CLOCK_HEIGHT = 252, CLOCK_BYTES_PER_PIXEL = 3 };
#endif

struct clock_time {
    int year, month, day, hour, minute;
};

int clock_time_valid(const struct clock_time *time);
void clock_draw(uint8_t *pixels, const struct clock_time *time, const char *weather);
#ifdef DESK_SINGLE_HOME
void clock_draw_home(uint8_t *pixels, const struct clock_time *time, const char *weather,
                     const struct home_status *status, int color_index, enum home_picker picker, int city_index);
#endif

#endif
