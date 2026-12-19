#include <jni.h>
#include <sys/types.h>
#include <zygisk.hpp>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <android/log.h>

using namespace zygisk;

static bool read_cmdline(char* out, size_t size) {
    int fd = open("/proc/self/cmdline", O_RDONLY);
    if (fd < 0) return false;
    ssize_t n = read(fd, out, size - 1);
    close(fd);
    if (n <= 0) return false;
    out[n] = 0;
    for (ssize_t i = 0; i < n; i++) {
        if (out[i] == 0) { out[i] = ' '; break; }
    }
    return true;
}

static void log_io(const AppSpecializeArgs* args) {
    char name[256] = {0};
    if (!read_cmdline(name, sizeof(name))) return;
    if (!strstr(name, "chunqiunativecheck")) return;

    long syscr = -1;
    long syscw = -1;

    FILE* f = fopen("/proc/self/io", "r");
    if (f) {
        char buf[4096];
        size_t n = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        buf[n] = 0;

        char* p = strstr(buf, "syscr:");
        if (p) sscanf(p, "syscr: %ld", &syscr);

        p = strstr(buf, "syscw:");
        if (p) sscanf(p, "syscw: %ld", &syscw);
    }

    __android_log_print(
        ANDROID_LOG_INFO,
        "IOHelper",
        "pid=%d uid=%d name=%s syscr=%ld syscw=%ld",
        getpid(), args->uid, name, syscr, syscw
    );
}

class IoHelperModule : public ModuleBase {
public:
    void onLoad(Api* api, JNIEnv* env) override {}

    void postAppSpecialize(const AppSpecializeArgs* args) override {
        if (!args) return;
        log_io(args);
    }
};

REGISTER_ZYGISK_MODULE(IoHelperModule)
