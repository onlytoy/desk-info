#include "clock_face.h"
#include "clock_glyphs.h"

enum {
#ifdef DESK_SINGLE_HOME
    WEATHER_COLOR = 0xd75b,
    HOME_BG = 0x0881,
    HOME_SECONDARY = 0xb638,
    HOME_CITY_BUTTON = 0x1124,
    HOME_STATUS_MUTED = 0x634c,
    HOME_STATUS_WIFI = 0x8efb,
    HOME_STATUS_CHARGING = 0x9710,
    HOME_STATUS_LOW = 0xfeac
#else
    TIME_COLOR = 0xd7fd,
    WEATHER_COLOR = 0xffdf
#endif
};

#ifdef DESK_SINGLE_HOME
static const unsigned home_colors[HOME_COLOR_COUNT] = {
    0xbf37, 0x7fac, 0xffde, 0x7e9f, 0xfeac, 0xfcf6, 0xc5bf
};
#endif

int clock_time_valid(const struct clock_time *time)
{
    return time && time->year >= 2000 && time->year <= 9999 &&
           time->month >= 1 && time->month <= 12 && time->day >= 1 &&
           time->day <= 31 && time->hour >= 0 && time->hour <= 23 &&
           time->minute >= 0 && time->minute <= 59;
}

static uint8_t *pixel_at(uint8_t *pixels, int x, int y)
{
    return pixels + (y * CLOCK_WIDTH + x) * CLOCK_BYTES_PER_PIXEL;
}

static void store_pixel(uint8_t *pixel, unsigned color, unsigned opacity)
{
    pixel[0] = (uint8_t)color;
    pixel[1] = (uint8_t)(color >> 8);
    pixel[2] = (uint8_t)opacity;
}

#ifndef DESK_SINGLE_HOME
static void clear_bitmap(uint8_t *pixels)
{
    for (unsigned i = 0; i < CLOCK_WIDTH * CLOCK_HEIGHT * CLOCK_BYTES_PER_PIXEL; ++i)
        pixels[i] = 0;
    /* The transparent first pixel identifies the clock resource to the launcher adapter. */
    store_pixel(pixels, 0x5ce1, 0);
}
#endif

static void draw_glyph(uint8_t *pixels, int x, int y, const struct glyph *glyph, unsigned color)
{
    unsigned column = 0;
    unsigned row = 0;
    for (unsigned i = 0; i < glyph->runs_length; ++i) {
        const unsigned run = glyph->runs[i];
        const unsigned count = (run >> 4) + 1;
        const unsigned alpha = (run & 15) * 17;
        for (unsigned j = 0; j < count; ++j) {
            if (alpha) {
                uint8_t *pixel = pixel_at(pixels, x + (int)column, y + (int)row);
#ifdef DESK_SINGLE_HOME
                const unsigned rest = 255 - alpha;
                const unsigned bg = pixel[0] | (unsigned)pixel[1] << 8;
                const unsigned red = ((color >> 11) * alpha + (bg >> 11) * rest + 127) / 255;
                const unsigned green = (((color >> 5) & 63) * alpha + ((bg >> 5) & 63) * rest + 127) / 255;
                const unsigned blue = ((color & 31) * alpha + (bg & 31) * rest + 127) / 255;
                store_pixel(pixel, (red << 11) | (green << 5) | blue, 255);
#else
                store_pixel(pixel, color, alpha);
#endif
            }
            if (++column == glyph->width) {
                column = 0;
                ++row;
            }
        }
    }
}

static int draw_row_at(uint8_t *pixels, const struct glyph *font, const uint8_t *keys,
                       unsigned length, int left, int right, int y, int gap, unsigned color)
{
    if (!length) return 0;
    int width = (int)(length - 1) * gap;
    for (unsigned i = 0; i < length; ++i) width += font[keys[i]].width;
    if (width > right - left) return 0;
    int x = left + (right - left - width) / 2;
    for (unsigned i = 0; i < length; ++i) {
        const struct glyph *glyph = &font[keys[i]];
        draw_glyph(pixels, x, y, glyph, color);
        x += glyph->width + gap;
    }
    return 1;
}

static int draw_row(uint8_t *pixels, const struct glyph *font, const uint8_t *keys,
                    unsigned length, int y, int gap, unsigned color)
{
    return draw_row_at(pixels, font, keys, length, 0, CLOCK_WIDTH, y, gap, color);
}

static unsigned weather_glyphs(const char *text, uint8_t *keys, unsigned capacity)
{
    const uint8_t *p = (const uint8_t *)text;
    unsigned count = 0;
    while (p && *p && count < capacity) {
        uint32_t code = *p++;
        unsigned continuation = 0;
        if (code >= 0xe0 && code <= 0xef) {
            code &= 15;
            continuation = 2;
        } else if (code >= 0xc2 && code <= 0xdf) {
            code &= 31;
            continuation = 1;
        } else if (code >= 0x80) {
            return 0;
        }
        for (unsigned i = 0; i < continuation; ++i) {
            if ((*p & 0xc0) != 0x80) return 0;
            code = (code << 6) | (*p++ & 63);
        }
        unsigned index = 0;
        while (index < sizeof(weather_symbols) / sizeof(weather_symbols[0]) &&
               weather_symbols[index] != code) ++index;
        if (index == sizeof(weather_symbols) / sizeof(weather_symbols[0])) return 0;
        keys[count++] = (uint8_t)index;
    }
    return p && !*p ? count : 0;
}

#ifdef DESK_SINGLE_HOME
static void fill_region(uint8_t *pixels, int left, int top, int right, int bottom, unsigned color)
{
    for (int y = top; y < bottom; ++y)
        for (int x = left; x < right; ++x) store_pixel(pixel_at(pixels, x, y), color, 255);
}

static void draw_text(uint8_t *pixels, const struct glyph *font, const char *text,
                      int left, int right, int y, unsigned color)
{
    uint8_t keys[28];
    const unsigned count = weather_glyphs(text, keys, sizeof(keys));
    if (left == right) {
        for (unsigned i = 0; i < count; ++i) right += font[keys[i]].width;
    }
    draw_row_at(pixels, font, keys, count, left, right, y, 0, color);
}

static char *append(char *out, const char *text)
{
    while (*text) *out++ = *text++;
    *out = '\0';
    return out;
}

static void draw_wifi(uint8_t *pixels, enum home_wifi wifi)
{
    const unsigned color = wifi == HOME_WIFI_CONNECTED ? HOME_STATUS_WIFI : HOME_STATUS_MUTED;
    for (int y = -17; y <= 2; ++y) {
        for (int x = -16; x <= 16; ++x) {
            const int distance = x * x + y * y;
            const int arc = y < 0 && x * x <= y * y &&
                ((distance >= 49 && distance <= 81) || (distance >= 121 && distance <= 169) ||
                 (distance >= 225 && distance <= 289));
            const int slash = wifi == HOME_WIFI_DISCONNECTED && y >= -15 && y <= 1 &&
                x - y >= 6 && x - y <= 12;
            if (slash) {
                const unsigned ink = x - y >= 8 && x - y <= 10 ? HOME_SECONDARY : HOME_BG;
                store_pixel(pixel_at(pixels, 611 + x, 65 + y), ink, 255);
            } else if (arc || distance <= 5) {
                store_pixel(pixel_at(pixels, 611 + x, 65 + y), color, 255);
            }
        }
    }
}

static void draw_power(uint8_t *pixels, enum home_power power)
{
    if (power == HOME_CHARGING) {
        static const uint16_t lightning[] = {
            0x070, 0x0f0, 0x1e0, 0x1e0, 0x3c0, 0x7c0, 0x7fe, 0xffe, 0x07c,
            0x0f8, 0x0f0, 0x1e0, 0x1c0, 0x180, 0x100
        };
        for (unsigned row = 0; row < sizeof(lightning) / sizeof(lightning[0]); ++row)
            for (int x = 0; x < 12; ++x)
                if (lightning[row] & (1u << (11 - x)))
                    store_pixel(pixel_at(pixels, 638 + x, 49 + row), HOME_STATUS_CHARGING, 255);
    } else if (power == HOME_EXTERNAL_POWER) {
        fill_region(pixels, 640, 49, 642, 54, HOME_SECONDARY);
        fill_region(pixels, 646, 49, 648, 54, HOME_SECONDARY);
        fill_region(pixels, 638, 54, 650, 56, HOME_SECONDARY);
        fill_region(pixels, 640, 56, 648, 61, HOME_SECONDARY);
        fill_region(pixels, 643, 61, 645, 65, HOME_SECONDARY);
    }
}

static void draw_home_status(uint8_t *pixels, const struct home_status *status)
{
    fill_region(pixels, 590, 40, 765, 75, HOME_BG);
    draw_wifi(pixels, status->wifi);
    draw_power(pixels, status->power);

    const int battery = status->battery;
    const int known = battery >= 0 && battery <= 100;
    unsigned color = known ? WEATHER_COLOR : HOME_STATUS_MUTED;
    if (status->power == HOME_CHARGING) color = HOME_STATUS_CHARGING;
    else if (known && battery <= 15) color = HOME_STATUS_LOW;
    fill_region(pixels, 726, 49, 751, 65, color);
    fill_region(pixels, 728, 51, 749, 63, HOME_BG);
    fill_region(pixels, 751, 53, 755, 61, color);

    if (known) {
        char percent[5], *p = percent;
        if (battery == 100) *p++ = '1';
        if (battery >= 10) *p++ = '0' + battery / 10 % 10;
        *p++ = '0' + battery % 10;
        *p++ = '%';
        *p = '\0';
        draw_text(pixels, clock_status, percent, 652, 723, 45, WEATHER_COLOR);
        fill_region(pixels, 730, 53, 730 + (17 * battery + 99) / 100, 61, color);
    }
}

static void draw_color_picker(uint8_t *pixels, int selected)
{
    draw_text(pixels, clock_date, "时钟颜色", 0, CLOCK_WIDTH, 302, WEATHER_COLOR);
    for (int i = 0; i < HOME_COLOR_COUNT; ++i) {
        const int left = HOME_COLOR_FIRST + i * HOME_COLOR_STEP;
        const int right = left + HOME_COLOR_WIDTH;
        if (i == selected) {
            fill_region(pixels, left, HOME_COLOR_TOP, right, HOME_COLOR_BOTTOM, WEATHER_COLOR);
            fill_region(pixels, left + 2, HOME_COLOR_TOP + 2, right - 2, HOME_COLOR_BOTTOM - 2, HOME_BG);
        }
        fill_region(pixels, left + 5, HOME_COLOR_TOP + 5, right - 5, HOME_COLOR_BOTTOM - 5, home_colors[i]);
    }
}

static int weather_is_for_city(const char *weather, const char *city)
{
    if (!weather) return 0;
    while (*city && *weather == *city) {
        ++weather;
        ++city;
    }
    return *city == '\0' && *weather == ' ';
}

static void draw_city_picker(uint8_t *pixels, int selected, const char *weather)
{
    draw_text(pixels, clock_date, "选择城市", 0, CLOCK_WIDTH, 113, WEATHER_COLOR);
    draw_text(pixels, clock_status, "返回", HOME_CITY_CLOSE_LEFT, HOME_TIME_RIGHT, 118, HOME_SECONDARY);
    for (int i = 0; i < WEATHER_CITY_COUNT; ++i) {
        const int left = HOME_CITY_LEFT + i % HOME_CITY_COLUMNS * HOME_CITY_STEP_X;
        const int top = HOME_CITY_TOP + i / HOME_CITY_COLUMNS * HOME_CITY_STEP_Y;
        const int right = left + HOME_CITY_WIDTH, bottom = top + HOME_CITY_HEIGHT;
        const char *name = weather_cities[i].name;
        if (i == selected || (selected < 0 && weather_is_for_city(weather, name)))
            fill_region(pixels, left, top, right, bottom, HOME_SECONDARY);
        fill_region(pixels, left + 2, top + 2, right - 2, bottom - 2, HOME_CITY_BUTTON);
        draw_text(pixels, clock_date, name, left, right, top + 8, WEATHER_COLOR);
    }
}

void clock_draw_home(uint8_t *pixels, const struct clock_time *time, const char *weather,
                     const struct home_status *status, int color_index, enum home_picker picker, int city_index)
{
    const unsigned time_color = home_colors[color_index];
    fill_region(pixels, HOME_WEATHER_LEFT, HOME_WEATHER_TOP, HOME_WEATHER_RIGHT, HOME_WEATHER_BOTTOM, HOME_BG);
    fill_region(pixels, HOME_TIME_LEFT, HOME_TIME_TOP, HOME_TIME_RIGHT, HOME_TIME_BOTTOM, HOME_BG);
    fill_region(pixels, 150, 302, 650, HOME_COLOR_BOTTOM, HOME_BG);
    draw_home_status(pixels, status);
    if (clock_time_valid(time)) {
        const uint8_t digits[] = {time->hour / 10, time->hour % 10, GLYPH_COLON,
                                  time->minute / 10, time->minute % 10};
        if (picker != HOME_PICKER_CITIES)
            draw_row(pixels, clock_large, digits, sizeof(digits), HOME_TIME_TOP, 1, time_color);
        char date[32], *out = date;
        static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
        static const char *const days[] = {"日", "一", "二", "三", "四", "五", "六"};
        const int year = time->year - (time->month < 3);
        const int day = (year + year / 4 - year / 100 + year / 400 + offsets[time->month - 1] + time->day) % 7;
        if (time->month >= 10) *out++ = '0' + time->month / 10;
        *out++ = '0' + time->month % 10;
        out = append(out, "月");
        if (time->day >= 10) *out++ = '0' + time->day / 10;
        *out++ = '0' + time->day % 10;
        append(append(out, "日 · 星期"), days[day]);
        if (picker != HOME_PICKER_COLORS) draw_text(pixels, clock_date, date, 0, CLOCK_WIDTH, 305, HOME_SECONDARY);
    } else if (picker != HOME_PICKER_CITIES) {
        const uint8_t empty[] = {GLYPH_DASH, GLYPH_DASH, GLYPH_COLON, GLYPH_DASH, GLYPH_DASH};
        draw_row(pixels, clock_large, empty, sizeof(empty), HOME_TIME_TOP, 1, time_color);
    }
    if (picker == HOME_PICKER_COLORS) draw_color_picker(pixels, color_index);
    if (picker == HOME_PICKER_CITIES) draw_city_picker(pixels, city_index, weather);

    const char *city_name = city_index >= 0 ? weather_cities[city_index].name : 0;
    if (city_name && !weather_is_for_city(weather, city_name)) weather = 0;
    char city[32], temp[12];
    unsigned n = 0, length = 0;
    while (weather && weather[n] && weather[n] != ' ' && n + 1 < sizeof(city)) {
        city[n] = weather[n];
        ++n;
    }
    if (weather && weather[n] == ' ') {
        const char *p = weather + n + 1;
        while (*p && *p != ' ' && length + 1 < sizeof(temp)) temp[length++] = *p++;
        unsigned tail = 0;
        while (*p && n + tail + 1 < sizeof(city)) city[n + tail++] = *p++;
        city[n + tail] = '\0';
        temp[length] = '\0';
        draw_text(pixels, clock_weather, temp, 44, 44, 27, WEATHER_COLOR);
        draw_text(pixels, clock_status, city, 44, 44, 74, HOME_SECONDARY);
    } else if (city_name) {
        append(append(city, city_name), " · 更新中");
        draw_text(pixels, clock_status, city, 44, 44, 74, HOME_SECONDARY);
    } else {
        draw_text(pixels, clock_status, "深圳 · 天气暂无", 44, 44, 74, HOME_SECONDARY);
    }
}
#else
void clock_draw(uint8_t *pixels, const struct clock_time *time, const char *weather)
{
    clear_bitmap(pixels);
    if (!clock_time_valid(time)) {
        const uint8_t empty[] = {GLYPH_DASH, GLYPH_DASH, GLYPH_COLON, GLYPH_DASH, GLYPH_DASH};
        draw_row(pixels, clock_large, empty, sizeof(empty), 6, 2, TIME_COLOR);
        return;
    }

    const uint8_t digits[] = {time->hour / 10, time->hour % 10, GLYPH_COLON,
                              time->minute / 10, time->minute % 10};
    draw_row(pixels, clock_large, digits, sizeof(digits), 6, 2, TIME_COLOR);
    uint8_t weather_keys[16];
    unsigned length = weather_glyphs(weather, weather_keys, sizeof(weather_keys));
    if (!draw_row(pixels, clock_weather, weather_keys, length, 127, 1, WEATHER_COLOR)) {
        length = weather_glyphs("天气暂无", weather_keys, sizeof(weather_keys));
        draw_row(pixels, clock_weather, weather_keys, length, 127, 1, WEATHER_COLOR);
    }
}
#endif
