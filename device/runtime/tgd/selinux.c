/* Observe the kernel policy without changing it. SPDX-License-Identifier: AGPL-3.0-or-later */
#include "tgd.h"
int selinux_boot_permissive(void) {
    char path[TGC_PATH_MAX], mode[8];
    P(path,"/sys/fs/selinux/enforce");
    long n=tgc_read(path,mode,sizeof mode);
    if (n==1 && mode[0]=='0') return 0;
    if (n==2 && mode[0]=='0' && mode[1]=='\n') return 0;
    return -1;
}
