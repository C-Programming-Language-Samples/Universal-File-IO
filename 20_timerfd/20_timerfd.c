//----------------------------------------------------------------------
// 20_timerfd.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "20_timerfd needs Linux: timerfd_create() is a Linux "
                    "system call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/timerfd.h>
#include "fdio.h"

#define PERIOD_NS 250000000L  // 0.25 seconds

// In the Linux kernel (v7.3):
//   fs/timerfd.c:424      SYSCALL_DEFINE2(timerfd_create, ...): an
//   fs/timerfd.c:465      anonymous inode named "[timerfd]".
//   fs/timerfd.c:567      SYSCALL_DEFINE4(timerfd_settime, ...)
//   fs/timerfd.c:63       each expiry adds 1 to ctx->ticks.
//   fs/timerfd.c:300      timerfd_read_iter(): needs 8 bytes, waits until
//   fs/timerfd.c:314      ticks is not 0, returns it and sets it to 0.
//   fs/timerfd.c:415      timerfd_fops

//----------------------------------------------------------------------

// Return the seconds elapsed since some fixed point in the past.
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double) t.tv_sec + (double) t.tv_nsec / 1e9;
}

// Wait for the timer fd with read() and print how many times it
// expired since the last read().
static void waitTick(int fd, double start) {
    uint64_t expirations;
    if (read(fd, &expirations, sizeof expirations) != sizeof expirations) {
        die("read");
    }
    printf("%.2f s: read() = %llu\n", now() - start,
           (unsigned long long) expirations);
}

//----------------------------------------------------------------------

// Main function: Create a timer that is a file descriptor, and set it
// to expire every 0.25 seconds. Each read() waits for the next expiry
// and returns the number of expiries since the last read(): 1 when the
// program keeps up, more after it sleeps without reading.
int main(void) {
    int tfd = timerfd_create(CLOCK_MONOTONIC, 0);
    if (tfd < 0) die("timerfd_create");
    struct itimerspec spec = {
        .it_value = { 0, PERIOD_NS },     // first expiry
        .it_interval = { 0, PERIOD_NS },  // and then every period
    };
    if (timerfd_settime(tfd, 0, &spec, NULL) < 0) die("timerfd_settime");
    printf("timerfd: fd %d (%s), every 0.25 s\n", tfd, fdTypeName(tfd));

    double start = now();
    for (int i = 0; i < 4; i++) waitTick(tfd, start);
    printf("sleeping 1 s without reading\n");
    fflush(stdout);
    sleep(1);
    waitTick(tfd, start);
    waitTick(tfd, start);
    close(tfd);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 20_timerfd 20_timerfd.c ../lib/fdio.c -I../lib
// ./20_timerfd
// timerfd: fd 3 (anonymous inode), every 0.25 s
// 0.25 s: read() = 1
// 0.50 s: read() = 1
// 0.75 s: read() = 1
// 1.00 s: read() = 1
// sleeping 1 s without reading
// 2.00 s: read() = 4
// 2.25 s: read() = 1
