/* Local filesystem and format checks for the experimental application store. */
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../mods/app_manager/app_store.h"
int main(int argc,char **argv) {
    assert(argc==2); int r=open(argv[1],O_DIRECTORY|O_RDONLY);assert(r>=0);
    const char *stage=".stage-00000000000000000000000000000001";
    assert(stage_id(stage) && !valid_id(stage) && valid_id("demo_hud"));
    assert(mkdirat(r,stage,0700)==0);int d=appdir(r,stage);assert(d>=0);
    int b=safe_file(d,"bin",O_CREAT|O_RDWR);assert(b>=0);
    Elf64_Ehdr h={0};memcpy(h.e_ident,ELFMAG,4);h.e_ident[EI_CLASS]=ELFCLASS64;h.e_ident[EI_DATA]=ELFDATA2LSB;
    h.e_ident[EI_VERSION]=h.e_version=EV_CURRENT;h.e_type=ET_EXEC;h.e_machine=EM_AARCH64;h.e_entry=0x10000;
    h.e_ehsize=sizeof h;h.e_phnum=1;h.e_phentsize=sizeof(Elf64_Phdr);h.e_phoff=sizeof h;
    Elf64_Phdr ph={.p_type=PT_LOAD,.p_vaddr=0x10000,.p_filesz=sizeof h,.p_memsz=sizeof h,.p_flags=PF_X};
    assert(write(b,&h,sizeof h)==sizeof h && !arm_elf(b));assert(write(b,&ph,sizeof ph)==sizeof ph && arm_elf(b));
    h.e_machine=EM_X86_64;assert(pwrite(b,&h,sizeof h,0)==sizeof h && !arm_elf(b));h.e_machine=EM_AARCH64;
    assert(pwrite(b,&h,sizeof h,0)==sizeof h);close(b);
    int m=safe_file(d,"app.json",O_CREAT|O_WRONLY);assert(m>=0 && write(m,"{}",2)==2);close(m);close(d);
    assert(publish_dir(r,stage,"demo")==0);assert(drop_dir(r,"demo")==0);close(r);return 0;
}
