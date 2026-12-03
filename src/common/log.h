#ifndef LOG_H
#define LOG_H

#include <stdio.h>

#ifdef ENABLE_LOG
#define LOG_ENABLED 1
#else
#define LOG_ENABLED 0
#endif

#define LOG(...)                                                                                   \
    do {                                                                                           \
        if (LOG_ENABLED) {                                                                         \
            printf(__VA_ARGS__);                                                                   \
        }                                                                                          \
    } while (0)

#endif
