#ifndef _TLIBC_GETOPT_H
#define _TLIBC_GETOPT_H
#include "unistd.h"
#define no_argument       0
#define required_argument 1
#define optional_argument 2
struct option {
    const char *name;
    int has_arg;
    int *flag;
    int val;
};
static inline int getopt_long(int argc, char *const argv[], const char *optstring, const struct option *longopts, int *longindex) {
    (void)longopts; (void)longindex;
    return getopt(argc, argv, optstring);
}
#endif
