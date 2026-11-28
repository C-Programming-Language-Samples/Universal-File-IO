//----------------------------------------------------------------------
// 07_fifo.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/namei.c:5352       SYSCALL_DEFINE3(mknod, ...): mkfifo() makes an
//                         inode of type S_IFIFO in the file system.
//   fs/pipe.c:1204        fifo_open(): open() waits until the FIFO has
//                         both a reader and a writer.
//   fs/pipe.c:1329        pipefifo_fops: after open(), reads and writes
//                         go to the same pipe code as in 06_pipe.

//----------------------------------------------------------------------

// Main function: Make a FIFO (a named pipe) at the path given on the
// command line. Fork a child that opens it by name for writing, and
// open it by name for reading in the parent. A FIFO has a name in the
// file system, so unrelated programs can open it, but its data never
// goes to the disk: it passes through a pipe buffer in the kernel.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s fifo-path\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *path = argv[1];
    if (mkfifo(path, 0644) < 0 && errno != EEXIST) die("mkfifo");

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        // Child: this open() waits until the parent opens for reading.
        int w = open(path, O_WRONLY);
        if (w < 0) die("open for writing");
        char msg[100];
        int len = snprintf(msg, sizeof msg,
                           "hello from process %d through %s\n",
                           (int) getpid(), path);
        writeAll(w, msg, (size_t) len);
        close(w);
        exit(EXIT_SUCCESS);
    }

    // Parent: this open() waits until the child opens for writing.
    int r = open(path, O_RDONLY);
    if (r < 0) die("open for reading");
    printf("process %d opened %s: %s\n", (int) getpid(), path,
           fdTypeName(r));
    fflush(stdout);
    copyFd(r, STDOUT_FILENO);
    close(r);
    waitpid(pid, NULL, 0);
    unlink(path);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 07_fifo 07_fifo.c ../lib/fdio.c -I../lib
// ./07_fifo myfifo
// process 4211 opened myfifo: pipe or FIFO
// hello from process 4212 through myfifo
//
// A FIFO also connects programs that know nothing about each other,
// for example the shell and 01_copy, in two terminals:
// mkfifo myfifo
// ../01_copy/01_copy myfifo /dev/stdout     (waits for a writer)
// echo "through a FIFO" > myfifo            (in the other terminal)
// rm myfifo
