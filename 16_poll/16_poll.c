//----------------------------------------------------------------------
// 16_poll.c
//----------------------------------------------------------------------

#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "fdio.h"

#define TICKS 4

// In the Linux kernel (v7.3):
//   fs/select.c:1060      SYSCALL_DEFINE3(poll, ...) -> do_sys_poll() ->
//   fs/select.c:883       do_poll(), which loops over the descriptors:
//   fs/select.c:877       do_pollfd() calls vfs_poll(), which calls
//                         file->f_op->poll. Each kind of file answers
//                         "readable?" itself:
//   fs/pipe.c:734         pipe_poll()
//   net/socket.c:1496     sock_poll()
//   drivers/tty/tty_io.c:459  tty_fops .poll = tty_poll

//----------------------------------------------------------------------

// Main function: Wait on two descriptors at once with poll(): standard
// input, and a pipe that a child process writes to once a second. Print
// whatever arrives on either one, as it arrives. A descriptor is
// dropped at end of file; stop when both have ended.
int main(void) {
    int fds[2];
    if (pipe(fds) < 0) die("pipe");
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        close(fds[0]);
        char msg[32];
        for (int i = 1; i <= TICKS; i++) {
            sleep(1);
            int len = snprintf(msg, sizeof msg, "tick %d\n", i);
            writeAll(fds[1], msg, (size_t) len);
        }
        exit(EXIT_SUCCESS);  // closing the write end: end of file
    }
    close(fds[1]);

    struct pollfd pfd[2] = {
        { STDIN_FILENO, POLLIN, 0 },
        { fds[0], POLLIN, 0 },
    };
    const char *names[2] = { "stdin", "pipe " };
    int remaining = 2;
    while (remaining > 0) {
        if (poll(pfd, 2, -1) < 0) die("poll");
        for (int i = 0; i < 2; i++) {
            if (pfd[i].revents == 0) continue;
            // POLLHUP without POLLIN: the other end closed; read()
            // returns 0 below.
            char buf[256];
            ssize_t n = read(pfd[i].fd, buf, sizeof buf);
            if (n <= 0) {
                printf("[%s] end of file\n", names[i]);
                pfd[i].fd = -1;  // poll() skips negative descriptors
                remaining--;
                continue;
            }
            printf("[%s] %.*s", names[i], (int) n, buf);
            if (buf[n - 1] != '\n') printf("\n");
        }
        fflush(stdout);
    }
    waitpid(pid, NULL, 0);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 16_poll 16_poll.c ../lib/fdio.c -I../lib
// ./16_poll
// (type lines while the ticks arrive; Ctrl-D ends standard input)
// (sleep 2.5; echo hello) | ./16_poll
// [pipe ] tick 1
// [pipe ] tick 2
// [stdin] hello
// [stdin] end of file
// [pipe ] tick 3
// [pipe ] tick 4
// [pipe ] end of file
