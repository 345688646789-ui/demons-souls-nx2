#pragma once
#include <setjmp.h>
#include <pthread.h>
#include <time.h>
#include <sys/types.h>
#ifndef _setjmp
#define _setjmp setjmp
#endif
#ifndef _longjmp
#define _longjmp longjmp
#endif
#ifndef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID CLOCK_MONOTONIC
#endif
static inline int nx2_pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *ts) {
    (void)ts;
    return pthread_mutex_lock(m);
}
#ifndef pthread_mutex_timedlock
#define pthread_mutex_timedlock nx2_pthread_mutex_timedlock
#endif
#ifndef PRIO_PROCESS
#define PRIO_PROCESS 0
#endif
static inline int setpriority(int which, id_t who, int prio) { (void)which; (void)who; (void)prio; return 0; }
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#ifndef SA_SIGINFO
#define SA_SIGINFO 4
#endif
#ifndef SA_RESTART
#define SA_RESTART 0x10000000
#endif
#ifndef SA_ONSTACK
#define SA_ONSTACK 0x08000000
#endif
#ifndef PTHREAD_STACK_MIN
#define PTHREAD_STACK_MIN 16384
#endif
#ifndef PS3_SUSPEND_SIGNAL
#define PS3_SUSPEND_SIGNAL SIGUSR1
#endif
static inline time_t timegm(struct tm *tm) { return mktime(tm); }
#ifndef BUS_ADRALN
#define BUS_ADRALN 1
#define BUS_OBJERR 3
#define ILL_PRVOPC 5
#define ILL_PRVREG 6
#define FPE_INTDIV 1
#define FPE_INTOVF 2
#define FPE_FLTDIV 3
#define FPE_FLTOVF 4
#define FPE_FLTUND 5
#define FPE_FLTRES 6
#define FPE_FLTSUB 7
#endif
