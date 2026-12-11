/*
 * app_manager — G3 native ELF application manager built on tg_ui.
 * Scans /data/tinkerglass/apps/<id>/app.json, lets the user launch/exit/uninstall
 * standalone ARM64 ELF apps with the 5-way joystick or RC Motion 3, and redirects
 * each app's stdout/stderr to /data/tinkerglass/log/app-<id>.log for PC debugging.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "tg_ui.h"
#include "tgc.h"

#define MAX_ELF_APPS 48
#define APPS_DIR "/data/tinkerglass/apps"
#define DEMO_SRC "/vendor/tinkerglass/current/mods/app_manager/bin/demo_hud"

typedef struct {
    char id[64];
    char name[96];
    char version[32];
    char summary[160];
    char bin[256];
} elf_app_t;

static elf_app_t g_apps[MAX_ELF_APPS];
static int g_napps;

static void json_str(const char *json, const char *key, char *out, size_t n)
{
    out[0] = 0;
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return;
    p = strchr(p + strlen(pat), ':');
    if (!p) return;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < n) {
        if (*p == '\\' && p[1]) p++;
        out[i++] = *p++;
    }
    out[i] = 0;
}

static int copy_file(const char *src, const char *dst, mode_t mode)
{
    int in = open(src, O_RDONLY);
    if (in < 0) return -1;
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, mode);
    if (out < 0) { close(in); return -1; }
    char buf[8192];
    ssize_t r;
    int ok = 1;
    while ((r = read(in, buf, sizeof buf)) > 0) {
        if (write(out, buf, (size_t)r) != r) { ok = 0; break; }
    }
    close(in);
    close(out);
    if (!ok) { unlink(dst); return -1; }
    chmod(dst, mode);
    return 0;
}

/* Auto-seed the built-in real-device demo ELF app on first run */
static void seed_demo_app(void)
{
    char dir[TGC_PATH_MAX], meta[TGC_PATH_MAX], bin[TGC_PATH_MAX], src[TGC_PATH_MAX];
    tgc_path(dir, sizeof dir, APPS_DIR "/demo_hud");
    tgc_join(meta, sizeof meta, dir, "app.json");
    tgc_join(bin, sizeof bin, dir, "bin");
    tgc_path(src, sizeof src, DEMO_SRC);
    if (access(meta, F_OK) == 0 && access(bin, X_OK) == 0) return;
    if (access(src, R_OK) != 0) return;
    tgc_mkdirs(dir, 0755);
    if (copy_file(src, bin, 0755) != 0) return;
    const char *json =
        "{\n"
        "  \"id\": \"demo_hud\",\n"
        "  \"name\": \"G3 硬件实时仪表盘（演示应用）\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"summary\": \"实时查看电量、温度、内存、存储及摇杆按键测试\",\n"
        "  \"bin\": \"bin\"\n"
        "}\n";
    tgc_write_str(meta, json);
}

static void scan_apps(void)
{
    g_napps = 0;
    char root[TGC_PATH_MAX];
    tgc_path(root, sizeof root, APPS_DIR);
    tgc_mkdirs(root, 0755);
    DIR *d = opendir(root);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_napps < MAX_ELF_APPS) {
        if (de->d_name[0] == '.') continue;
        char appdir[TGC_PATH_MAX], meta[TGC_PATH_MAX], buf[2048];
        tgc_join(appdir, sizeof appdir, root, de->d_name);
        tgc_join(meta, sizeof meta, appdir, "app.json");
        long n = tgc_read(meta, buf, sizeof buf - 1);
        if (n <= 0) continue;
        buf[n] = 0;
        elf_app_t *a = &g_apps[g_napps];
        memset(a, 0, sizeof *a);
        snprintf(a->id, sizeof a->id, "%s", de->d_name);
        json_str(buf, "name", a->name, sizeof a->name);
        json_str(buf, "version", a->version, sizeof a->version);
        json_str(buf, "summary", a->summary, sizeof a->summary);
        char relbin[128];
        json_str(buf, "bin", relbin, sizeof relbin);
        if (!*relbin) snprintf(relbin, sizeof relbin, "bin");
        if (!*a->name) snprintf(a->name, sizeof a->name, "%s", a->id);
        if (!*a->version) snprintf(a->version, sizeof a->version, "1.0");
        tgc_join(a->bin, sizeof a->bin, appdir, relbin);
        if (access(a->bin, X_OK) != 0) chmod(a->bin, 0755);
        if (access(a->bin, X_OK) == 0) g_napps++;
    }
    closedir(d);
}

static void remove_app_dir(const char *id)
{
    char root[TGC_PATH_MAX], dir[TGC_PATH_MAX];
    tgc_path(root, sizeof root, APPS_DIR);
    tgc_join(dir, sizeof dir, root, id);
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            char p[TGC_PATH_MAX];
            tgc_join(p, sizeof p, dir, de->d_name);
            unlink(p);
        }
        closedir(d);
    }
    rmdir(dir);
}

static int run_elf_app(const elf_app_t *a)
{
    char logdir[TGC_PATH_MAX], logpath[TGC_PATH_MAX], logname[96];
    tgc_path(logdir, sizeof logdir, TG_PATH_LOG);
    tgc_mkdirs(logdir, 0755);
    snprintf(logname, sizeof logname, "app-%s.log", a->id);
    tgc_join(logpath, sizeof logpath, logdir, logname);

    tgc_log('I', "app_manager", "launch %s (%s)", a->id, a->bin);
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        int fd = open(logpath, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd >= 0) {
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            if (fd > 2) close(fd);
        }
        char *argv[] = { (char *)a->bin, NULL };
        execv(a->bin, argv);
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    tgc_log('I', "app_manager", "exit %s status=%d", a->id, WIFEXITED(status) ? WEXITSTATUS(status) : -1);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int main(void)
{
    seed_demo_app();
    scan_apps();

    tg_ui *ui = tg_ui_open("app_manager");
    if (!ui) return 1;

    int sel = 0;
    const char *note = NULL;
    int note_fail = 0;

    for (;;) {
        if (sel >= g_napps) sel = g_napps > 0 ? g_napps - 1 : 0;
        static char details[MAX_ELF_APPS][220], count_s[16], status_s[64];
        static tg_ui_item items[MAX_ELF_APPS + 1];
        snprintf(count_s, sizeof count_s, "%d", g_napps);
        snprintf(status_s, sizeof status_s, "共 %d 个原生 ELF 应用 · 电脑端可安装/更新", g_napps);

        tg_ui_tab tab = { .label = "应用列表", .icon = TG_ICON_APPS, .value = g_napps ? count_s : NULL };
        int n = 0;
        if (g_napps == 0) {
            items[n++] = (tg_ui_item){ .label = "暂无已安装的 ELF 应用（请在电脑控制台上传安装）", .kind = TG_ITEM_NOTE };
        } else {
            for (int i = 0; i < g_napps; i++) {
                snprintf(details[i], sizeof details[i], "v%s  ·  %s",
                         g_apps[i].version, *g_apps[i].summary ? g_apps[i].summary : g_apps[i].id);
                items[n++] = (tg_ui_item){
                    .label = g_apps[i].name,
                    .detail = details[i],
                    .kind = TG_ITEM_ACTION,
                    .dot = TG_UI_DOT_BLUE,
                    .tag = "启动",
                };
            }
        }
        tg_ui_screen sc = {
            .tabs = &tab, .ntabs = 1, .tab = 0, .focus = 1, .dim_rail = 1,
            .head = { .title = "G3 应用管理器", .status = status_s, .note = note, .note_failed = note_fail },
            .items = items, .n = n, .sel = sel,
            .hint = "确定 启动  ·  右 卸载  ·  返回 退出",
        };
        tg_ui_pane(ui, &sc);
        tg_ui_present(ui);

        int k = tg_ui_key(ui, -1);
        note = NULL;
        note_fail = 0;
        if (k == TG_UI_EXIT || k == TG_UI_BACK) break;
        if (k == TG_UI_UP && sel > 0) sel--;
        else if (k == TG_UI_DOWN && sel + 1 < g_napps) sel++;
        else if (k == TG_UI_RIGHT && g_napps > 0) {
            char q[160];
            snprintf(q, sizeof q, "确定卸载「%s」？", g_apps[sel].name);
            int ans = tg_ui_dialog(ui, q, "将删除 /data/tinkerglass/apps 下的该应用文件，可随时从电脑端重新安装。", "卸载", "取消", 1);
            if (ans == 1) {
                remove_app_dir(g_apps[sel].id);
                scan_apps();
                note = "已卸载应用";
            }
        } else if (k == TG_UI_OK && g_napps > 0) {
            elf_app_t chosen = g_apps[sel];
            /* Hand display & input cleanly to the child ELF app */
            tg_ui_close(ui);
            int rc = run_elf_app(&chosen);
            ui = tg_ui_open("app_manager");
            if (!ui) return 0;
            scan_apps();
            if (rc != 0) { note = "应用异常退出（可在电脑端查看日志）"; note_fail = 1; }
            else note = "已返回应用管理器";
        }
    }

    tg_ui_close(ui);
    return 0;
}
