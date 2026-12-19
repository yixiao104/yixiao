#include <jni.h>
#include <sys/types.h>
#include <zygisk.hpp>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <android/log.h>

using namespace zygisk;

static void read_cmdline(char* out, size_t size) {
    out[0] = 0;
    FILE* f = fopen("/proc/self/cmdline", "r");
    if (!f) return;
    size_t n = fread(out, 1, size - 1, f);
    fclose(f);
    out[n] = 0;
    for (size_t i = 0; i < n; i++) {
        if (out[i] == '\0') { out[i] = ' '; break; }
    }
}

static void log_io(int uid) {
    char name[256];
    read_cmdline(name, sizeof(name));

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
        "HideLspIo",
        "pid=%d uid=%d name=%s syscr=%ld syscw=%ld",
        getpid(), uid, name, syscr, syscw
    );
}

class HideIoModule : public ModuleBase {
public:
    void onLoad(Api* api, JNIEnv* env) override {}

    void postAppSpecialize(const AppSpecializeArgs* args) override {
        if (!args) return;
        log_io(args->uid);
    }
};

REGISTER_ZYGISK_MODULE(HideIoModule)
