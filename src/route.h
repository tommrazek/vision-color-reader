/* One child and one fresh channel per launch. Exit 88 alone is ambiguous. */
enum action { FAILED, STOP, REBOOT, RELAUNCH, EXPORT, DISPLAY_LOST };
static enum action route(int ready, int code, int intent) {
    if (!ready) return FAILED;
    if (code == 88) {
        if (intent == 'B') return REBOOT;
        if (intent == 'P') return STOP;
        return FAILED;
    }
    if (intent) return FAILED;
    switch (code) {
        case 0: return STOP;
        case 85: return RELAUNCH;
        case 86: return EXPORT;
        default: return FAILED;
    }
}
