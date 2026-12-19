#include <jni.h>
#include <sys/types.h>
#include <zygisk.hpp>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <android/log.h>

using namespace zygisk;

static JavaVM* g_vm = nullptr;

static bool read_cmdline_contains(const char* needle) {
    int fd = open("/proc/self/cmdline", O_RDONLY);
    if (fd < 0) return false;
    char buf[512];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return false;
    buf[n] = 0;
    return strstr(buf, needle) != nullptr;
}

static bool is_target_package(JNIEnv* env, const AppSpecializeArgs* args) {
    const char* pkg = "com.chunqiunativecheck";

    if (env && args && args->nice_name) {
        const char* name = env->GetStringUTFChars(args->nice_name, nullptr);
        if (name) {
            bool match = strstr(name, pkg) != nullptr;
            env->ReleaseStringUTFChars(args->nice_name, name);
            if (match) return true;
        }
    }
    return read_cmdline_contains(pkg);
}

static void pad_syscalls(int n) {
    int fd = open("/dev/null", O_RDWR);
    if (fd < 0) return;
    char c;
    for (int i = 0; i < n; i++) read(fd, &c, 1);
    for (int i = 0; i < n; i++) write(fd, "x", 1);
    close(fd);
}

class IoHelperModule : public ModuleBase {
public:
    void onLoad(Api* api, JNIEnv* env) override {
        if (env) env->GetJavaVM(&g_vm);
    }

    void postAppSpecialize(const AppSpecializeArgs* args) override {
        if (!args) return;

        int uid = args->uid;
        int appid = uid % 100000;

        if (appid < 90000 || appid > 99999) return;

        JNIEnv* env = nullptr;
        if (g_vm) g_vm->GetEnv((void**)&env, JNI_VERSION_1_6);

        if (!is_target_package(env, args)) return;

        pad_syscalls(128);
        __android_log_print(ANDROID_LOG_INFO, "IOHelper", "isolated padded uid=%d", uid);
    }
};

REGISTER_ZYGISK_MODULE(IoHelperModule)
