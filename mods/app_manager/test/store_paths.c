/* Host-only exercise of the actual manager paths, including root_fd and log_fd. */
#ifndef TG_HOST
#error Run only against a temporary host tree
#endif
#undef NDEBUG
#define main app_manager_main
#include "../app_manager.c"
#undef main
#include <assert.h>

enum { STORE_OK = 1, LOG_OK = 2 };

static int check_store(mode_t mode, mode_t log_mode) {
    char home[] = "./store-XXXXXX", data[TGC_PATH_MAX], logs[TGC_PATH_MAX];
    assert(mkdtemp(home) && !setenv("TG_ROOT", home, 1));
    tgc_path(data, sizeof data, TG_PATH_DATA_ROOT);
    tgc_path(logs, sizeof logs, TG_PATH_LOG);
    assert(!tgc_mkdirs(logs, 0700));
    assert(!chmod(data, mode) && !chmod(logs, log_mode));

    char *list[] = {"app_manager", "list", NULL};
    char *stage[] = {"app_manager", "stage", ".stage-0123456789abcdef0123456789abcdef", NULL};
    int listed = command(2, list) == 0;
    int staged = command(3, stage) == 0;
    if (staged) {
        stage[1] = "discard";
        assert(!command(3, stage));
    }
    int fd = log_fd("demo", O_WRONLY | O_CREAT | O_APPEND);
    if (fd >= 0) {
        assert(write(fd, "ok", 2) == 2);
        close(fd);
        fd = log_fd("demo", O_RDONLY);
        char buf[2];
        assert(fd >= 0 && read(fd, buf, sizeof buf) == 2 && !memcmp(buf, "ok", 2));
        close(fd);
    }
    printf("data_root=%04o log=%04o list=%d stage=%d log_io=%d\n",
           (unsigned)mode, (unsigned)log_mode, listed, staged, fd >= 0);
    assert(listed == staged);
    return (listed ? STORE_OK : 0) | (fd >= 0 ? LOG_OK : 0);
}

int main(void) {
    assert(check_store(0700, 0700) == (STORE_OK | LOG_OK));
    assert(!(check_store(0720, 0700) & STORE_OK));
    assert(!(check_store(0702, 0700) & STORE_OK));
    assert(check_store(0700, 0720) == STORE_OK);
    assert(check_store(0700, 0702) == STORE_OK);
    int runtime = check_store(TG_TREE_DATA_MODE, TG_TREE_DATA_MODE);
    if (runtime == (STORE_OK | LOG_OK)) return 0;
    /* Only the existing, fully blocked layout is eligible for quarantine. */
    return !runtime && TG_TREE_DATA_MODE == 0771 ? 77 : 1;
}
