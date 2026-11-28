//----------------------------------------------------------------------
// 03_buffering.c
//----------------------------------------------------------------------

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/read_write.c:747   SYSCALL_DEFINE3(write, ...): the only thing the
//                         kernel sees. printf(), fputs() and FILE * live
//                         in the C library, inside the process.

//----------------------------------------------------------------------

// Main function: Show that stdio is a layer on top of file
// descriptors. First mix printf() with write(): printf() collects text
// in a buffer inside the process and calls write() later, so the two
// can come out in a different order. Then wrap the write end of a pipe
// in a FILE * with fdopen(), and use fprintf() on the pipe.
int main(void) {
    // When standard output is a terminal, stdio flushes at each
    // newline. When it is a file or a pipe, stdio waits until its
    // buffer is full or the program exits.
    printf("1. printf\n");
    const char *msg = "2. write\n";
    writeAll(STDOUT_FILENO, msg, strlen(msg));
    printf("3. printf\n");

    // Everything below goes through stdio, so its order is kept.
    printf("fileno(stdout) = %d\n", fileno(stdout));

    int fds[2];
    if (pipe(fds) < 0) die("pipe");
    FILE *w = fdopen(fds[1], "w");
    if (w == NULL) die("fdopen");
    fprintf(w, "fprintf into a pipe: %d + %d = %d", 20, 22, 20 + 22);
    fclose(w);  // flushes the buffer with write() and closes fds[1]

    char buf[128];
    ssize_t n = read(fds[0], buf, sizeof buf - 1);
    if (n < 0) die("read");
    buf[n] = '\0';
    printf("read() from the pipe: \"%s\"\n", buf);
    close(fds[0]);
    return 0;  // returning from main flushes the stdout buffer
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 03_buffering 03_buffering.c ../lib/fdio.c -I../lib
// ./03_buffering
// 1. printf
// 2. write
// 3. printf
// fileno(stdout) = 1
// read() from the pipe: "fprintf into a pipe: 20 + 22 = 42"
// ./03_buffering | cat
// 2. write
// 1. printf
// 3. printf
// fileno(stdout) = 1
// read() from the pipe: "fprintf into a pipe: 20 + 22 = 42"
//
// On Linux, strace shows the write() calls that stdio makes. With
// standard output redirected, all the printf() text goes out in one
// write() at exit:
// strace -e trace=write ./03_buffering > /dev/null
// write(1, "2. write\n", 9)               = 9
// write(4, "fprintf into a pipe: 20 + 22 = 4"..., 33) = 33
// write(1, "1. printf\n3. printf\nfileno(stdou"..., 97) = 97
// +++ exited with 0 +++
