#ifndef STAT_NATIVE_H
#define STAT_NATIVE_H
#include <sys/stat.h>
int __ptos_narrow_stat(const struct stat64 *, struct stat *);
#endif
