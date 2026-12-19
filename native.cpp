#include <jni.h>
#include <sys/types.h>
#include <zygisk.hpp>
#include <shadowhook.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <dlfcn.h>
#include <mutex>
#include <vector>

using namespace zygisk;

static int (*orig_openat)(int, const char*, int, ...) = nullptr;
static int (*orig_open)(const char*, int, ...) = nullptr;
static ssize_t (*orig_read)(int, void*, size_t) = nullptr;
static ssize_t (*orig_pread64)(int, void*, size_t, off_t) = nullptr;

static std::mutex g_mutex;
static std::vector<int> g_io_fds;

static bool is_io_path(const char* path) {
    if (!path) return false;
    return strcmp(path, "/proc/self/io") == 0 ||
           strcmp(path, "/proc/thread-self/io") == 0 ||
           strstr(path, "/proc/self/io") != nullptr ||
           strstr(path, "/proc/thread-self/io") != nullptr;
}

static void add_io_fd(int fd) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_io_fds.push_back(fd);
}

static bool is_io_fd(int fd) {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (int x : g_io_fds) if (x == fd) return true;
    return false;
}

static void replace_field(char* buf, const char* field, const char* value) {
    char* p = strstr(buf, field);
    if (!p) return;
    char* line_end = strchr(p, '\n');
    if (!line_end) return;
    size_t old_len = (size_t)(line_end - p);
    char new_line[64];
    int n = snprintf(new_line, sizeof(new_line), "%s %s", field, value);
    if (n <= 0) return;
    if ((size_t)n > old_len) n = (int)old_len;
    memcpy(p, new_line, (size_t)n);
    if ((size_t)n < old_len) memset(p + n, ' ', old_len - (size_t)n);
}

static void fake_io(char* buf) {
    replace_field(buf, "syscr:", "1");
    replace_field(buf, "syscw:", "1");
}

int hook_openat(int dirfd, const char* pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap);
    }
    int fd = orig_openat(dirfd, pathname, flags, mode);
    if (fd >= 0 && is_io_path(pathname)) add_io_fd(fd);
    return fd;
}

int hook_open(const char* pathname, int flags, ...) {
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap);
    }
    int fd = orig_open(pathname, flags, mode);
    if (fd >= 0 && is_io_path(pathname)) add_io_fd(fd);
    return fd;
}

ssize_t hook_read(int fd, void* buf, size_t count) {
    ssize_t ret = orig_read(fd, buf, count);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf);
    return ret;
}

ssize_t hook_pread64(int fd, void* buf, size_t count, off_t offset) {
    ssize_t ret = orig_pread64(fd, buf, count, offset);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf);
    return ret;
}

template <typename T>
static void hook_func(T& orig, void* replacement) {
    void* trampoline = nullptr;
    if (shadowhook_hook_func_addr((void*)orig, replacement, &trampoline) == nullptr) return;
    orig = (T)trampoline;
}

static void install_hooks() {
    if (orig_read) return;

    shadowhook_init(SHADOWHOOK_MODE_MULTI, false);

    void* libc = dlopen("libc.so", RTLD_NOW);
    if (!libc) return;

    orig_openat  = (int(*)(int,const char*,int,...))dlsym(libc, "openat");
    orig_open    = (int(*)(const char*,int,...))dlsym(libc, "open");
    orig_read    = (ssize_t(*)(int,void*,size_t))dlsym(libc, "read");
    orig_pread64 = (ssize_t(*)(int,void*,size_t,off_t))dlsym(libc, "pread64");

    if (orig_openat)  hook_func(orig_openat,  (void*)hook_openat);
    if (orig_open)    hook_func(orig_open,    (void*)hook_open);
    if (orig_read)    hook_func(orig_read,    (void*)hook_read);
    if (orig_pread64) hook_func(orig_pread64, (void*)hook_pread64);
}

class HideIoModule : public ModuleBase {
public:
    void onLoad(Api* api, JNIEnv* env) override {}
    void postAppSpecialize(const AppSpecializeArgs* args) override {
        install_hooks();
    }
};

REGISTER_ZYGISK_MODULE(HideIoModule)
