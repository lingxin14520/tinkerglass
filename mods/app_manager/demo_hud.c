/*
 * demo_hud — Standalone native ARM64 ELF demo app for G3 App Manager verification.
 * Displays live battery, temperature, uptime, RAM, storage, and 5-way joystick test
 * using tg_ui (iOS Clean White theme). Press BACK to exit cleanly.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "tg_ui.h"
#include "tgc.h"

static int read_int_file(const char *path, int *out)
{
    char b[64];
    if (tgc_read(path, b, sizeof b) <= 0) return -1;
    *out = atoi(b);
    return 0;
}

static void read_battery(char *out, size_t n)
{
    int soc = -1, temp = 0, mv = 0;
    const char *socs[] = { "/sys/class/power_supply/battery/capacity", "/sys/class/power_supply/BAT0/capacity" };
    const char *temps[] = { "/sys/class/power_supply/battery/temp", "/sys/class/power_supply/BAT0/temp" };
    const char *volts[] = { "/sys/class/power_supply/battery/voltage_now", "/sys/class/power_supply/BAT0/voltage_now" };
    for (size_t i = 0; i < 2 && soc < 0; i++) read_int_file(socs[i], &soc);
    for (size_t i = 0; i < 2 && temp == 0; i++) read_int_file(temps[i], &temp);
    for (size_t i = 0; i < 2 && mv == 0; i++) read_int_file(volts[i], &mv);
    if (soc >= 0) {
        snprintf(out, n, "%d%%  ·  %.1f °C  ·  %.2f V", soc, temp / 10.0, mv > 10000 ? mv / 1000000.0 : mv / 1000.0);
    } else {
        snprintf(out, n, "已运行（演示环境）");
    }
}

static void read_mem(char *out, size_t n)
{
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) { snprintf(out, n, "未知"); return; }
    long total = 0, avail = 0;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "MemTotal:", 9)) total = atol(line + 9);
        else if (!strncmp(line, "MemAvailable:", 13)) avail = atol(line + 13);
    }
    fclose(f);
    if (total > 0) snprintf(out, n, "已用 %ld MB / 共 %ld MB", (total - avail) / 1024, total / 1024);
    else snprintf(out, n, "未知");
}

static void read_uptime(char *out, size_t n)
{
    char b[128];
    if (tgc_read("/proc/uptime", b, sizeof b) <= 0) { snprintf(out, n, "未知"); return; }
    long s = atol(b);
    snprintf(out, n, "%ld 时 %ld 分 %ld 秒", s / 3600, (s % 3600) / 60, s % 60);
}

static void read_disk(char *out, size_t n)
{
    struct statvfs st;
    if (statvfs("/data", &st) != 0) { snprintf(out, n, "未知"); return; }
    unsigned long long free_mb = ((unsigned long long)st.f_bavail * st.f_frsize) >> 20;
    unsigned long long tot_mb = ((unsigned long long)st.f_blocks * st.f_frsize) >> 20;
    snprintf(out, n, "剩余 %llu MB / 共 %llu MB", free_mb, tot_mb);
}

int main(void)
{
    printf("demo_hud: started\n");
    fflush(stdout);

    tg_ui *ui = tg_ui_open_popup("demo_hud");
    if (!ui) return 1;

    const char *last_key = "等待按键（拨动五向摇杆测试）";
    int sel = 0;

    for (;;) {
        char bat[96], mem[96], up[96], disk[96];
        read_battery(bat, sizeof bat);
        read_mem(mem, sizeof mem);
        read_uptime(up, sizeof up);
        read_disk(disk, sizeof disk);

        tg_ui_tab tab = { .label = "仪表盘", .icon = TG_ICON_HOME, .dot = TG_UI_DOT_GREEN };
        tg_ui_item items[] = {
            { .label = "电池与温度", .value = bat, .kind = TG_ITEM_LIVE, .dot = TG_UI_DOT_GREEN },
            { .label = "运行内存", .value = mem, .kind = TG_ITEM_LIVE, .dot = TG_UI_DOT_BLUE },
            { .label = "数据存储 (/data)", .value = disk, .kind = TG_ITEM_LIVE, .dot = TG_UI_DOT_BLUE },
            { .label = "开机时长", .value = up, .kind = TG_ITEM_LIVE, .dot = TG_UI_DOT_GREY },
            { .label = "摇杆 / 穿越摇杆按键回显", .value = last_key, .kind = TG_ITEM_ACTION, .dot = TG_UI_DOT_AMBER },
        };
        tg_ui_screen sc = {
            .tabs = &tab, .ntabs = 1, .tab = 0, .focus = 1, .dim_rail = 1,
            .head = { .title = "G3 硬件实时仪表盘", .status = "原生 ARM64 ELF 演示应用 · 每秒刷新" },
            .items = items, .n = 5, .sel = sel,
            .hint = "任意方向键 测试  ·  返回 退出回应用管理器",
        };
        tg_ui_pane(ui, &sc);
        tg_ui_present(ui);

        int k = tg_ui_key(ui, 1000);
        if (tg_ui_close_clicked(ui, k)) break;
        if (k == TG_UI_EXIT || k == TG_UI_BACK) break;
        if (k == TG_UI_UP) last_key = "上 (UP)";
        else if (k == TG_UI_DOWN) last_key = "下 (DOWN)";
        else if (k == TG_UI_LEFT) last_key = "左 (LEFT)";
        else if (k == TG_UI_RIGHT) last_key = "右 (RIGHT)";
        else if (k == TG_UI_OK) last_key = "确定 (OK)";
    }

    tg_ui_close(ui);
    printf("demo_hud: exited cleanly\n");
    return 0;
}
