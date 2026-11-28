//----------------------------------------------------------------------
// 24_epoll.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "24_epoll needs Linux: epoll, eventfd, timerfd and "
                    "signalfd are Linux system calls.\n"
                    "See ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for strsignal()
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include "fdio.h"

#define TICKS 5

// In the Linux kernel (v7.3):
//   fs/eventpoll.c:2525   SYSCALL_DEFINE1(epoll_create1, ...)
//   fs/eventpoll.c:2750   SYSCALL_DEFINE4(epoll_ctl, ...)
//   fs/eventpoll.c:2651   a file with no f_op->poll cannot be added:
//                         -EPERM. Regular files and /dev/null are always
//                         ready, so they have none.
//   fs/eventpoll.c:2832   SYSCALL_DEFINE4(epoll_wait, ...)
//   fs/eventpoll.c:1329   ep_item_poll() -> vfs_poll() -> f_op->poll of
//                         each file: fs/eventfd.c:118, fs/timerfd.c:284,
//                         fs/signalfd.c:51, fs/pipe.c:734.

//----------------------------------------------------------------------

// Add fd to the epoll instance ep, to wait until it can be read.
static int watch(int ep, int fd) {
    struct epoll_event ev = { .events = EPOLLIN, .data.fd = fd };
    return epoll_ctl(ep, EPOLL_CTL_ADD, fd, &ev);
}

//----------------------------------------------------------------------

// Main function: Run one event loop over four very different sources,
// all of them file descriptors: standard input, a timer (timerfd),
// signals (signalfd) and a counter that a child process increments
// (eventfd). epoll_wait() reports which ones are ready, and every one
// of them is then read with read(). The loop ends after TICKS timer
// ticks, or at SIGINT (Ctrl-C) or SIGTERM.
int main(void) {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &mask, NULL) < 0) die("sigprocmask");
    int sfd = signalfd(-1, &mask, 0);

    int tfd = timerfd_create(CLOCK_MONOTONIC, 0);
    struct itimerspec spec = { .it_value = { 1, 0 }, .it_interval = { 1, 0 } };
    if (tfd < 0 || timerfd_settime(tfd, 0, &spec, NULL) < 0) die("timerfd");

    int efd = eventfd(0, 0);
    if (sfd < 0 || efd < 0) die("signalfd or eventfd");

    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        usleep(2500000);
        uint64_t value = 42;
        if (write(efd, &value, sizeof value) < 0) die("write");
        exit(EXIT_SUCCESS);
    }

    int ep = epoll_create1(0);
    if (ep < 0) die("epoll_create1");
    bool haveStdin = (watch(ep, STDIN_FILENO) == 0);
    if (!haveStdin) {
        printf("cannot wait on standard input (%s): %s\n",
               fdTypeName(STDIN_FILENO), strerror(errno));
    }
    if (watch(ep, tfd) < 0 || watch(ep, sfd) < 0 || watch(ep, efd) < 0) {
        die("epoll_ctl");
    }
    printf("epoll fd %d waits on %stimerfd %d, signalfd %d and "
           "eventfd %d\n", ep, haveStdin ? "stdin, " : "", tfd, sfd, efd);
    fflush(stdout);

    int ticks = 0;
    bool done = false;
    while (!done) {
        struct epoll_event events[8];
        int n = epoll_wait(ep, events, 8, -1);
        if (n < 0) die("epoll_wait");
        for (int i = 0; i < n; i++) {
            int fd = events[i].data.fd;
            if (fd == STDIN_FILENO) {
                char buf[256];
                ssize_t len = read(fd, buf, sizeof buf);
                if (len <= 0) {
                    printf("stdin:    end of file\n");
                    epoll_ctl(ep, EPOLL_CTL_DEL, fd, NULL);
                } else {
                    printf("stdin:    %.*s", (int) len, buf);
                    if (buf[len - 1] != '\n') printf("\n");
                }
            } else if (fd == tfd || fd == efd) {
                uint64_t value;
                if (read(fd, &value, sizeof value) < 0) die("read");
                if (fd == tfd) {
                    ticks += (int) value;
                    printf("timerfd:  tick %d\n", ticks);
                    if (ticks >= TICKS) done = true;
                } else {
                    printf("eventfd:  the child added %llu\n",
                           (unsigned long long) value);
                }
            } else if (fd == sfd) {
                struct signalfd_siginfo si;
                if (read(fd, &si, sizeof si) < 0) die("read");
                printf("signalfd: %s, quitting\n",
                       strsignal((int) si.ssi_signo));
                done = true;
            }
        }
        fflush(stdout);
    }
    waitpid(pid, NULL, 0);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 24_epoll 24_epoll.c ../lib/fdio.c -I../lib
// (sleep 1.5; echo hello) | ./24_epoll
// epoll fd 6 waits on stdin, timerfd 4, signalfd 3 and eventfd 5
// timerfd:  tick 1
// stdin:    hello
// stdin:    end of file
// timerfd:  tick 2
// eventfd:  the child added 42
// timerfd:  tick 3
// timerfd:  tick 4
// timerfd:  tick 5
//
// ./24_epoll < /dev/null
// cannot wait on standard input (character device): Operation not permitted
// epoll fd 6 waits on timerfd 4, signalfd 3 and eventfd 5
// timerfd:  tick 1
// ...
// Run it with no redirection and type lines, or press Ctrl-C.
