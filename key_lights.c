#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define GOODIX_INPUT "/dev/input/event2"
#define KEY_LIGHTS "/sys/class/input/input2/bl_onoff"
#define SCREEN_POWER "/sys/class/backlight/owl_backlight/bl_power"
#define VOICE_STATE "/tmp/sair_state.json"
#define LIGHT_DURATION_MS 15000

static int64_t monotonic_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static int read_flag(const char *path)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    char value;
    ssize_t size = read(fd, &value, 1);
    close(fd);
    return size == 1 && (value == '0' || value == '1') ? value - '0' : -1;
}

static void set_lights(int on)
{
    const int current = read_flag(KEY_LIGHTS);
    if (current < 0 || current == on) return;
    int fd = open(KEY_LIGHTS, O_WRONLY);
    if (fd < 0) return;
    const char value[] = {'0' + on, '\n'};
    write(fd, value, sizeof(value));
    close(fd);
}

static int voice_active(void)
{
    FILE *file = fopen(VOICE_STATE, "r");
    if (!file) return -1;
    char line[64];
    const int read = fgets(line, sizeof(line), file) != NULL;
    fclose(file);
    if (!read) return -1;
    if (!strcmp(line, "{\"state\":\"Idle\"}\n")) return 0;
    if (!strcmp(line, "{\"state\":\"Connecting\"}\n") ||
        !strcmp(line, "{\"state\":\"Listening\"}\n") ||
        !strcmp(line, "{\"state\":\"Speaking\"}\n") ||
        !strcmp(line, "{\"state\":\"Cleaning\"}\n")) return 1;
    return -1;
}

static int screen_touched(int fd)
{
    struct input_event events[32];
    int touched = 0;
    ssize_t size;
    while ((size = read(fd, events, sizeof(events))) > 0) {
        for (size_t i = 0; i < (size_t)size / sizeof(events[0]); ++i) {
            const struct input_event *event = &events[i];
            const int contact = event->type == EV_KEY && event->code == BTN_TOUCH && event->value == 1;
            const int position = event->type == EV_ABS &&
                (event->code == ABS_MT_POSITION_X || event->code == ABS_MT_POSITION_Y ||
                 (event->code == ABS_MT_TRACKING_ID && event->value >= 0));
            touched |= contact || position;
        }
    }
    return touched;
}

void *key_lights_thread(void *unused)
{
    (void)unused;
    int input = open(GOODIX_INPUT, O_RDONLY | O_NONBLOCK);
    if (input < 0) return NULL;
    char name[32] = {0};
    if (ioctl(input, EVIOCGNAME(sizeof(name)), name) < 0 || strcmp(name, "goodix-ts")) {
        close(input);
        return NULL;
    }

    int notify = inotify_init1(IN_NONBLOCK);
    if (notify >= 0 && inotify_add_watch(notify, VOICE_STATE, IN_CLOSE_WRITE) < 0) {
        close(notify);
        notify = -1;
    }
    struct pollfd sources[] = {{input, POLLIN, 0}, {notify, POLLIN, 0}};
    int64_t deadline = 0;
    int active = 0;
    int touched = 0;
    for (;;) {
        const int64_t now = monotonic_ms();
        const int voice = voice_active();
        if (touched || (active && voice == 0)) deadline = now + LIGHT_DURATION_MS;
        if (voice >= 0) active = voice;
        if (read_flag(SCREEN_POWER) == 0) set_lights(active || now < deadline);

        int timeout = notify >= 0 ? 1000 : 250;
        if (!active && now < deadline && deadline - now < timeout) timeout = (int)(deadline - now);
        touched = 0;
        if (poll(sources, 2, timeout) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (sources[0].revents & (POLLERR | POLLHUP | POLLNVAL)) break;
        if (sources[0].revents & POLLIN) touched = screen_touched(input);
        if (sources[1].revents & POLLIN) {
            char notice[256];
            read(notify, notice, sizeof(notice));
        }
    }
    if (notify >= 0) close(notify);
    close(input);
    return NULL;
}
