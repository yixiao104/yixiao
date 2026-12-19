#include <jni.h>
#include <sys/types.h>
#include <zygisk.hpp>
#include <shadowhook.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <mutex>
#include <vector>
#include <android/log.h>

using namespace zygisk;

static JavaVM* g_vm = nullptr;

static int (*orig_openat)(int, const char*, int, ...) = nullptr;
static int (*orig_open)(const char*, int, ...) = nullptr;
static int (*orig_open_2)(const char*, int) = nullptr;
static int (*orig_openat_2)(int, const char*, int) = nullptr;
static ssize_t (*orig_read)(int, void*, size_t) = nullptr;
static ssize_t (*orig_pread)(int, void*, size_t, off_t) = nullptr;
static ssize_t (*orig_pread64)(int, void*, size_t, off_t) = nullptr;
static ssize_t (*orig_read_chk)(int, void*, size_t, size_t) = nullptr;
static ssize_t (*orig_pread64_chk)(int, void*, size_t, off_t, size_t) = nullptr;
static FILE* (*orig_fopen)(const char*, const char*) = nullptr;
static FILE* (*orig_fopen64)(const char*, const char*) = nullptr;
static size_t (*orig_fread)(void*, size_t, size_t, FILE*) = nullptr;
static char* (*orig_fgets)(char*, int, FILE*) = nullptr;

static std::mutex g_mutex;
static std::vector<int> g_io_fds;
static std::vector<FILE*> g_io_files;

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

static void add_io_file(FILE* f) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_io_files.push_back(f);
}

static bool is_io_file(FILE* f) {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (FILE* x : g_io_files) if (x == f) return true;
    return false;
}

static char* find_bytes(char* buf, size_t len, const char* needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0 || nlen > len) return nullptr;
    for (size_t i = 0; i + nlen <= len; i++) {
        if (memcmp(buf + i, needle, nlen) == 0) return buf + i;
    }
    return nullptr;
}

static void adjust_field(char* buf, size_t len, const char* field, long delta) {
    char* p = find_bytes(buf, len, field);
    if (!p) return;
    size_t remaining = len - (size_t)(p - buf);
    char* line_end = nullptr;
    for (size_t i = 0; i < remaining; i++) {
        if (p[i] == '\n') { line_end = p + i; break; }
    }
    if (!line_end) return;

    char* num = p + strlen(field);
    while (num < line_end && (*num == ' ' || *num == '\t')) num++;
    long val = strtol(num, nullptr, 10);
    long newval = val - delta;
    if (newval < 0) newval = 0;

    char new_line[64];
    int n = snprintf(new_line, sizeof(new_line), "%s %ld", field, newval);
    if (n <= 0) return;

    size_t old_len = (size_t)(line_end - p);
    if ((size_t)n > old_len) n = (int)old_len;
    memcpy(p, new_line, (size_t)n);
    if ((size_t)n < old_len) memset(p + n, ' ', old_len - (size_t)n);
}

static void fake_io(char* buf, size_t len) {
    adjust_field(buf, len, "syscr:", 64);
    adjust_field(buf, len, "syscw:", 64);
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

int hook_open_2(const char* pathname, int flags) {
    int fd = orig_open_2(pathname, flags);
    if (fd >= 0 && is_io_path(pathname)) add_io_fd(fd);
    return fd;
}

int hook_openat_2(int dirfd, const char* pathname, int flags) {
    int fd = orig_openat_2(dirfd, pathname, flags);
    if (fd >= 0 && is_io_path(pathname)) add_io_fd(fd);
    return fd;
}

ssize_t hook_read(int fd, void* buf, size_t count) {
    ssize_t ret = orig_read(fd, buf, count);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf, (size_t)ret);
    return ret;
}

ssize_t hook_pread(int fd, void* buf, size_t count, off_t offset) {
    ssize_t ret = orig_pread(fd, buf, count, offset);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf, (size_t)ret);
    return ret;
}

ssize_t hook_pread64(int fd, void* buf, size_t count, off_t offset) {
    ssize_t ret = orig_pread64(fd, buf, count, offset);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf, (size_t)ret);
    return ret;
}

ssize_t hook_read_chk(int fd, void* buf, size_t count, size_t buf_size) {
    ssize_t ret = orig_read_chk(fd, buf, count, buf_size);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf, (size_t)ret);
    return ret;
}

ssize_t hook_pread64_chk(int fd, void* buf, size_t count, off_t offset, size_t buf_size) {
    ssize_t ret = orig_pread64_chk(fd, buf, count, offset, buf_size);
    if (ret > 0 && is_io_fd(fd)) fake_io((char*)buf, (size_t)ret);
    return ret;
}

FILE* hook_fopen(const char* path, const char* mode) {
    FILE* f = orig_fopen(path, mode);
    if (f && is_io_path(path)) add_io_file(f);
    return f;
}

FILE* hook_fopen64(const char* path, const char* mode) {
    FILE* f = orig_fopen64(path, mode);
    if (f && is_io_path(path)) add_io_file(f);
    return f;
}

size_t hook_fread(void* ptr, size_t size, size_t nmemb, FILE* stream) {
    size_t ret = orig_fread(ptr, size, nmemb, stream);
    if (ret > 0 && stream && (is_io_file(stream) || is_io_fd(fileno(stream)))) {
        fake_io((char*)ptr, ret * size);
    }
    return ret;
}

char* hook_fgets(char* s, int size, FILE* stream) {
    char* ret = orig_fgets(s, size, stream);
    if (ret && stream && (is_io_file(stream) || is_io_fd(fileno(stream)))) {
        fake_io(ret, strlen(ret));
    }
    return ret;
}

template <typename T>
static void hook_func(const char* name, T& orig, void* replacement) {
    if (!orig) return;
    void* trampoline = nullptr;
    if (shadowhook_hook_func_addr((void*)orig, replacement, &trampoline) == nullptr) {
        __android_log_print(ANDROID_LOG_INFO, "HideLspIo", "hook %s failed", name);
        return;
    }
    orig = (T)trampoline;
    __android_log_print(ANDROID_LOG_INFO, "HideLspIo", "hook %s ok", name);
}

static void install_hooks() {
    if (orig_read) return;

    int init = shadowhook_init(SHADOWHOOK_MODE_MULTI, false);
    __android_log_print(ANDROID_LOG_INFO, "HideLspIo", "init=%d", init);

    void* libc = dlopen("libc.so", RTLD_NOW);
    if (!libc) return;

    orig_openat      = (int(*)(int,const char*,int,...))dlsym(libc, "openat");
    orig_open        = (int(*)(const char*,int,...))dlsym(libc, "open");
    orig_open_2      = (int(*)(const char*,int))dlsym(libc, "__open_2");
    orig_openat_2    = (int(*)(int,const char*,int))dlsym(libc, "__openat_2");
    orig_read        = (ssize_t(*)(int,void*,size_t))dlsym(libc, "read");
    orig_pread       = (ssize_t(*)(int,void*,size_t,off_t))dlsym(libc, "pread");
    orig_pread64     = (ssize_t(*)(int,void*,size_t,off_t))dlsym(libc, "pread64");
    orig_read_chk    = (ssize_t(*)(int,void*,size_t,size_t))dlsym(libc, "__read_chk");
    orig_pread64_chk = (ssize_t(*)(int,void*,size_t,off_t,size_t))dlsym(libc, "__pread64_chk");
    orig_fopen       = (FILE*(*)(const char*,const char*))dlsym(libc, "fopen");
    orig_fopen64     = (FILE*(*)(const char*,const char*))dlsym(libc, "fopen64");
    orig_fread       = (size_t(*)(void*,size_t,size_t,FILE*))dlsym(libc, "fread");
    orig_fgets       = (char*(*)(char*,int,FILE*))dlsym(libc, "fgets");

    void* a_open = (void*)orig_open;
    void* a_open_2 = (void*)orig_open_2;
    void* a_openat = (void*)orig_openat;
    void* a_openat_2 = (void*)orig_openat_2;
    void* a_fopen = (void*)orig_fopen;
    void* a_fopen64 = (void*)orig_fopen64;
    void* a_pread = (void*)orig_pread;
    void* a_pread64 = (void*)orig_pread64;

    hook_func("open", orig_open, (void*)hook_open);
    if (a_open_2 && a_open_2 != a_open) hook_func("__open_2", orig_open_2, (void*)hook_open_2);
    hook_func("openat", orig_openat, (void*)hook_openat);
    if (a_openat_2 && a_openat_2 != a_openat) hook_func("__openat_2", orig_openat_2, (void*)hook_openat_2);
    hook_func("read", orig_read, (void*)hook_read);
    hook_func("pread", orig_pread, (void*)hook_pread);
    if (a_pread64 && a_pread64 != a_pread) hook_func("pread64", orig_pread64, (void*)hook_pread64);
    hook_func("__read_chk", orig_read_chk, (void*)hook_read_chk);
    hook_func("__pread64_chk", orig_pread64_chk, (void*)hook_pread64_chk);
    hook_func("fopen", orig_fopen, (void*)hook_fopen);
    if (a_fopen64 && a_fopen64 != a_fopen) hook_func("fopen64", orig_fopen64, (void*)hook_fopen64);
    hook_func("fread", orig_fread, (void*)hook_fread);
    hook_func("fgets", orig_fgets, (void*)hook_fgets);
}

class HideIoModule : public ModuleBase {
public:
    void onLoad(Api* api, JNIEnv* env) override {
        if (env) env->GetJavaVM(&g_vm);
    }

    void postAppSpecialize(const AppSpecializeArgs* args) override {
        if (!args || !args->nice_name) return;

        if (!g_vm) {
            JavaVM* vms[1];
            jsize n = 0;
            if (JNI_GetCreatedJavaVMs(vms, 1, &n) != JNI_OK || n < 1) return;
            g_vm = vms[0];
        }

        JNIEnv* env = nullptr;
        if (g_vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) return;

        const char* name = env->GetStringUTFChars(args->nice_name, nullptr);
        if (!name) return;

        const char* pkg = "com.chunqiunativecheck";
        size_t len = strlen(pkg);
        bool match = strncmp(name, pkg, len) == 0 && (name[len] == '\0' || name[len] == ':');

        env->ReleaseStringUTFChars(args->nice_name, name);

        if (!match) return;
        install_hooks();
    }
};

REGISTER_ZYGISK_MODULE(HideIoModule)
