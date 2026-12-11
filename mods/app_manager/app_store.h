/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include <elf.h>
#include <stdint.h>
#include <sys/syscall.h>

static int valid_id(const char *id) {
    size_t n=strlen(id);return n>0 && n<=48 && strspn(id,"abcdefghijklmnopqrstuvwxyz0123456789_-")==n;
}
static int stage_id(const char *id){
    return strlen(id)==39 && !strncmp(id,".stage-",7) && strspn(id+7,"0123456789abcdef")==32;
}
static int appdir(int parent,const char *name){
    int fd=openat(parent,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    if(fd>=0 && (fstat(fd,&st)<0 || (st.st_uid!=0 && st.st_uid!=geteuid()) || (st.st_mode&0022))){
        close(fd);errno=EACCES;return -1;
    }
    return fd;
}
static int safe_file(int dir,const char *name,int flags){
    int fd=openat(dir,name,flags|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    if(fd<0)return -1;
    struct stat st;
    if(fstat(fd,&st)<0 || !S_ISREG(st.st_mode) || st.st_nlink!=1 || (st.st_uid!=0 && st.st_uid!=geteuid()) || (st.st_mode&0022)){close(fd);errno=EINVAL;return -1;}
    return fd;
}
static int metadata(int dir,char *buf,size_t cap){
    int fd=safe_file(dir,"app.json",O_RDONLY);if(fd<0)return -1;
    struct stat st;ssize_t n=-1;
    if(fstat(fd,&st)==0 && st.st_size>0 && (uint64_t)st.st_size<cap && (n=read(fd,buf,cap-1))==st.st_size)buf[n]=0;
    else n=-1;
    close(fd);return (int)n;
}
static int arm_elf(int fd){
    struct stat st;Elf64_Ehdr h;
    if(fd<0 || fstat(fd,&st)<0 || st.st_size<(off_t)sizeof h || st.st_size>32*1024*1024 || pread(fd,&h,sizeof h,0)!=sizeof h)return 0;
    if(memcmp(h.e_ident,ELFMAG,SELFMAG)||h.e_ident[EI_CLASS]!=ELFCLASS64||h.e_ident[EI_DATA]!=ELFDATA2LSB||h.e_ident[EI_VERSION]!=EV_CURRENT||
       h.e_version!=EV_CURRENT||h.e_machine!=EM_AARCH64||(h.e_type!=ET_DYN && h.e_type!=ET_EXEC)||!h.e_entry||
       h.e_ehsize!=sizeof h||h.e_phentsize!=sizeof(Elf64_Phdr)||!h.e_phnum||h.e_phnum>256||
       h.e_phoff<sizeof h||h.e_phoff>(uint64_t)st.st_size||h.e_phnum*sizeof(Elf64_Phdr)>(uint64_t)st.st_size-h.e_phoff)return 0;
    int entry=0;
    for(unsigned i=0;i<h.e_phnum;i++){
        Elf64_Phdr p;if(pread(fd,&p,sizeof p,h.e_phoff+i*sizeof p)!=sizeof p)return 0;
        if(p.p_offset>(uint64_t)st.st_size||p.p_filesz>(uint64_t)st.st_size-p.p_offset)return 0;
        if(p.p_type==PT_LOAD){
            if(p.p_memsz<p.p_filesz)return 0;
            if((p.p_flags&PF_X)&&h.e_entry>=p.p_vaddr&&h.e_entry-p.p_vaddr<p.p_filesz)entry=1;
        }
    }
    return entry;
}
static int drop_dir(int root,const char *name){
    int d=appdir(root,name);if(d<0)return -1;
    int ok=unlinkat(d,"bin",0)==0 || errno==ENOENT;
    if(unlinkat(d,"app.json",0)<0 && errno!=ENOENT)ok=0;
    close(d);return ok?unlinkat(root,name,AT_REMOVEDIR):-1;
}
static int publish_dir(int root,const char *stage,const char *id){
    int d=appdir(root,stage);if(d<0)return -1;
    char meta[2048];int bin=safe_file(d,"bin",O_RDONLY);
    int ok=metadata(d,meta,sizeof meta)>0 && arm_elf(bin) && fchmod(bin,0755)==0;
    if(bin>=0)close(bin);
    close(d);if(!ok)return -1;
    /* Never replace an unexpected destination; exchange complete directories on updates. */
    struct stat st;
    if(fstatat(root,id,&st,AT_SYMLINK_NOFOLLOW)<0){
        if(errno!=ENOENT)return -1;
        return syscall(SYS_renameat2,root,stage,root,id,1U);
    }
    if(!S_ISDIR(st.st_mode))return -1;
    if(syscall(SYS_renameat2,root,stage,root,id,2U)<0)return -1;
    return 0; /* old revision is now in stage; caller cleans it */
}
