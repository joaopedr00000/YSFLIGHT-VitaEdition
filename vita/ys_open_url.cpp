// Offline bootstrap: do not run Linux shell/browser commands on Vita.
#include <ysopenurl.h>
#include <cstdio>
YSRESULT YsOpenURL(const char []){std::puts("External browser is not available in this Vita bootstrap");return YSERR;}
