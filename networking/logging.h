#ifndef LOGGING_H
#define LOGGING_H

#include <stdio.h>
#include <stdarg.h>
#include <sys/time.h>
#include <time.h>
#include <stdlib.h>

static FILE *logf = NULL;

static inline void open_log(const char *fname)
{
    if (getenv("RUDP_LOG") && !logf)
        logf = fopen(fname, "w");
}

static inline void close_log()
{
    if (logf)
    {
        fclose(logf);
        logf = NULL;
    }
}

static inline void log_event(const char *fmt, ...)
{
    if (!logf)
        return;
    char time_buffer[30];
    struct timeval tv;
    time_t curtime;
    gettimeofday(&tv, NULL);
    curtime = tv.tv_sec;
    strftime(time_buffer, 30, "%Y-%m-%d %H:%M:%S", localtime(&curtime));
    fprintf(logf, "[%s.%06ld] [LOG] ", time_buffer, tv.tv_usec);
    va_list args;
    va_start(args, fmt);
    vfprintf(logf, fmt, args);
    va_end(args);
    fprintf(logf, "\n");
    fflush(logf);
}
#endif
