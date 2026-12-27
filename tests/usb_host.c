/* Compile the supervisor's exchange loop against a fully synthetic backend.
 * No storage, devices, timers, mount APIs or startup controls are invoked. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define GADGET "virtual-gadget"
#define FUNC "virtual-function"
#define MEDIA "virtual-medium"
#define MS_NOSUID 1
#define MS_NODEV 2
#define MS_NOEXEC 4
#define mount(...) 0
#define mkdir(...) 0
#define symlink(...) 0
static const char userdata[] = "virtual-storage";
static int mounted, usb_check_declined;
static struct {
    unsigned ticks, age, attached_for;
    int exported, bound, medium, ejected, prompts, checks, accepted_keys;
    int failures, busy, bad_controller, read_error, close_error, checker_error;
    int bounce, no_host, bad_lun, prompt_failed;
} host;

static int volume_free(void) { return !host.busy && !mounted; }
static int single_controller(char *name) {
    strcpy(name, "sim");
    return host.bad_controller;
}
static unsigned ms(void) { return host.ticks; }
static int lun_empty(void) { return host.bad_lun ? -1 : !host.medium; }
static void usleep(unsigned usec) {
    assert(host.ticks < 1000000 && usec == 100000);
    host.ticks += 100;
    host.age += 100;
    if (host.ejected && host.age >= 200) host.medium = 0;
}
static int attr(const char *path, const char *value) {
    if (!strcmp(path, MEDIA)) {
        assert(!host.bound && !host.medium && volume_free() && !strcmp(value, userdata));
        host.medium = 1;
    } else if (!strcmp(path, GADGET "/UDC")) {
        assert(host.medium && !host.bound && !mounted);
        host.bound = 1;
        host.age = 0;
        host.exported++;
    }
    return 0;
}
static int readfile(const char *file, char *out, size_t size) {
    assert(host.bound && strstr(file, "/sim/state"));
    if (host.read_error) return -1;
    int reset = host.bounce && host.age > 0 && host.age < 500;
    int attached = !host.no_host && !reset && host.age < host.attached_for;
    return snprintf(out, size, "%s", attached ? "configured" : "not attached");
}
static int unbind_and_close(void) {
    assert(host.bound && !mounted);
    if (!host.no_host) assert(host.age >= host.attached_for);
    if (host.close_error) return -1;
    host.bound = host.medium = 0;
    return 0;
}
static int open_books(void) {
    assert(!host.bound && !host.medium && volume_free());
    host.checks++;
    usb_check_declined = 0;
    if (host.checker_error) return -1;
    if (host.checks <= host.failures) {
        usb_check_declined = 1;
        return -1;
    }
    mounted = 1;
    return 0;
}
static int usb_error(void) { return -1; }
static int usb_message(const char *title, const char *a, const char *b, const char *c) {
    assert(a && b && c);
    if (!strcmp(title, "Drive ejected")) {
        assert(host.bound && !host.medium && host.age >= 2200 && !mounted);
        host.prompts++;
    }
    return host.prompt_failed;
}
static int retry_requested(unsigned ms) {
    assert(ms == 120000 && !host.bound && !host.medium && !mounted);
    if (!host.accepted_keys) return 0;
    host.accepted_keys--;
    return 1;
}
#include "../src/usb_exchange.inc"

static void reset(void) {
    memset(&host, 0, sizeof host);
    mounted = usb_check_declined = 0;
    host.attached_for = 1000;
}
int main(void) {
    reset();
    assert(exchange(0, 1) == USB_OK && mounted && host.checks == 1);
    reset();
    host.ejected = 1;
    host.attached_for = 3500;
    assert(exchange(0, 1) == USB_OK && host.prompts == 1);
    reset();
    host.bounce = 1;
    host.attached_for = 133000;
    assert(exchange(0, 1) == USB_OK && host.ticks >= 133000);
    reset();
    host.no_host = 1;
    assert(exchange(0, 1) == USB_OK && host.ticks >= 8000);
    reset();
    host.failures = 1;
    assert(exchange(0, 1) == USB_NEXT && host.exported == 1 && !mounted);
    reset();
    host.failures = 1;
    host.accepted_keys = 1;
    assert(exchange(0, 1) == USB_OK && host.exported == 2 && mounted);
    reset();
    host.failures = host.accepted_keys = 9;
    assert(exchange(0, 1) == USB_NEXT && host.exported == 3 && !mounted);
    reset();
    host.failures = host.accepted_keys = 9;
    assert(exchange(1, 0) < 0 && host.exported == 1 && !mounted);
    reset();
    assert(exchange(1, 0) == USB_OK && mounted);
    reset();
    host.failures = 1;
    assert(exchange(0, 0) < 0 && host.exported == 1 && !mounted);
    reset();
    host.checker_error = 1;
    assert(exchange(0, 1) < 0 && !mounted && host.exported == 1);
    reset();
    host.read_error = 1;
    assert(exchange(0, 1) < 0 && !host.checks);
    reset();
    host.close_error = 1;
    assert(exchange(0, 1) < 0 && !host.checks);
    reset();
    host.busy = 1;
    assert(exchange(0, 1) < 0 && !host.exported);
    reset();
    host.bad_lun = 1;
    assert(exchange(0, 1) < 0 && !host.exported);
    reset();
    host.bad_controller = 1;
    assert(exchange(0, 1) < 0 && !host.exported);
    reset();
    mounted = 1;
    assert(exchange(0, 1) < 0 && !host.exported);
    puts("17 synthetic USB scenarios passed");
    return 0;
}
