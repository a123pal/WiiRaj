#ifndef LOG_H
#define LOG_H

#include <stdbool.h>

#ifdef ENABLE_LOG
#define LOG_ENABLED true
#else
#define LOG_ENABLED false
#endif

#endif
