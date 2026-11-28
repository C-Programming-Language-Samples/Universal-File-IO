//----------------------------------------------------------------------
// 08_socketpair.c
//----------------------------------------------------------------------

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   net/socket.c:1931     SYSCALL_DEFINE4(socketpair, ...)
//   net/socket.c:157      socket_file_ops: every socket's file_operations.
//   net/socket.c:1226     sock_read_iter(): read() on a socket becomes
//   net/socket.c:1169     sock_recvmsg(), which calls the protocol:
//   net/unix/af_unix.c:3152  unix_stream_recvmsg() for AF_UNIX.
//   net/socket.c:1247     sock_write_iter() -> sock_sendmsg() ->
//   net/unix/af_unix.c:2384  unix_stream_sendmsg()

//----------------------------------------------------------------------

// Main function: Make a connected pair of UNIX domain sockets and fork.
// The child reads text from its socket, turns it into upper case and
// writes it back. The parent writes a message and reads the answer.
// Both use read() and write(), as on a file; recv() and send() are only
// needed for socket options such as flags.
int main(void) {
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0) die("socketpair");
    printf("socket pair: fd %d and fd %d (%s)\n", sv[0], sv[1],
           fdTypeName(sv[0]));
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        // Child: use sv[1]. Echo back in upper case until end of file.
        close(sv[0]);
        char buf[256];
        ssize_t n;
        while ((n = read(sv[1], buf, sizeof buf)) > 0) {
            for (ssize_t i = 0; i < n; i++) {
                buf[i] = (char) toupper((unsigned char) buf[i]);
            }
            writeAll(sv[1], buf, (size_t) n);
        }
        exit(EXIT_SUCCESS);
    }

    // Parent: use sv[0]. Unlike a pipe, a socket goes both ways.
    close(sv[1]);
    const char *msg = "hello through a socket\n";
    writeAll(sv[0], msg, strlen(msg));
    // shutdown() ends the parent's direction only: the child's read()
    // returns 0, but the parent can still read the answer.
    shutdown(sv[0], SHUT_WR);
    copyFd(sv[0], STDOUT_FILENO);
    close(sv[0]);
    waitpid(pid, NULL, 0);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 08_socketpair 08_socketpair.c ../lib/fdio.c -I../lib
// ./08_socketpair
// socket pair: fd 3 and fd 4 (socket)
// HELLO THROUGH A SOCKET
