/* One-shot launcher request for the factory manager's native app lifecycle. */
extern int applib_register_app(const char *name);
extern int applib_init(int argc, char **argv);
extern int applib_quit(void);
extern int app_running_list_init(void);
extern void app_running_list_deinit(void);
extern void *app_running_list_get_list(void);
extern void *app_running_list_get_app_info(const char *name);
extern int applib_unregister_app(const char *name);
extern int get_app_pid(const char *name);
extern int send_sync_msg(const char *app, void *message, void *answer, int options);

static char controller_name[] = "deskclockctl";

static int cleanup_registration(void)
{
    /* applib_quit() unmaps this list. Unregistering against it requires reopening it. */
    app_running_list_init();
    if (!app_running_list_get_list()) return 10;
    if (app_running_list_get_app_info(controller_name)) applib_unregister_app(controller_name);
    int result = app_running_list_get_app_info(controller_name) ? 11 : 0;
    app_running_list_deinit();
    return result;
}

static int request_launcher(void)
{
    volatile unsigned message[260], reply[260];
    for (unsigned i = 0; i < 260; ++i) {
        message[i] = 0;
        reply[i] = 0;
    }
    message[0] = 0x1a;
    volatile char *payload = (volatile char *)&message[1];
    const char *name = "launcher";
    for (unsigned i = 0; name[i]; ++i) payload[i] = name[i];
    send_sync_msg("manager", (void *)message, (void *)reply, 0);
    return reply[0] == 1 ? 0 : 7;
}

void run_control(int argc, char **argv)
{
    int result = 2;
    if (argc == 2 && argv[1][0] == 'c') {
        result = cleanup_registration();
    } else if (argc == 2 && (argv[1][0] == 'p' || argv[1][0] == 's')) {
        char *args[] = {controller_name, 0};
        if (!applib_register_app(controller_name)) {
            result = 3;
        } else if (!applib_init(1, args)) {
            result = 4;
        } else {
            const int manager = get_app_pid("manager");
            const int launcher = get_app_pid("launcher");
            if (manager <= 1) result = 5;
            else if (argv[1][0] == 'p') result = launcher > 1 ? 0 : 6;
            else result = launcher > 1 ? 8 : request_launcher();
            applib_quit();
        }
        const int cleanup_result = cleanup_registration();
        if (cleanup_result) result = cleanup_result;
    }
    register int status __asm__("r0") = result;
    register int syscall __asm__("r7") = 1;
    __asm__ volatile("svc #0" :: "r"(status), "r"(syscall) : "memory");
    __builtin_unreachable();
}

__asm__(".global _start\n_start:\nldr r0,[sp]\nadd r1,sp,#4\nb run_control\n");
