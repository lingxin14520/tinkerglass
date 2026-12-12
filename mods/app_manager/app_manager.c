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

#include "app_store.h"

static int root_fd(void) {
    char base[TGC_PATH_MAX]; tgc_path(base,sizeof base,"/data/tinkerglass");
    int parent=open(base,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(parent<0) return -1;
    struct stat st;
    if(fstat(parent,&st)<0 || (st.st_uid!=0 && st.st_uid!=geteuid()) || (st.st_mode&0022)){
        close(parent);return -1;
    }
    if(mkdirat(parent,"apps",0700)<0 && errno!=EEXIST){ close(parent);return -1; }
    int root=appdir(parent,"apps");close(parent);return root;
}
static void scan_apps(void) {
    g_napps=0; int root=root_fd(); if(root<0)return;
    DIR *d=fdopendir(root);if(!d){close(root);return;}
    struct dirent *de;
    while((de=readdir(d)) && g_napps<MAX_ELF_APPS) {
        if(!valid_id(de->d_name))continue;
        int dir=appdir(root,de->d_name);if(dir<0)continue;
        char buf[2048];int n=metadata(dir,buf,sizeof buf), bin=safe_file(dir,"bin",O_RDONLY);
        int ok=n>0 && arm_elf(bin);if(bin>=0)close(bin);close(dir);if(!ok)continue;
        elf_app_t *a=&g_apps[g_napps++];memset(a,0,sizeof *a);
        memcpy(a->id,de->d_name,strlen(de->d_name)+1);
        json_str(buf,"name",a->name,sizeof a->name);json_str(buf,"version",a->version,sizeof a->version);
        json_str(buf,"summary",a->summary,sizeof a->summary);
        if(!*a->name)strcpy(a->name,a->id);
    }
    closedir(d);
}
static int remove_app_dir(const char *id) {
    int root=root_fd();if(root<0)return -1;int rc=valid_id(id)?drop_dir(root,id):-1;close(root);return rc;
}
static int log_fd(const char *id,int flags) {
    char base[TGC_PATH_MAX],name[64];tgc_path(base,sizeof base,"/data/tinkerglass");
    int parent=open(base,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(parent<0)return -1;
    int dir=appdir(parent,"log");close(parent);if(dir<0)return -1;
    snprintf(name,sizeof name,"app-%s.log",id);int fd=safe_file(dir,name,flags);close(dir);return fd;
}
static int run_elf_app(const elf_app_t *a) {
    if(!valid_id(a->id))return -1;
    int root=root_fd();if(root<0)return -1;
    int dir=appdir(root,a->id);close(root);if(dir<0)return -1;
    int bin=safe_file(dir,"bin",O_RDONLY);close(dir);if(bin<0)return -1;
    if(!arm_elf(bin)){close(bin);return -1;}
    pid_t pid=fork();if(pid==0){
        int fd=log_fd(a->id,O_WRONLY|O_CREAT|O_APPEND);
        if(fd>=0){dup2(fd,1);dup2(fd,2);if(fd>2)close(fd);}
        char path[48];snprintf(path,sizeof path,"/proc/self/fd/%d",bin);
        char *args[]={(char*)a->id,NULL};execv(path,args);_exit(127);
    }
    close(bin);if(pid<0)return -1;
    int status;pid_t w;do{w=waitpid(pid,&status,0);}while(w<0 && errno==EINTR);
    return w==pid && WIFEXITED(status)?WEXITSTATUS(status):-1;
}
static int command(int argc,char **argv){
    int root=root_fd();if(root<0)return 1;int rc=-1;
    const char *op=argv[1],*id=argc>2?argv[2]:"";
    if(!strcmp(op,"list") && argc==2){scan_apps();for(int i=0;i<g_napps;i++)puts(g_apps[i].id);rc=0;}
    else if(argc==3 && valid_id(id)){
        if(!strcmp(op,"remove"))rc=drop_dir(root,id);
        if(!strcmp(op,"meta")){char buf[2048];int d=appdir(root,id);if(d>=0){if(metadata(d,buf,sizeof buf)>0){puts(buf);rc=0;}close(d);}}
        if(!strcmp(op,"log")){int fd=log_fd(id,O_RDONLY);if(fd>=0){struct stat st;if(!fstat(fd,&st)&&lseek(fd,st.st_size>16384?st.st_size-16384:0,SEEK_SET)>=0){char buf[16384];ssize_t n=read(fd,buf,sizeof buf);if(n>=0 && fwrite(buf,1,n,stdout)==(size_t)n)rc=0;}close(fd);}else if(errno==ENOENT)rc=0;}
    }
    if(argc>=3 && stage_id(id)){
        if(argc==3 && !strcmp(op,"stage"))rc=mkdirat(root,id,0700);
        if(argc==3 && !strcmp(op,"discard"))rc=drop_dir(root,id);
        if(argc==4 && !strcmp(op,"publish") && valid_id(argv[3]))rc=publish_dir(root,id,argv[3]);
    }
    close(root);if(rc)fprintf(stderr,"Application store operation failed\n");return rc?1:0;
}
int main(int argc,char **argv)
{
    if(argc>1)return command(argc,argv);
    scan_apps();

    tg_ui *ui = tg_ui_open_popup("app_manager");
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
        if (tg_ui_close_clicked(ui, k)) break;
        if (k == TG_UI_POINTER) {
            int area, index;
            if (tg_ui_pointer_target(ui, &area, &index) && area == 1 && index >= 0 && index < g_napps) {
                sel = index;
                k = TG_UI_OK;
            }
        }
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
                note_fail = remove_app_dir(g_apps[sel].id) != 0;
                scan_apps();
                note = note_fail ? "卸载失败，文件可能仍然存在" : "已卸载应用";
            }
        } else if (k == TG_UI_OK && g_napps > 0) {
            elf_app_t chosen = g_apps[sel];
            /* Hand display & input cleanly to the child ELF app */
            tg_ui_close(ui);
            int rc = run_elf_app(&chosen);
            ui = tg_ui_open_popup("app_manager");
            if (!ui) return 0;
            scan_apps();
            if (rc != 0) { note = "应用异常退出（可在电脑端查看日志）"; note_fail = 1; }
            else note = "已返回应用管理器";
        }
    }

    tg_ui_close(ui);
    return 0;
}
