//----------------------------------------------------------------------
// 10_dup2.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   include/linux/fs.h:1255  struct file: one open file, with its offset
//                         f_pos (line 1277) and its f_op table. A file
//                         descriptor is an index into a table of
//                         pointers to these.
//   fs/file.c:1481        SYSCALL_DEFINE1(dup, ...)
//   fs/file.c:1462        SYSCALL_DEFINE2(dup2, ...)
//   fs/file.c:1292        do_dup2(): puts the same struct file pointer in
//                         a second slot, closing what was there.
//   fs/file.c:679         fd_install(): how open() fills a slot.

//----------------------------------------------------------------------

// Print the current offset of fd.
static void showOffset(const char *name, int fd) {
    printf("  offset of %s (fd %d): %lld\n", name, fd,
           (long long) lseek(fd, 0, SEEK_CUR));
}

//----------------------------------------------------------------------

// Main function: Show what a file descriptor is. First, two
// descriptors made by dup() share one open file and so one offset,
// while a second open() of the same file gets its own. Then dup2()
// points standard output at a file, which is how the shell implements
// "> file", and puts it back.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }

    int a = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (a < 0) die(argv[1]);
    int b = dup(a);
    int c = open(argv[1], O_WRONLY);
    if (b < 0 || c < 0) die("dup or open");

    printf("a = open(), b = dup(a), c = open() of the same file\n");
    writeAll(a, "AAAA", 4);
    writeAll(b, "BBBB", 4);
    printf("after writing AAAA to a and BBBB to b:\n");
    showOffset("a", a);
    showOffset("b", b);
    showOffset("c", c);
    writeAll(c, "cc", 2);
    printf("after writing cc to c, which starts at offset 0:\n");
    showOffset("c", c);
    close(b);
    close(c);

    // Point descriptor 1 at the file. printf() does not know.
    int saved = dup(STDOUT_FILENO);
    if (saved < 0) die("dup");
    fflush(stdout);
    if (dup2(a, STDOUT_FILENO) < 0) die("dup2");
    printf("\nthis line went to the file through descriptor 1\n");
    fflush(stdout);
    if (dup2(saved, STDOUT_FILENO) < 0) die("dup2");
    close(saved);
    close(a);

    printf("standard output is back. %s contains:\n", argv[1]);
    fflush(stdout);
    int r = open(argv[1], O_RDONLY);
    if (r < 0) die(argv[1]);
    copyFd(r, STDOUT_FILENO);
    close(r);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 10_dup2 10_dup2.c ../lib/fdio.c -I../lib
// ./10_dup2 dup.txt
// a = open(), b = dup(a), c = open() of the same file
// after writing AAAA to a and BBBB to b:
//   offset of a (fd 3): 8
//   offset of b (fd 4): 8
//   offset of c (fd 5): 0
// after writing cc to c, which starts at offset 0:
//   offset of c (fd 5): 2
// standard output is back. dup.txt contains:
// ccAABBBB
// this line went to the file through descriptor 1
