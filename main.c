/**
 * @file main.c
 * @brief desk-info — 横屏信息台（直接绘制 /dev/fb0 + 屏幕触控设置 + HTTP）
 *
 * 目标设备：智伴 GS705B（ACTIONS OWL / Linux 3.10 / uClibc）
 * 屏：/dev/fb0 = 480×1600 虚拟（2 帧 480×800），RGB565，物理横屏 800×480。
 * 触控：goodix-ts (/dev/input/event2)，EV_ABS 报坐标 + EV_KEY 报 HOME(102)/BACK(30)。
 *
 * 桌面只在助手空闲且背光开启时绘制。原厂界面继续负责唤醒、按键与息屏。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <linux/fb.h>
#include <linux/input.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

typedef unsigned short u16;

#define HTTP_PORT      9000
#define CFG_PATH       "/var/upgrade/desk.conf"
#define BL_BRIGHTNESS  "/sys/class/backlight/owl_backlight/brightness"
#define BL_POWER       "/sys/class/backlight/owl_backlight/bl_power"
#define TOUCH_DEV      "/dev/input/event2"
#define TOUCH_LOG      "/tmp/touch.log"

/* ==================== 帧缓冲 ==================== */
static u16 *g_fb = NULL;
static int FB_W, FB_H, FB_VH;
static int SCR_W, SCR_H;

static inline u16 rgb565(int r, int g, int b)
{
    return (u16)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | ((b & 0xf8) >> 3));
}

/* 旋转方向 0-3（可被 /tmp/desk_rotate 运行时覆盖，方便调试切换） */
static int g_rotate = 1;
static u16 *g_clock_frame;        /* 时钟和设置页先画到独立内存 */
static int g_cur_frame = 1;      /* 当前正在显示的帧(0/1) */

/* 读 fb 的 pan, 同步"当前显示帧" */
static void read_pan(void)
{
    FILE *f = fopen("/sys/class/graphics/fb0/pan", "r");
    if (!f) return;
    int px_ = 0, py = 0;
    if (fscanf(f, "%d,%d", &px_, &py) == 2) {
        g_cur_frame = (py / FB_H) & 1;
    }
    fclose(f);
}

/* 横屏逻辑坐标 -> 帧缓冲，4 种可用变换 */
static void s2f(int sx, int sy, int *fx, int *fy)
{
    switch (g_rotate & 3) {
    case 0: *fx = sy;            *fy = FB_H - 1 - sx; break;
    case 1: *fx = FB_W - 1 - sy; *fy = sx;            break;
    case 2: *fx = sy;            *fy = sx;            break;
    default:*fx = FB_W - 1 - sy; *fy = FB_H - 1 - sx; break;
    }
}

static inline u16 *frame_pixel(int sx, int sy)
{
    if (sx < 0 || sx >= SCR_W || sy < 0 || sy >= SCR_H) return NULL;
    int fx, fy;
    s2f(sx, sy, &fx, &fy);
    return g_clock_frame + (long)fy * FB_W + fx;
}

static inline void px(int sx, int sy, u16 color)
{
    u16 *pixel = frame_pixel(sx, sy);
    if (pixel)
        *pixel = color;
}

static void blend_pixel(int x, int y, u16 color, unsigned alpha)
{
    u16 *pixel = frame_pixel(x, y);
    if (!pixel || !alpha)
        return;
    if (alpha == 255) {
        *pixel = color;
        return;
    }

    unsigned bg = *pixel, inverse = 255 - alpha;
    unsigned r = ((bg >> 11) * inverse + (color >> 11) * alpha + 127) / 255;
    unsigned g = (((bg >> 5) & 63) * inverse + ((color >> 5) & 63) * alpha + 127) / 255;
    unsigned b = ((bg & 31) * inverse + (color & 31) * alpha + 127) / 255;
    *pixel = (u16)((r << 11) | (g << 5) | b);
}

static const unsigned char FONT[39][7] = {
    /* 0-9 */
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},{0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    /* : - */
    {0x00,0x06,0x06,0x00,0x06,0x06,0x00},{0x00,0x00,0x00,0x1F,0x00,0x00,0x00},
    /* A-Z */
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, /* A */
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, /* B */
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, /* C */
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, /* D */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, /* E */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* F */
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, /* G */
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* I */
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, /* J */
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, /* K */
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, /* L */
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* M */
    {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, /* N */
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* P */
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, /* Q */
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, /* R */
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, /* S */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, /* W */
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* Y */
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, /* Z */
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, /* + */
};

static int font_idx(char ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch == ':') return 10;
    if (ch == '-') return 11;
    if (ch >= 'A' && ch <= 'Z') return 12 + (ch - 'A');
    if (ch >= 'a' && ch <= 'z') return 12 + (ch - 'a');
    if (ch == '+') return 38;
    return 11;
}

static void draw_char(char ch, int sx, int sy, int scale, u16 color)
{
    int idx = font_idx(ch);
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 5; c++) {
            if (!(FONT[idx][r] & (0x10 >> c))) continue;
            for (int dy = 0; dy < scale; dy++)
                for (int dx = 0; dx < scale; dx++)
                    px(sx + c * scale + dx, sy + r * scale + dy, color);
        }
}

/* 只算文字宽度(不画) — 避免"量宽度"时把黑字画在屏上 */
static int text_width(const char *s, int scale)
{
    int w = 0;
    for (; *s; s++) w += (*s == ' ') ? 3 * scale : 6 * scale;
    return w;
}

static int draw_text(const char *s, int sx, int sy, int scale, u16 color)
{
    int x = sx;
    for (; *s; s++) {
        if (*s == ' ') { x += 3 * scale; continue; }
        draw_char(*s, x, sy, scale, color);
        x += 6 * scale;
    }
    return x - sx;
}

/* ==================== 中文字体(stb_truetype + gb2312.ttf) ==================== */
static unsigned char *g_font_data = NULL;
static stbtt_fontinfo g_font;
static float g_font_scale = 0;

static int font_load(const char *path, int px)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return -1; }
    g_font_data = (unsigned char *)malloc(sz);
    if (!g_font_data) { fclose(f); return -1; }
    if (fread(g_font_data, 1, sz, f) != (size_t)sz) { fclose(f); free(g_font_data); g_font_data = NULL; return -1; }
    fclose(f);
    if (!stbtt_InitFont(&g_font, g_font_data, stbtt_GetFontOffsetForIndex(g_font_data, 0)))
        return -1;
    g_font_scale = stbtt_ScaleForPixelHeight(&g_font, (float)px);
    return 0;
}

static unsigned int utf8_next(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    unsigned int cp;
    if (p[0] < 0x80) { cp = p[0]; *s += 1; }
    else if ((p[0] & 0xE0) == 0xC0) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); *s += 2; }
    else if ((p[0] & 0xF0) == 0xE0) { cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); *s += 3; }
    else if ((p[0] & 0xF8) == 0xF0) { cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); *s += 4; }
    else { cp = '?'; *s += 1; }
    return cp;
}

static void draw_glyph(unsigned cp, int x, int baseline, float scale, u16 color)
{
    int width, height, xoff, yoff;
    unsigned char *bitmap = stbtt_GetCodepointBitmap(&g_font, scale, scale, cp,
                                                    &width, &height, &xoff, &yoff);
    if (!bitmap)
        return;
    for (int y = 0; y < height; y++)
        for (int col = 0; col < width; col++)
            blend_pixel(x + xoff + col, baseline + yoff + y, color, bitmap[y * width + col]);
    stbtt_FreeBitmap(bitmap, NULL);
}

static int glyph_advance(unsigned cp, float scale)
{
    int advance;
    stbtt_GetCodepointHMetrics(&g_font, cp, &advance, NULL);
    return (int)(advance * scale + 0.5f);
}

static void draw_font_text(const char *s, int x, int y, int right, float scale, u16 color)
{
    if (scale <= 0)
        return;
    int ascent, descent, gap;
    stbtt_GetFontVMetrics(&g_font, &ascent, &descent, &gap);
    int baseline = y + (int)(ascent * scale);
    int cursor = x;
    while (*s) {
        unsigned cp = utf8_next(&s);
        if (cp == '\n') {
            cursor = x;
            baseline += (int)((ascent - descent + gap) * scale);
            continue;
        }
        int advance = glyph_advance(cp, scale);
        if (cursor + advance > right)
            break;
        draw_glyph(cp, cursor, baseline, scale, color);
        cursor += advance;
    }
}

static void draw_utf8(const char *s, int x, int y, u16 color)
{
    draw_font_text(s, x, y, SCR_W, g_font_scale, color);
}

static int font_text_width(const char *s, float scale)
{
    if (scale <= 0)
        return 0;
    int width = 0;
    while (*s)
        width += glyph_advance(utf8_next(&s), scale);
    return width;
}

static int utf8_width(const char *s)
{
    return font_text_width(s, g_font_scale);
}

static void draw_utf8_centered(const char *s, int y, u16 color)
{
    if (!g_font_data || g_font_scale <= 0 || !s || !s[0]) return;
    int maxw = SCR_W - 40;
    int w = utf8_width(s);
    if (w <= maxw) {
        int x = (SCR_W - w) / 2;
        if (x < 10) x = 10;
        draw_utf8(s, x, y, color);
        return;
    }
    /* 太长: 按字符数对半折行 */
    int total = 0;
    const char *p = s;
    while (*p) { utf8_next(&p); total++; }
    int half = total / 2;
    p = s;
    for (int i = 0; i < half && *p; i++) utf8_next(&p);
    char l1[300], l2[300];
    int n1 = (int)(p - s);
    if (n1 > (int)sizeof(l1) - 1) n1 = (int)sizeof(l1) - 1;
    memcpy(l1, s, n1); l1[n1] = '\0';
    strncpy(l2, p, sizeof(l2) - 1); l2[sizeof(l2) - 1] = '\0';
    int w1 = utf8_width(l1), w2 = utf8_width(l2);
    int x1 = (SCR_W - w1) / 2; if (x1 < 10) x1 = 10;
    int x2 = (SCR_W - w2) / 2; if (x2 < 10) x2 = 10;
    draw_utf8(l1, x1, y - 20, color);
    draw_utf8(l2, x2, y + 20, color);
}

static void fill_rect(int sx, int sy, int w, int h, u16 c)
{
    for (int y = sy; y < sy + h; y++)
        for (int x = sx; x < sx + w; x++)
            px(x, y, c);
}

/* ==================== 配置 ==================== */
typedef struct {
    int brightness;
    int hour24;
    int rotate;          /* 屏幕旋转 0-3 */
    int sleep_min;       /* 无操作多少分钟后息屏, 0=不息屏 */
    int volume;          /* 系统音量 0-40 (实际由 sair 原生 sound 库执行) */
    int alarm_on;        /* 闹钟开关 */
    int alarm_h, alarm_m;/* 闹钟时间 */
    char city[32];
    char lat[16];
    char lon[16];
    int refresh_min;
} desk_cfg_t;

static desk_cfg_t g_cfg;
static pthread_mutex_t g_cfg_lock = PTHREAD_MUTEX_INITIALIZER;
static const char default_weather_city[] = "深圳";
static const char default_weather_lat[] = "22.5431";
static const char default_weather_lon[] = "114.0579";

static void cfg_defaults(void)
{
    g_cfg.brightness = 200; g_cfg.hour24 = 1; g_cfg.rotate = 1; g_cfg.sleep_min = 0;
    g_cfg.volume = 20; g_cfg.alarm_on = 0; g_cfg.alarm_h = 7; g_cfg.alarm_m = 0;
    snprintf(g_cfg.city, sizeof(g_cfg.city), "%s", default_weather_city);
    snprintf(g_cfg.lat, sizeof(g_cfg.lat), "%s", default_weather_lat);
    snprintf(g_cfg.lon, sizeof(g_cfg.lon), "%s", default_weather_lon);
    g_cfg.refresh_min = 30;
}

static void sysfs_write_int(const char *path, int val)
{
    char b[32]; snprintf(b, sizeof(b), "%d", val);
    int fd = open(path, O_WRONLY);
    if (fd < 0) return;
    write(fd, b, strlen(b)); close(fd);
}

static void cfg_load(void)
{
    cfg_defaults();
    FILE *f = fopen(CFG_PATH, "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char *p = strchr(line, '\n'); if (p) *p = '\0';
        p = strchr(line, '\r'); if (p) *p = '\0';
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "brightness"))  g_cfg.brightness = atoi(v);
        else if (!strcmp(k, "hour24")) g_cfg.hour24 = atoi(v);
        else if (!strcmp(k, "city"))   snprintf(g_cfg.city, sizeof(g_cfg.city), "%s", v);
        else if (!strcmp(k, "lat"))    snprintf(g_cfg.lat, sizeof(g_cfg.lat), "%s", v);
        else if (!strcmp(k, "lon"))    snprintf(g_cfg.lon, sizeof(g_cfg.lon), "%s", v);
        else if (!strcmp(k, "refresh"))g_cfg.refresh_min = atoi(v);
        else if (!strcmp(k, "rotate")) g_cfg.rotate = atoi(v) & 3;
        else if (!strcmp(k, "sleep"))  g_cfg.sleep_min = atoi(v);
        else if (!strcmp(k, "volume")) g_cfg.volume = atoi(v);
        else if (!strcmp(k, "alarm_on")) g_cfg.alarm_on = atoi(v);
        else if (!strcmp(k, "alarm_h")) g_cfg.alarm_h = atoi(v);
        else if (!strcmp(k, "alarm_m")) g_cfg.alarm_m = atoi(v);
    }
    fclose(f);
    if (g_cfg.brightness < 10)  g_cfg.brightness = 10;
    if (g_cfg.brightness > 900) g_cfg.brightness = 900;
    if (g_cfg.refresh_min < 5)  g_cfg.refresh_min = 5;
    if (g_cfg.refresh_min > 1440) g_cfg.refresh_min = 1440;
    if (!g_cfg.city[0]) snprintf(g_cfg.city, sizeof(g_cfg.city), "%s", default_weather_city);
    if (!g_cfg.lat[0]) snprintf(g_cfg.lat, sizeof(g_cfg.lat), "%s", default_weather_lat);
    if (!g_cfg.lon[0]) snprintf(g_cfg.lon, sizeof(g_cfg.lon), "%s", default_weather_lon);
}

static void cfg_save(void)
{
    FILE *f = fopen(CFG_PATH, "w");
    if (!f) return;
    fprintf(f, "brightness=%d\n", g_cfg.brightness);
    fprintf(f, "hour24=%d\n", g_cfg.hour24);
    fprintf(f, "city=%s\n", g_cfg.city);
    fprintf(f, "lat=%s\n", g_cfg.lat);
    fprintf(f, "lon=%s\n", g_cfg.lon);
    fprintf(f, "refresh=%d\n", g_cfg.refresh_min);
    fprintf(f, "rotate=%d\n", g_cfg.rotate);
    fprintf(f, "sleep=%d\n", g_cfg.sleep_min);
    fprintf(f, "volume=%d\n", g_cfg.volume);
    fprintf(f, "alarm_on=%d\n", g_cfg.alarm_on);
    fprintf(f, "alarm_h=%d\n", g_cfg.alarm_h);
    fprintf(f, "alarm_m=%d\n", g_cfg.alarm_m);
    fclose(f);
}

/* ==================== 天气(明文 HTTP + Open-Meteo) ==================== */
typedef struct {
    char temperature[16];
    char summary[64];
} clock_weather_t;

static clock_weather_t g_weather;
static pthread_mutex_t g_weather_lock = PTHREAD_MUTEX_INITIALIZER;
static const char weather_host[] = "api.open-meteo.com";

#ifdef DESK_WEATHER_DOH
int desk_weather_doh(int fd, struct in_addr *address);
#endif

static int weather_connect(struct in_addr address, unsigned short port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr = address};
    const struct timeval tv = {5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) < 0) { close(fd); return -1; }
    return fd;
}

/* Use HTTP/1.0 so the service can return an unchunked body. */
static int http_get_weather(struct in_addr address, const char *path, char *out, int out_sz)
{
    int fd = weather_connect(address, 80);
    if (fd < 0) return -1;
    char req[512];
    int rl = snprintf(req, sizeof(req),
        "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: desk-info\r\nConnection: close\r\n\r\n",
        path, weather_host);
    if (rl < 0 || rl >= (int)sizeof(req)) { close(fd); return -1; }
    int sent = 0;
    while (sent < rl) {
        int count = send(fd, req + sent, rl - sent, MSG_NOSIGNAL);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { close(fd); return -1; }
        sent += count;
    }
    int total = 0, n;
    while (total < out_sz - 1 && (n = recv(fd, out + total, out_sz - 1 - total, 0)) > 0)
        total += n;
    close(fd);
    out[total] = '\0';
    if (strncmp(out, "HTTP/1.0 200 ", 13) && strncmp(out, "HTTP/1.1 200 ", 13)) return -1;
    char *body = strstr(out, "\r\n\r\n");
    if (!body) return -1;
    body += 4;
    int bl = (int)strlen(body);
    memmove(out, body, bl + 1);
    return 0;
}

static int request_weather(const char *path, char *out, int out_sz, const char **resolver)
{
    struct in_addr address;
    struct hostent *host = gethostbyname(weather_host);
    int result = -2;
    *resolver = "system";
    if (host && host->h_addrtype == AF_INET && host->h_length == sizeof(address) && host->h_addr) {
        memcpy(&address, host->h_addr, sizeof(address));
        result = http_get_weather(address, path, out, out_sz);
        if (result == 0) return 0;
    }
#ifdef DESK_WEATHER_DOH
    if (inet_pton(AF_INET, "8.8.8.8", &address) != 1) return result;
    int fd = weather_connect(address, 443);
    if (fd < 0) return result;
    int resolved = desk_weather_doh(fd, &address);
    close(fd);
    *resolver = resolved == 0 ? "doh" : "doh-failed";
    if (resolved == 0) return http_get_weather(address, path, out, out_sz);
#endif
    return result;
}

static const char *wmo_desc(int c)
{
    if (c == 0) return "晴";
    if (c <= 2) return "多云";
    if (c == 3) return "阴";
    if (c == 45 || c == 48) return "雾";
    if (c >= 51 && c <= 57) return "毛毛雨";
    if (c >= 61 && c <= 67) return "雨";
    if (c >= 71 && c <= 77) return "雪";
    if (c >= 80 && c <= 82) return "阵雨";
    if (c >= 85 && c <= 86) return "阵雪";
    if (c >= 95) return "雷雨";
    return "未知";
}

/* 温度四舍五入取整(不引入浮点, 软浮点调设备硬浮点 libm 会出错) */
static int parse_temp(const char *p, int *rounded)
{
    while (*p == ' ' || *p == '\t') ++p;
    char *end;
    long value = strtol(p, &end, 10);
    if (end == p || value < -99 || value > 99) return 0;
    if (*end == '.' && end[1] >= '5' && end[1] <= '9') value += *p == '-' ? -1 : 1;
    if (value < -99 || value > 99) return 0;
    *rounded = (int)value;
    return 1;
}

/* Publish a complete UTF-8 weather line for the native home card. */
#ifdef DESK_SINGLE_HOME
#include "weather_cities.h"

static int read_home_city(void)
{
    int fd = open(WEATHER_CITY_PREF, O_RDONLY);
    if (fd < 0) return -1;
    char value[3];
    const ssize_t size = read(fd, value, sizeof(value));
    close(fd);
    return size == 2 && value[1] == '\n' && value[0] >= '0' &&
           value[0] < '0' + WEATHER_CITY_COUNT ? value[0] - '0' : -1;
}
#endif

static void publish_home_weather(const char *city, const char *temperature, const char *condition,
                                 int show_city)
{
    char path[] = "/tmp/.desk-home-weather.XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0) return;
    FILE *file = fdopen(fd, "w");
    if (!file) {
        close(fd);
        unlink(path);
        return;
    }
    int written = fprintf(file, "%s%s%s · %s\n", show_city ? city : "",
                          show_city ? " " : "", temperature, condition);
    int closed = fclose(file);
    if (written < 0 || closed != 0 || rename(path, "/tmp/desk-home-weather") != 0)
        unlink(path);
}

#ifdef DESK_SINGLE_HOME
static void publish_unavailable_weather(const char *city)
{
    char cached[64];
    const size_t length = strlen(city);
    FILE *file = fopen("/tmp/desk-home-weather", "r");
    if (file) {
        const int same_city = fgets(cached, sizeof(cached), file) &&
                              strncmp(cached, city, length) == 0 && cached[length] == ' ';
        fclose(file);
        if (same_city) return;
    }
    publish_home_weather(city, "--", "天气暂无", 1);
}
#endif

static void *weather_thread(void *arg)
{
#ifdef DESK_SINGLE_HOME
    const int use_home_city = arg != NULL;
#else
    (void)arg;
#endif
    char *buf = (char *)malloc(8192);
    if (!buf) return NULL;
    for (;;) {
        int got = 0;
        clock_weather_t weather = {0};
        char city[sizeof(g_cfg.city)], lat[sizeof(g_cfg.lat)], lon[sizeof(g_cfg.lon)];
        pthread_mutex_lock(&g_cfg_lock);
        memcpy(city, g_cfg.city, sizeof(city));
        memcpy(lat, g_cfg.lat, sizeof(lat));
        memcpy(lon, g_cfg.lon, sizeof(lon));
        pthread_mutex_unlock(&g_cfg_lock);

#ifdef DESK_SINGLE_HOME
        const int selected = use_home_city ? read_home_city() : -1;
        if (selected >= 0) {
            const struct weather_city *preset = &weather_cities[selected];
            snprintf(city, sizeof(city), "%s", preset->name);
            snprintf(lat, sizeof(lat), "%s", preset->latitude);
            snprintf(lon, sizeof(lon), "%s", preset->longitude);
        }
#endif

        char path[256];
        snprintf(path, sizeof(path),
            "/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m,weather_code",
            lat, lon);
        const char *resolver;
        int rc = request_weather(path, buf, 8192, &resolver);
#ifdef DESK_SINGLE_HOME
        if (use_home_city && read_home_city() != selected) continue;
#endif
        if (rc == 0) {
            /* 必须从 "current":{ 里找: 前面的 current_units 里也有同名键, 值是 "°C" 字符串 */
            char *cur = strstr(buf, "\"current\":{");
            if (!cur) cur = buf;
            char *t = strstr(cur, "\"temperature_2m\":");
            char *c = strstr(cur, "\"weather_code\":");
            int temp;
            const char *code_value = c ? c + 15 : "";
            char *code_end;
            long code = strtol(code_value, &code_end, 10);
            if (t && code_end != code_value && code >= 0 && code <= 99 && parse_temp(t + 17, &temp)) {
                const char *condition = wmo_desc((int)code);
                snprintf(weather.temperature, sizeof(weather.temperature), "%d°C", temp);
                snprintf(weather.summary, sizeof(weather.summary), "%s · %s",
                         city, condition);
                pthread_mutex_lock(&g_weather_lock);
                g_weather = weather;
                pthread_mutex_unlock(&g_weather_lock);
                int show_city = strcmp(city, default_weather_city) == 0;
#ifdef DESK_SINGLE_HOME
                if (use_home_city) {
                    for (int i = 0; i < WEATHER_CITY_COUNT; ++i)
                        show_city |= strcmp(city, weather_cities[i].name) == 0;
                }
#endif
                publish_home_weather(city, weather.temperature, condition, show_city);
                got = 1;
            }
        }
#ifdef DESK_SINGLE_HOME
        if (!got && use_home_city && selected >= 0) publish_unavailable_weather(city);
#endif
        {
            FILE *lf = fopen("/tmp/desk_weather.log", "w");
            if (lf) {
                fprintf(lf, "rc=%d ok=%d resolver=%s weather=%s %s\n",
                        rc, got, resolver, weather.temperature, weather.summary);
                if (rc == 0) fprintf(lf, "body: %.500s\n", buf);
                fclose(lf);
            }
        }
        const int mins = g_cfg.refresh_min > 0 ? g_cfg.refresh_min : 30;
        int delay = got ? mins * 60 : 20;
#ifdef DESK_SINGLE_HOME
        if (use_home_city) {
            while (delay-- > 0 && read_home_city() == selected) sleep(1);
        } else
#endif
        sleep(delay);
    }
    return NULL;
}

/* ==================== 电量(sysfs power_supply) ==================== */
static int g_batt = -1;      /* 0-100, -1=未知 */
static int g_charging = 0;

static void battery_poll(void)
{
    int fd = open("/sys/class/power_supply/battery/capacity", O_RDONLY);
    if (fd >= 0) {
        char b[16];
        int n = read(fd, b, sizeof(b) - 1);
        close(fd);
        if (n > 0) { b[n] = '\0'; g_batt = atoi(b); }
    }
    fd = open("/sys/class/power_supply/battery/status", O_RDONLY);
    if (fd >= 0) {
        char b[32];
        int n = read(fd, b, sizeof(b) - 1);
        close(fd);
        if (n > 0) {
            b[n] = '\0';
            g_charging = (strncmp(b, "Charging", 8) == 0 || strncmp(b, "Full", 4) == 0);
        }
    }
}

/* ==================== 助手字幕(zhiban 的 sair 写文件过来) ==================== */
#define SUBTITLE_PATH "/tmp/sair_subtitle.txt"
static char g_subtitle[300] = "";

static void subtitle_poll(void)
{
    int fd = open(SUBTITLE_PATH, O_RDONLY);
    if (fd < 0) {                       /* 文件不存在 = 无字幕(助手没在说话) */
        g_subtitle[0] = '\0';
        return;
    }
    char b[sizeof(g_subtitle)];
    int n = read(fd, b, sizeof(b) - 1);
    close(fd);
    if (n < 0) n = 0;
    b[n] = '\0';
    while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = '\0';
    if (strcmp(b, g_subtitle) != 0) {
        strncpy(g_subtitle, b, sizeof(g_subtitle) - 1);
        g_subtitle[sizeof(g_subtitle) - 1] = '\0';
    }
}

/* ==================== 触控 ==================== */
static volatile int g_touch_x, g_touch_y;   /* 当前触摸坐标(横屏 800x480) */
static volatile int g_key_event;            /* 最近一次按键 code(102/30/242/243) */
static volatile int g_tap, g_tap_x, g_tap_y;/* 一次点击待处理 */

/* 设备实际事件固定 16 字节(32位内核时间戳)。不用 sizeof(struct input_event):
 * 工具链头文件可能按 64 位时间戳定义成 24 字节, 导致 read 长度不匹配读不到事件。 */
struct raw_ev { unsigned int ts, tus; unsigned short type, code; int value; };

static void *touch_thread(void *arg)
{
    (void)arg;
    FILE *log = fopen(TOUCH_LOG, "w");
    for (;;) {
        int fd = open(TOUCH_DEV, O_RDONLY);
        if (fd < 0) {
            usleep(250000);
            continue;
        }

        struct raw_ev ev;
        int pending = 0;
        for (;;) {
            ssize_t n = read(fd, &ev, sizeof(ev));
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                break;
            if (n != sizeof(ev))
                continue;
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_MT_POSITION_X) g_touch_x = ev.value;
                else if (ev.code == ABS_MT_POSITION_Y) g_touch_y = ev.value;
                else if (ev.code == ABS_MT_TRACKING_ID) {
                    if (ev.value >= 0) pending = 1;   /* 手指按下, 帧末坐标才齐 */
                }
                if (log) { fprintf(log, "ABS c=%d v=%d\n", ev.code, ev.value); fflush(log); }
            } else if (ev.type == EV_KEY) {
                if (ev.value == 1) g_key_event = ev.code;
                if (log) { fprintf(log, "KEY c=%d v=%d\n", ev.code, ev.value); fflush(log); }
            } else if (ev.type == EV_SYN) {
                if (pending) {
                    pending = 0;
                    g_tap_x = g_touch_x; g_tap_y = g_touch_y; g_tap = 1;
                    if (log) { fprintf(log, "TAP x=%d y=%d\n", g_tap_x, g_tap_y); fflush(log); }
                }
            }
        }
        close(fd);
        usleep(250000);
    }
}

static void touch_start(void)
{
    pthread_t t;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 64 * 1024);
    pthread_create(&t, &a, touch_thread, NULL);
    pthread_attr_destroy(&a);
}

/* 原始触摸坐标 -> 横屏坐标（与 px 旋转同款，待校准） */
static void raw_to_screen(int tx, int ty, int *sx, int *sy)
{
    /* 触摸设备直接报横屏 800x480 坐标, 与显示同一空间, 无需旋转 */
    *sx = tx;
    *sy = ty;
}

/* ==================== HTTP（保留，远程备用） ==================== */
static const char HTML_PAGE[] =
"<!DOCTYPE html><html><head><meta charset='utf-8'><title>desk-info</title>"
"<style>body{font-family:sans-serif;background:#141824;color:#e8ecf8;padding:20px}"
"input{width:100%;padding:8px;background:#1a1f33;border:1px solid #2b3352;color:#e8ecf8}"
"button{background:#3b4a7a;color:#fff;border:none;padding:10px 20px;border-radius:6px}"
"</style></head><body><h1>desk-info 设置</h1>"
"<p>亮度 <span id='bv'>--</span><input type='range' id='br' min='10' max='900' oninput='setBr(this.value)'></p>"
"<p><label><input type='checkbox' id='h24'> 24小时制</label></p>"
"<p>城市 <input id='city'></p><p>纬度 <input id='lat'></p><p>经度 <input id='lon'></p>"
"<p>刷新(分) <input id='rf' type='number'></p><button onclick='save()'>保存</button>"
"<script>function load(){fetch('/config').then(r=>r.json()).then(c=>{br.value=c.brightness;"
"bv.textContent=c.brightness;h24.checked=!!c.hour24;city.value=c.city;lat.value=c.lat;"
"lon.value=c.lon;rf.value=c.refresh_min})}function post(d){fetch('/config',{method:'POST',"
"headers:{'Content-Type':'application/x-www-form-urlencoded'},body:d})}"
"function setBr(v){bv.textContent=v;post('brightness='+v)}"
"function save(){post('brightness='+br.value+'&hour24='+(h24.checked?1:0)+'&city='+"
"encodeURIComponent(city.value)+'&lat='+encodeURIComponent(lat.value)+'&lon='+"
"encodeURIComponent(lon.value)+'&refresh_min='+rf.value);alert('已保存')}load();</script>"
"</body></html>";

static void url_decode(const char *src, char *dst, int ds)
{
    int o = 0;
    for (int i = 0; src[i] && o < ds - 1; i++) {
        if (src[i] == '%' && src[i+1] && src[i+2]) { char h[3]={src[i+1],src[i+2],0}; dst[o++]=(char)strtol(h,NULL,16); i+=2; }
        else if (src[i] == '+') dst[o++] = ' ';
        else dst[o++] = src[i];
    }
    dst[o] = '\0';
}

static int form_get(const char *body, const char *key, char *out, int os)
{
    out[0] = '\0';
    int kl = strlen(key);
    const char *p = body;
    while (p && *p) {
        if (strncmp(p, key, kl) == 0 && p[kl] == '=') {
            p += kl + 1; int i = 0;
            while (*p && *p != '&' && i < os - 1) out[i++] = *p++;
            out[i] = '\0'; return 0;
        }
        p = strchr(p, '&'); if (p) p++;
    }
    return -1;
}

static void http_send(int c, const char *s, const char *ct, const char *b, int len)
{
    char h[512];
    int hl = snprintf(h, sizeof(h), "HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\n"
        "Content-Length: %d\r\nConnection: close\r\n\r\n", s, ct, len);
    send(c, h, hl, 0); send(c, b, len, 0);
}

static void config_to_json(char *buf, int size)
{
    snprintf(buf, size, "{\"brightness\":%d,\"hour24\":%d,\"city\":\"%s\",\"lat\":\"%s\","
        "\"lon\":\"%s\",\"refresh_min\":%d}", g_cfg.brightness, g_cfg.hour24,
        g_cfg.city, g_cfg.lat, g_cfg.lon, g_cfg.refresh_min);
}

static void http_handle(int c)
{
    char req[4096]; int n = recv(c, req, sizeof(req) - 1, 0);
    if (n <= 0) return; req[n] = '\0';
    char m[8]="", p[256]=""; sscanf(req, "%7s %255s", m, p);
    if (!strcmp(m,"GET") && !strcmp(p,"/")) http_send(c,"200 OK","text/html",HTML_PAGE,(int)strlen(HTML_PAGE));
    else if (!strcmp(m,"GET") && !strcmp(p,"/config")) {
        char j[512]; pthread_mutex_lock(&g_cfg_lock); config_to_json(j,sizeof(j)); pthread_mutex_unlock(&g_cfg_lock);
        http_send(c,"200 OK","application/json",j,(int)strlen(j));
    } else if (!strcmp(m,"POST") && !strcmp(p,"/config")) {
        char *b = strstr(req,"\r\n\r\n"); if (!b) b = strstr(req,"\n\n");
        if (b) b += (b[2]=='\n')?2:4;
        if (b) { char t[64]; pthread_mutex_lock(&g_cfg_lock);
            if (form_get(b,"brightness",t,sizeof(t))==0) g_cfg.brightness=atoi(t);
            if (form_get(b,"hour24",t,sizeof(t))==0) g_cfg.hour24=atoi(t);
            if (form_get(b,"city",t,sizeof(t))==0){char d[64];url_decode(t,d,sizeof(d));snprintf(g_cfg.city,sizeof(g_cfg.city),"%s",d);}
            if (form_get(b,"lat",t,sizeof(t))==0) snprintf(g_cfg.lat,sizeof(g_cfg.lat),"%s",t);
            if (form_get(b,"lon",t,sizeof(t))==0) snprintf(g_cfg.lon,sizeof(g_cfg.lon),"%s",t);
            if (form_get(b,"refresh_min",t,sizeof(t))==0){g_cfg.refresh_min=atoi(t);if(g_cfg.refresh_min<5)g_cfg.refresh_min=5;if(g_cfg.refresh_min>1440)g_cfg.refresh_min=1440;}
            if (g_cfg.brightness<10)g_cfg.brightness=10; if(g_cfg.brightness>900)g_cfg.brightness=900;
            cfg_save(); pthread_mutex_unlock(&g_cfg_lock);
            sysfs_write_int(BL_BRIGHTNESS, g_cfg.brightness);
        }
        http_send(c,"200 OK","application/json","{\"ok\":true}",11);
    } else http_send(c,"404 Not Found","text/plain","nf",2);
}

static void *httpd_thread(void *arg)
{
    (void)arg;
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) return NULL;
    int one = 1; setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in a; memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_addr.s_addr = INADDR_ANY; a.sin_port = htons(HTTP_PORT);
    if (bind(srv, (struct sockaddr*)&a, sizeof(a)) < 0) { close(srv); return NULL; }
    listen(srv, 4);
    for (;;) { int c = accept(srv, NULL, NULL); if (c < 0) { usleep(50000); continue; } http_handle(c); close(c); }
    return NULL;
}

static void httpd_start(void)
{
    pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 64*1024);
    pthread_create(&t, &a, httpd_thread, NULL); pthread_attr_destroy(&a);
}

/* ==================== 面板插件形态(xwplug) ==================== */
/* xwebd 插件网关: 插件名 = 二进制 xwplug-<name>, 监听 /tmp/xwplug/<name>.sock。
 * 网关 probe_sock 只 connect 探测在线; /api/plugin/<name>/<sub> 会转发成 GET /<sub>。
 * 复用 http_handle: / (状态页) 与 /config (读写配置) 都可用。 */
#define PLUG_NAME "desk"
#define PLUG_SOCK "/tmp/xwplug/" PLUG_NAME ".sock"

static void *plug_thread(void *arg)
{
    (void)arg;
    mkdir("/tmp/xwplug", 0755);
    unlink(PLUG_SOCK);
    int srv = socket(AF_UNIX, SOCK_STREAM, 0);
    if (srv < 0) return NULL;
    struct sockaddr_un a; memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    strncpy(a.sun_path, PLUG_SOCK, sizeof(a.sun_path) - 1);
    if (bind(srv, (struct sockaddr *)&a, sizeof(a)) < 0) { close(srv); return NULL; }
    listen(srv, 4);
    for (;;) {
        int c = accept(srv, NULL, NULL);
        if (c < 0) { usleep(50000); continue; }
        http_handle(c);
        close(c);
    }
    return NULL;
}

static void plug_start(void)
{
    pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 64*1024);
    pthread_create(&t, &a, plug_thread, NULL); pthread_attr_destroy(&a);
}

/* ==================== 设置界面（2 页） ==================== */
static int g_settings = 0;
static int g_settings_page = 0;    /* 0=主页 1=更多 */

#define SROW_N  6
#define SROW_H  74
static const int SROW_Y[SROW_N] = { 10, 84, 158, 232, 306, 380 };

static int hit_row(int sy)
{
    for (int i = 0; i < SROW_N; i++)
        if (sy >= SROW_Y[i] && sy < SROW_Y[i] + SROW_H - 6) return i;
    return -1;
}

/* 给 sair 下发命令(文件式 IPC: /tmp/sair_cmd.json) */
static void sair_cmd(const char *json)
{
    int fd = open("/tmp/sair_cmd.json", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    write(fd, json, strlen(json));
    close(fd);
}


static void cycle_refresh(void)
{
    static const int v[] = {5, 10, 15, 30, 60, 120};
    int i; for (i = 0; i < 6; i++) if (v[i] == g_cfg.refresh_min) break;
    g_cfg.refresh_min = v[(i + 1) % 6];
}

/* 一行: 标签 + 右侧值(整行可点) */
static void srow_label(int i, const char *label, const char *val, u16 valcolor, u16 bg)
{
    int y = SROW_Y[i];
    fill_rect(20, y, SCR_W - 40, SROW_H - 10, bg);
    draw_text(label, 40, y + 20, 6, rgb565(255, 255, 255));
    if (val[0]) {
        int w = text_width(val, 6);
        draw_text(val, SCR_W - 60 - w, y + 20, 6, valcolor);
    }
}

/* 一行: 标签 + [-] 数值 [+] */
static void srow_pm(int i, const char *label, const char *val, u16 bg)
{
    int y = SROW_Y[i];
    fill_rect(20, y, SCR_W - 40, SROW_H - 10, bg);
    draw_text(label, 40, y + 20, 6, rgb565(205, 215, 245));
    fill_rect(232, y + 6, 96, SROW_H - 22, rgb565(72, 72, 112));
    draw_text("-", 268, y + 20, 7, rgb565(255, 255, 255));
    fill_rect(SCR_W - 148, y + 6, 96, SROW_H - 22, rgb565(72, 72, 112));
    draw_text("+", SCR_W - 112, y + 20, 7, rgb565(255, 255, 255));
    int w = text_width(val, 7);
    draw_text(val, (328 + SCR_W - 148 - w) / 2, y + 14, 7, rgb565(255, 255, 255));
}

static void draw_settings(void)
{
    char buf[32];
    for (int sy = 0; sy < SCR_H; sy++)
        for (int sx = 0; sx < SCR_W; sx++)
            px(sx, sy, rgb565(16, 18, 28));

    if (g_settings_page == 0) {
        snprintf(buf, sizeof(buf), "%d", g_cfg.brightness);
        srow_pm(0, "BRIGHT", buf, rgb565(45, 48, 68));
        snprintf(buf, sizeof(buf), "%d", g_cfg.volume);
        srow_pm(1, "VOLUME", buf, rgb565(45, 48, 68));
        srow_label(2, "24H", g_cfg.hour24 ? "ON" : "OFF",
                   g_cfg.hour24 ? rgb565(127, 224, 160) : rgb565(210, 130, 130), rgb565(45, 48, 68));
        srow_label(3, "SLEEP", "SYS", rgb565(225, 220, 130), rgb565(45, 48, 68));
        snprintf(buf, sizeof(buf), "%d", g_cfg.rotate);
        srow_label(4, "ROTATE", buf, rgb565(225, 220, 130), rgb565(45, 48, 68));
        srow_label(5, "MORE", ">", rgb565(160, 200, 255), rgb565(40, 54, 84));
    } else {
        snprintf(buf, sizeof(buf), "%dM", g_cfg.refresh_min);
        srow_label(0, "REFRESH", buf, rgb565(225, 220, 130), rgb565(45, 48, 68));
        srow_label(1, "ALARM", g_cfg.alarm_on ? "ON" : "OFF",
                   g_cfg.alarm_on ? rgb565(127, 224, 160) : rgb565(210, 130, 130), rgb565(45, 48, 68));
        snprintf(buf, sizeof(buf), "%02d", g_cfg.alarm_h);
        srow_pm(2, "ALARM-H", buf, rgb565(45, 48, 68));
        snprintf(buf, sizeof(buf), "%02d", g_cfg.alarm_m);
        srow_pm(3, "ALARM-M", buf, rgb565(45, 48, 68));
        srow_label(4, "POWER", "OFF", rgb565(255, 175, 175), rgb565(78, 48, 48));
        srow_label(5, "BACK", "", rgb565(255, 255, 255), rgb565(78, 48, 48));
    }
}

/* ==================== 主程序 ==================== */
/* 顶部状态区与触控区域共用尺寸，图标小，点按区域更大。 */
#define CLOCK_SETTINGS_WIDTH 72
#define CLOCK_SETTINGS_HEIGHT 80

enum { CLOCK_DIGIT_WIDTH = 145, CLOCK_DIGIT_HEIGHT = 186, CLOCK_STROKE_RADIUS = 20 };

struct clock_point {
    unsigned char x, y;
};

/* 笔画中心线按等宽字格绘制，笔端和连接处都是圆形。 */
static const struct clock_point clock_paths[10][32] = {
    {{72,23},{57,25},{44,35},{35,50},{30,70},{29,93},{31,114},{38,135},
     {50,151},{64,161},{78,162},{92,156},{104,143},{112,124},{116,102},
     {116,82},{112,61},{105,42},{94,29},{82,24},{72,23}},
    {{49,51},{77,24},{79,24},{79,162},{47,162},{108,162}},
    {{28,51},{33,40},{43,31},{57,25},{73,22},{89,25},{102,32},{111,43},
     {114,56},{112,68},{105,80},{94,94},{80,108},{62,125},{44,143},
     {30,162},{119,162}},
    {{27,44},{37,34},{51,26},{68,22},{85,24},{100,30},{109,41},{111,53},
     {106,65},{95,76},{79,85},{62,87},{81,87},{99,93},{111,103},
     {117,118},{116,132},{109,145},{98,154},{83,161},{67,163},{50,160},
     {37,153},{27,144}},
    {{108,163},{108,23},{25,128},{124,128}},
    {{111,24},{44,24},{35,86},{47,80},{63,76},{79,76},{94,81},{107,90},
     {116,103},{119,118},{117,134},{109,147},{97,157},{81,162},{65,163},
     {49,159},{35,151},{26,140}},
    {{105,29},{91,23},{75,23},{59,28},{45,39},{34,55},{28,76},{26,100},
     {29,123},{36,143},{49,156},{65,162},{82,162},{98,156},{110,144},
     {117,128},{117,111},{111,95},{99,83},{84,78},{68,78},{53,83},{39,94},
     {27,111}},
    {{27,25},{118,25},{106,47},{95,70},{85,93},{76,116},{69,139},{64,163}},
    {{72,85},{56,82},{43,74},{35,62},{33,49},{38,37},{50,27},{64,23},
     {79,23},{94,28},{105,38},{110,51},{108,64},{100,75},{87,83},{72,85},
     {54,89},{40,98},{30,111},{28,126},{35,142},{49,155},{64,161},{81,162},
     {99,156},{112,145},{118,128},{113,111},{100,98},{86,90},{72,85}},
    {{38,153},{52,160},{67,163},{83,160},{98,152},{110,138},{117,119},
     {120,97},{118,73},{111,51},{100,36},{85,26},{69,23},{53,26},
     {39,34},{28,47},{24,63},{26,79},{33,94},{45,104},{60,109},
     {76,108},{92,103},{107,92},{119,76}},
};

static unsigned char clock_masks[11][CLOCK_DIGIT_HEIGHT][CLOCK_DIGIT_WIDTH];
static unsigned char clock_mask_ready[11];

/* 对单条线段求圆头覆盖率。先合并同一数字的笔画，再与背景混色。 */
static void clock_stroke(unsigned char mask[CLOCK_DIGIT_HEIGHT][CLOCK_DIGIT_WIDTH],
                         int ax, int ay, int bx, int by, int radius)
{
    int lo_x = (ax < bx ? ax : bx) - radius - 1;
    int hi_x = (ax > bx ? ax : bx) + radius + 1;
    int lo_y = (ay < by ? ay : by) - radius - 1;
    int hi_y = (ay > by ? ay : by) + radius + 1;
    if (lo_x < 0) lo_x = 0;
    if (lo_y < 0) lo_y = 0;
    if (hi_x >= CLOCK_DIGIT_WIDTH) hi_x = CLOCK_DIGIT_WIDTH - 1;
    if (hi_y >= CLOCK_DIGIT_HEIGHT) hi_y = CLOCK_DIGIT_HEIGHT - 1;

    int dx = bx - ax, dy = by - ay;
    int length2 = dx * dx + dy * dy;
    int inner = (radius - 1) * (radius - 1);
    int outer = (radius + 1) * (radius + 1);

    for (int y = lo_y; y <= hi_y; y++)
        for (int x = lo_x; x <= hi_x; x++) {
            int rx = x - ax, ry = y - ay;
            int dot = rx * dx + ry * dy;
            int numerator, denominator = 1;
            if (dot <= 0) {
                numerator = rx * rx + ry * ry;
            } else if (dot >= length2) {
                rx = x - bx;
                ry = y - by;
                numerator = rx * rx + ry * ry;
            } else {
                int cross = rx * dy - ry * dx;
                numerator = cross * cross;
                denominator = length2;
            }
            if (numerator >= outer * denominator)
                continue;
            unsigned coverage = numerator <= inner * denominator ? 255u :
                (unsigned)((outer * denominator - numerator) * 255 /
                           ((outer - inner) * denominator));
            if (coverage > mask[y][x])
                mask[y][x] = (unsigned char)coverage;
        }
}

static void clock_digit_mask(unsigned char mask[CLOCK_DIGIT_HEIGHT][CLOCK_DIGIT_WIDTH], int digit)
{
    const struct clock_point *path = clock_paths[digit];
    size_t count = 1;
    while (count < sizeof(clock_paths[0]) / sizeof(clock_paths[0][0]) && path[count].x)
        count++;

    int x = path[0].x, y = path[0].y;
    int round_curves = digit != 1 && digit != 4 && digit != 7;
    for (size_t i = 1; i < count; i++) {
        int nx = path[i].x, ny = path[i].y;
        if (!round_curves || i + 1 == count) {
            clock_stroke(mask, x, y, nx, ny, CLOCK_STROKE_RADIUS);
            x = nx;
            y = ny;
            continue;
        }

        int start_x = (path[i-1].x + nx) / 2, start_y = (path[i-1].y + ny) / 2;
        int end_x = (nx + path[i+1].x) / 2, end_y = (ny + path[i+1].y) / 2;
        clock_stroke(mask, x, y, start_x, start_y, CLOCK_STROKE_RADIUS);
        x = start_x;
        y = start_y;
        for (int step = 1; step <= 4; step++) {
            int remaining = 4 - step;
            int a = remaining * remaining, b = 2 * remaining * step, c = step * step;
            int next_x = (a * start_x + b * nx + c * end_x + 8) / 16;
            int next_y = (a * start_y + b * ny + c * end_y + 8) / 16;
            clock_stroke(mask, x, y, next_x, next_y, CLOCK_STROKE_RADIUS);
            x = next_x;
            y = next_y;
        }
    }
}

static void draw_clock_digits(const char *clock)
{
    const int offsets[] = {0, 124, 211, 284, 408};
    int left = (SCR_W - offsets[4] - CLOCK_DIGIT_WIDTH) / 2;

    for (int i = 0; i < 5 && clock[i]; i++) {
        int digit = clock[i] == ':' ? 10 : clock[i] - '0';
        if (digit < 0 || digit > 10)
            continue;

        unsigned char (*mask)[CLOCK_DIGIT_WIDTH] = clock_masks[digit];
        if (!clock_mask_ready[digit]) {
            if (digit == 10) {
                clock_stroke(mask, 72, 64, 72, 64, 17);
                clock_stroke(mask, 72, 126, 72, 126, 17);
            } else {
                clock_digit_mask(mask, digit);
            }
            clock_mask_ready[digit] = 1;
        }

        u16 color = digit == 10 ? rgb565(235, 246, 240) :
                    i == 4 ? rgb565(166, 232, 174) : rgb565(147, 218, 150);
        unsigned opacity = digit == 10 ? 224u : 208u;
        for (int y = 0; y < CLOCK_DIGIT_HEIGHT; y++)
            for (int x = 0; x < CLOCK_DIGIT_WIDTH; x++)
                if (mask[y][x])
                    blend_pixel(left + offsets[i] + x, 111 + y, color,
                                ((unsigned)mask[y][x] * opacity + 127) / 255);
    }
}

static void draw_clock_status(int battery, int charging, float scale, u16 color)
{
    int settings_x = SCR_W - 51;
    fill_rect(settings_x, 32, 22, 2, color);
    fill_rect(settings_x, 44, 22, 2, color);
    fill_rect(settings_x + 5, 28, 3, 10, color);
    fill_rect(settings_x + 14, 40, 3, 10, color);

    if (battery < 0)
        return;
    if (battery > 100)
        battery = 100;

    char label[8];
    snprintf(label, sizeof(label), "%d%%", battery);
    int battery_x = SCR_W - 105;
    u16 level_color = battery <= 15 ? rgb565(246, 148, 137) :
                      charging ? rgb565(133, 222, 179) : color;
    fill_rect(battery_x, 32, 26, 2, color);
    fill_rect(battery_x, 44, 26, 2, color);
    fill_rect(battery_x, 34, 2, 10, color);
    fill_rect(battery_x + 24, 34, 2, 10, color);
    fill_rect(battery_x + 26, 36, 3, 6, color);
    fill_rect(battery_x + 4, 36, battery * 18 / 100, 6, level_color);

    if (scale > 0) {
        int x = battery_x - 10 - font_text_width(label, scale);
        draw_font_text(label, x, 26, battery_x, scale, level_color);
    }
}

static void draw_clock_face(const char *clock, const char *date, const clock_weather_t *weather,
                            const char *subtitle, int battery, int charging)
{
    fill_rect(0, 0, SCR_W, SCR_H, rgb565(12, 22, 33));

    u16 primary = rgb565(242, 246, 252);
    u16 secondary = rgb565(165, 184, 207);
    draw_clock_digits(clock);
    if (g_font_scale > 0) {
        float date_scale = stbtt_ScaleForPixelHeight(&g_font, 34);
        float temperature_scale = stbtt_ScaleForPixelHeight(&g_font, 47);
        float status_scale = stbtt_ScaleForPixelHeight(&g_font, 27);

        int date_x = (SCR_W - font_text_width(date, date_scale)) / 2;
        draw_font_text(date, date_x, 318, SCR_W, date_scale, secondary);
        draw_font_text(weather->temperature, 30, 21, SCR_W - 220, temperature_scale, primary);
        draw_font_text(weather->summary, 30, 74, SCR_W - 220, status_scale, secondary);
        draw_clock_status(battery, charging, status_scale, secondary);
    } else {
        draw_text(date, (SCR_W - text_width(date, 5)) / 2, 318, 5, secondary);
        draw_clock_status(battery, charging, 0, secondary);
    }
    if (*subtitle)
        draw_utf8_centered(subtitle, 398, rgb565(214, 232, 255));
}

/* GS705B 原厂系统把本地时间作为系统时钟保存，避免重复叠加时区。 */
static void desk_local_time(time_t now, struct tm *result)
{
    gmtime_r(&now, result);
}

static int assistant_is_idle(void)
{
    char state[64];
    FILE *f = fopen("/tmp/sair_state.json", "r");
    if (!f)
        return 0;
    int idle = fgets(state, sizeof(state), f) && strcmp(state, "{\"state\":\"Idle\"}\n") == 0;
    fclose(f);
    return idle;
}

static int clock_backlight_powered(void)
{
    FILE *f = fopen(BL_POWER, "r");
    if (!f)
        return 0;
    int powered = fgetc(f) == '0';
    fclose(f);
    return powered;
}

static int clock_can_display(void)
{
    return assistant_is_idle() && clock_backlight_powered();
}

static unsigned frame_signature(const u16 *frame)
{
    unsigned signature = 2166136261u;
    for (int y = 25; y < FB_H; y += 53)
        for (int x = 19; x < FB_W; x += 41)
            signature = (signature ^ frame[(long)y * FB_W + x]) * 16777619u;
    return signature;
}

#ifdef DESK_SINGLE_HOME
void *key_lights_thread(void *unused);
#endif

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--weather-only") == 0) {
        cfg_load();
#ifdef DESK_SINGLE_HOME
        pthread_t key_lights;
        if (pthread_create(&key_lights, NULL, key_lights_thread, NULL) == 0)
            pthread_detach(key_lights);
#endif
        weather_thread(&g_cfg);
        return 1;
    }

    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0) { perror("open /dev/fb0"); return 1; }
    struct fb_var_screeninfo vi;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &vi) != 0) { perror("ioctl"); return 1; }
    FB_W = vi.xres; FB_H = vi.yres; FB_VH = vi.yres_virtual;
    SCR_W = FB_H; SCR_H = FB_W;
    long fbsize = (long)FB_W * FB_VH * (vi.bits_per_pixel / 8);
    g_fb = mmap(NULL, fbsize, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (g_fb == MAP_FAILED) { perror("mmap"); return 1; }
    size_t frame_pixels = (size_t)FB_W * FB_H;
    g_clock_frame = calloc(frame_pixels, sizeof(*g_clock_frame));
    if (!g_clock_frame) { perror("clock frame"); return 1; }

    cfg_load();
    g_rotate = g_cfg.rotate & 3;
    read_pan();
    {
        FILE *lf = fopen("/tmp/desk_fb.log", "w");
        if (lf) {
            fprintf(lf, "FB_W=%d FB_H=%d FB_VH=%d SCR_W=%d SCR_H=%d bpp=%d frame=%d rot=%d\n",
                    FB_W, FB_H, FB_VH, SCR_W, SCR_H, vi.bits_per_pixel, g_cur_frame, g_rotate);
            fclose(lf);
        }
    }
    httpd_start();
    plug_start();
    touch_start();
    if (font_load("/usr/local/resource/gb2312.ttf", 26) != 0)
        fprintf(stderr, "[desk] 字体加载失败, 中文将不显示\n");
    battery_poll();
    {
        pthread_t wt;
        if (pthread_create(&wt, NULL, weather_thread, NULL) == 0)
            pthread_detach(wt);
    }

    char last_clock[16] = "", last_date[40] = "", last_sub[300] = "";
    clock_weather_t last_weather = {0};
    int last_batt = -2, last_chg = -1;
    int last_settings = -1, last_brightness = -1, last_hour24 = -1, last_rotate = -1, last_sleep = -1;
    int last_page = -1, last_volume = -1, last_alarm = -1, last_ah = -1, last_am = -1;
    int alarm_fired = 0;
    int tick = 0;
    int clock_visible = 0;
    int idle_checks = 0;
    unsigned clock_signature = 0, presented_signature = 0, observed_signature = 0;
    int owns_frame = 0, quiet_frames = 0;
    for (;;) {
        int refresh = ++tick >= 30;
        if (refresh) {
            tick = 0;
            read_pan();
            subtitle_poll();
            battery_poll();
            /* 闹钟: 到点唤醒助手出声 */
            {
                time_t now = time(NULL);
                struct tm tm; desk_local_time(now, &tm);
                if (g_cfg.alarm_on && tm.tm_hour == g_cfg.alarm_h && tm.tm_min == g_cfg.alarm_m) {
                    if (!alarm_fired) { sair_cmd("{\"cmd\":\"wakeup\"}"); alarm_fired = 1; }
                } else {
                    alarm_fired = 0;
                }
            }
            int rfd = open("/tmp/desk_rotate", O_RDONLY);
            if (rfd >= 0) {
                char rb[8]; int rn = read(rfd, rb, sizeof(rb) - 1); close(rfd);
                if (rn > 0) {
                    rb[rn] = '\0'; int rv = atoi(rb);
                    if (rv >= 0 && rv <= 3 && rv != g_rotate) {
                        g_rotate = rv; last_clock[0] = '\0'; last_settings = -1;
                    }
                }
            }
        }
        int idle = assistant_is_idle();
        int powered = idle && clock_backlight_powered();
        if (idle && !powered) {
            /* 原厂空闲息屏可能没有同步到助手。仅在收到机身按键时补一次亮屏。 */
            int key = g_key_event;
            if (key == 102 || key == 30 || key == 114 || key == 115 || key == 242 || key == 243)
                sysfs_write_int(BL_POWER, 0);
        }
        if (!powered) {
            clock_visible = 0;
            idle_checks = 0;
            owns_frame = 0;
            quiet_frames = 0;
            g_settings = 0;
            g_settings_page = 0;
            g_key_event = 0;
            g_tap = 0;
            usleep(120000);
            continue;
        }

        /* 先等原厂退出动画和翻页结束，再把时钟画上来。 */
        if (idle_checks < 20) {
            idle_checks++;
            g_tap = 0;
            g_key_event = 0;
            usleep(100000);
            continue;
        }

        read_pan();
        u16 *visible = g_fb + (size_t)g_cur_frame * frame_pixels;
        unsigned current_signature = frame_signature(visible);
        if (owns_frame && current_signature != presented_signature) {
            owns_frame = 0;
            quiet_frames = 0;
            g_settings = 0;
            g_settings_page = 0;
        }
        if (!owns_frame) {
            if (quiet_frames == 0 || current_signature != observed_signature) {
                observed_signature = current_signature;
                quiet_frames = 1;
            } else if (quiet_frames < 180) {
                quiet_frames++;
            }
            if (quiet_frames < 180) {
                g_key_event = 0;
                g_tap = 0;
                usleep(16000);
                continue;
            }
        }

        if (!clock_visible) {
            last_settings = -1;
            last_clock[0] = '\0';
        }

        /* 机身按键始终留给助手和原厂界面，返回键也可退出时钟设置。 */
        int key = g_key_event;
        g_key_event = 0;
        if (key == 30) {
            g_settings = 0;
            g_settings_page = 0;
        }
        if (g_tap) {
            g_tap = 0;
            int sx, sy; raw_to_screen(g_tap_x, g_tap_y, &sx, &sy);
            if (g_settings) {
                int row = hit_row(sy);
                int leftb = sx < 330;              /* [-] 区域 */
                int rightb = sx > SCR_W - 200;     /* [+] 区域 */
                if (g_settings_page == 0) {
                    if (row == 0) {                /* 亮度 */
                        if (leftb) g_cfg.brightness -= 30;
                        else if (rightb) g_cfg.brightness += 30;
                        if (g_cfg.brightness < 10) g_cfg.brightness = 10;
                        if (g_cfg.brightness > 900) g_cfg.brightness = 900;
                        sysfs_write_int(BL_BRIGHTNESS, g_cfg.brightness);
                        cfg_save();
                    }
                    else if (row == 1) {           /* 音量(经 sair 原生 sound 库) */
                        if (leftb) g_cfg.volume -= 2;
                        else if (rightb) g_cfg.volume += 2;
                        if (g_cfg.volume < 0) g_cfg.volume = 0;
                        if (g_cfg.volume > 40) g_cfg.volume = 40;
                        char c[64];
                        snprintf(c, sizeof(c), "{\"cmd\":\"set_config\",\"volume\":%d}", g_cfg.volume);
                        sair_cmd(c);
                        cfg_save();
                    }
                    else if (row == 2) { g_cfg.hour24 = !g_cfg.hour24; cfg_save(); }
                    else if (row == 4) { g_cfg.rotate = (g_cfg.rotate + 1) & 3; g_rotate = g_cfg.rotate; cfg_save(); }
                    else if (row == 5) { g_settings_page = 1; }
                } else {
                    if (row == 0) { cycle_refresh(); cfg_save(); }
                    else if (row == 1) { g_cfg.alarm_on = !g_cfg.alarm_on; cfg_save(); }
                    else if (row == 2) {
                        if (leftb) g_cfg.alarm_h = (g_cfg.alarm_h + 23) % 24;
                        else if (rightb) g_cfg.alarm_h = (g_cfg.alarm_h + 1) % 24;
                        cfg_save();
                    }
                    else if (row == 3) {
                        if (leftb) g_cfg.alarm_m = (g_cfg.alarm_m + 55) % 60;
                        else if (rightb) g_cfg.alarm_m = (g_cfg.alarm_m + 5) % 60;
                        cfg_save();
                    }
                    else if (row == 4) { sair_cmd("{\"cmd\":\"poweroff\"}"); }
                    else if (row == 5) { g_settings = 0; g_settings_page = 0; }
                }
            } else {
                /* 时钟界面：右上角设置按钮 */
                if (sx >= SCR_W - CLOCK_SETTINGS_WIDTH && sy < CLOCK_SETTINGS_HEIGHT) g_settings = 1;
            }
        }

        /* 按需重绘(内容变化才画, 避免全屏高频无 vsync 撕裂闪烁) */
        if (g_settings) {
            if (g_settings != last_settings || g_settings_page != last_page ||
                g_cfg.brightness != last_brightness || g_cfg.hour24 != last_hour24 ||
                g_cfg.rotate != last_rotate || g_cfg.sleep_min != last_sleep ||
                g_cfg.volume != last_volume || g_cfg.alarm_on != last_alarm ||
                g_cfg.alarm_h != last_ah || g_cfg.alarm_m != last_am) {
                read_pan();
                draw_settings();
                clock_visible = 1;
                clock_signature = frame_signature(g_clock_frame);
                last_settings = g_settings; last_brightness = g_cfg.brightness;
                last_hour24 = g_cfg.hour24; last_rotate = g_cfg.rotate;
                last_sleep = g_cfg.sleep_min; last_page = g_settings_page;
                last_volume = g_cfg.volume; last_alarm = g_cfg.alarm_on;
                last_ah = g_cfg.alarm_h; last_am = g_cfg.alarm_m;
            }
        } else {
            time_t t = time(NULL); struct tm tm; desk_local_time(t, &tm);
            int hour = tm.tm_hour;
            if (!g_cfg.hour24) { hour %= 12; if (hour == 0) hour = 12; }
            char clock[16], date[40];
            snprintf(clock, sizeof(clock), "%02d:%02d", hour, tm.tm_min);
            snprintf(date, sizeof(date), "%d-%02d-%02d", tm.tm_year+1900, tm.tm_mon+1, tm.tm_mday);
            pthread_mutex_lock(&g_weather_lock);
            clock_weather_t weather = g_weather;
            pthread_mutex_unlock(&g_weather_lock);
            if (strcmp(clock, last_clock) != 0 || strcmp(date, last_date) != 0 ||
                g_settings != last_settings || strcmp(weather.temperature, last_weather.temperature) != 0 ||
                strcmp(weather.summary, last_weather.summary) != 0 || strcmp(g_subtitle, last_sub) != 0 ||
                g_batt != last_batt || g_charging != last_chg) {
                read_pan();
                draw_clock_face(clock, date, &weather, g_subtitle, g_batt, g_charging);
                clock_visible = 1;
                clock_signature = frame_signature(g_clock_frame);
                strcpy(last_clock, clock);
                strcpy(last_date, date);
                last_weather = weather;
                strcpy(last_sub, g_subtitle);
                last_settings = g_settings;
                last_batt = g_batt; last_chg = g_charging;
            }
        }
        if (clock_visible && (!owns_frame || presented_signature != clock_signature) && clock_can_display()) {
            /* 仅提交稳定画面；原厂接管之后等连续约 3 秒稳定才允许重新显示。 */
            read_pan();
            visible = g_fb + (size_t)g_cur_frame * frame_pixels;
            if (frame_signature(visible) == current_signature) {
                memcpy(visible, g_clock_frame, frame_pixels * sizeof(*visible));
                presented_signature = clock_signature;
                owns_frame = 1;
            }
        }
        usleep(16000);
    }
    return 0;
}
