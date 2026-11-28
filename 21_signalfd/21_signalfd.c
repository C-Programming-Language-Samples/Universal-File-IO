//----------------------------------------------------------------------
// 21_signalfd.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "21_signalfd needs Linux: signalfd() is a Linux system "
                    "call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for strsignal()
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/signalfd.c:299     SYSCALL_DEFINE4(signalfd4, ...) -> do_signalfd4():
//   fs/signalfd.c:275     an anonymous inode named "[signalfd]".
//   fs/signalfd.c:201     signalfd_read_iter(): waits for a signal in the
//   fs/signalfd.c:154     mask, takes it off the pending queue with
//                         signalfd_dequeue(), and
//   fs/signalfd.c:71      signalfd_copyinfo() fills one struct
//                         signalfd_siginfo per signal.
//   fs/signalfd.c:241     signalfd_fops

//----------------------------------------------------------------------

// Main function: Receive signals by reading a file descriptor instead
// of with a signal handler. The signals are blocked first, so they wait
// as pending instead of interrupting the program, and read() takes them
// one by one. A child process sends SIGUSR1 and SIGUSR2; then the
// program waits for more until SIGINT (Ctrl-C) or SIGTERM.
int main(void) {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGUSR1);
    sigaddset(&mask, SIGUSR2);
    if (sigprocmask(SIG_BLOCK, &mask, NULL) < 0) die("sigprocmask");

    int sfd = signalfd(-1, &mask, 0);
    if (sfd < 0) die("signalfd");
    printf("signalfd: fd %d (%s) in process %d\n", sfd, fdTypeName(sfd),
           (int) getpid());
    printf("try: kill -USR1 %d, then Ctrl-C or kill %d to quit\n",
           (int) getpid(), (int) getpid());
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        kill(getppid(), SIGUSR1);
        kill(getppid(), SIGUSR2);
        exit(EXIT_SUCCESS);
    }

    for (;;) {
        struct signalfd_siginfo si;
        if (read(sfd, &si, sizeof si) != sizeof si) die("read");
        printf("read() signal %d (%s) sent by process %u\n",
               (int) si.ssi_signo, strsignal((int) si.ssi_signo),
               (unsigned) si.ssi_pid);
        fflush(stdout);
        if (si.ssi_signo == SIGINT || si.ssi_signo == SIGTERM) break;
    }
    waitpid(pid, NULL, 0);
    close(sfd);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 21_signalfd 21_signalfd.c ../lib/fdio.c -I../lib
// ./21_signalfd
// signalfd: fd 3 (anonymous inode) in process 812
// try: kill -USR1 812, then Ctrl-C or kill 812 to quit
// read() signal 10 (User defined signal 1) sent by process 813
// read() signal 12 (User defined signal 2) sent by process 813
// ^Cread() signal 2 (Interrupt) sent by process 0
//
// (Process 0 means the kernel sent it, for the Ctrl-C key.)
