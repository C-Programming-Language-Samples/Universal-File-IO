//----------------------------------------------------------------------
// 15_nonblock.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "fdio.h"

#define CHUNK 1024
#define BIG (256 * 1024)

// In the Linux kernel (v7.3):
//   fs/fcntl.c:39         setfl(): fcntl(F_SETFL) changes f_flags in the
//                         struct file, so every descriptor that shares it
//                         becomes non-blocking too.
//   fs/pipe.c:449         anon_pipe_read(): with O_NONBLOCK and nothing
//   fs/pipe.c:451         to read, return -EAGAIN instead of waiting.
//   fs/pipe.c:626         anon_pipe_write(): with O_NONBLOCK and a full
//                         pipe, return what was written so far, or
//                         -EAGAIN if nothing was.

//----------------------------------------------------------------------

// Turn on O_NONBLOCK for fd, keeping its other flags.
static void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        die("fcntl");
    }
}

//----------------------------------------------------------------------

// Main function: Make both ends of a pipe non-blocking. Reading the
// empty pipe fails with EAGAIN instead of waiting. Writing until EAGAIN
// shows how much the pipe holds. After emptying it, one large write()
// is cut short: it returns fewer bytes than asked, which is why
// writeAll() in ../lib/fdio.c loops.
int main(void) {
    int fds[2];
    if (pipe(fds) < 0) die("pipe");
    setNonBlocking(fds[0]);
    setNonBlocking(fds[1]);

    char buf[CHUNK];
    if (read(fds[0], buf, sizeof buf) < 0) {
        printf("read() from an empty pipe: %s\n", strerror(errno));
    }

    memset(buf, 'x', sizeof buf);
    long total = 0;
    for (;;) {
        ssize_t n = write(fds[1], buf, sizeof buf);
        if (n < 0) {
            printf("write() to a full pipe: %s\n", strerror(errno));
            break;
        }
        total += n;
    }
    printf("the pipe held %ld bytes\n", total);

    while (read(fds[0], buf, sizeof buf) > 0) {}  // empty it again

    static char big[BIG];
    ssize_t n = write(fds[1], big, sizeof big);
    if (n < 0) die("write");
    printf("write() of %d bytes wrote %zd: a partial write\n", BIG, n);

    close(fds[0]);
    close(fds[1]);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 15_nonblock 15_nonblock.c ../lib/fdio.c -I../lib
// ./15_nonblock
// read() from an empty pipe: Resource temporarily unavailable
// write() to a full pipe: Resource temporarily unavailable
// the pipe held 65536 bytes
// write() of 262144 bytes wrote 65536: a partial write
