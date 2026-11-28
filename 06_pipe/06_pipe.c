//----------------------------------------------------------------------
// 06_pipe.c
//----------------------------------------------------------------------

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/pipe.c:1142        SYSCALL_DEFINE1(pipe, ...) makes two struct
//                         files that share one buffer in the kernel.
//   fs/pipe.c:1340        pipeanon_fops: the pipe's file_operations.
//   fs/pipe.c:344         anon_pipe_read(): waits for data, and returns 0
//   fs/pipe.c:445         when no writers are left: end of file.
//   fs/pipe.c:507         anon_pipe_write()
//   fs/pipe.c:536         with no readers left, write() sends SIGPIPE and
//                         returns -EPIPE.

//----------------------------------------------------------------------

// Main function: Create a pipe and fork. The parent writes lines into
// the pipe with write(); the child copies the pipe to standard output
// with the same copyFd() that copies files. When the parent closes its
// end, the child's read() returns 0. Then write to a pipe that has no
// reader, which fails with EPIPE.
int main(void) {
    int fds[2];  // fds[0] is the read end, fds[1] the write end
    if (pipe(fds) < 0) die("pipe");
    printf("pipe: read end fd %d, write end fd %d (%s)\n",
           fds[0], fds[1], fdTypeName(fds[0]));
    fflush(stdout);  // so the child does not inherit buffered text

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        // Child: close the write end, or read() would never see end of
        // file, because the child itself would still be a writer.
        close(fds[1]);
        long long n = copyFd(fds[0], STDOUT_FILENO);
        printf("child: end of file after %lld bytes\n", n);
        exit(EXIT_SUCCESS);
    }

    // Parent: close the read end and write some lines.
    close(fds[0]);
    const char *lines[] = { "one\n", "two\n", "three\n" };
    for (int i = 0; i < 3; i++) {
        if (writeAll(fds[1], lines[i], strlen(lines[i])) < 0) die("write");
    }
    close(fds[1]);  // the child's read() now returns 0
    waitpid(pid, NULL, 0);

    // A pipe with no reader. By default the kernel kills the writer
    // with SIGPIPE; ignore it to see the error from write() instead.
    signal(SIGPIPE, SIG_IGN);
    if (pipe(fds) < 0) die("pipe");
    close(fds[0]);
    if (write(fds[1], "x", 1) < 0) {
        printf("write with no reader: %s\n", strerror(errno));
    }
    close(fds[1]);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 06_pipe 06_pipe.c ../lib/fdio.c -I../lib
// ./06_pipe
// pipe: read end fd 3, write end fd 4 (pipe or FIFO)
// one
// two
// three
// child: end of file after 14 bytes
// write with no reader: Broken pipe
