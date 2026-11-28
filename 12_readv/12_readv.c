//----------------------------------------------------------------------
// 12_readv.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/uio.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/read_write.c:1169  SYSCALL_DEFINE3(writev, ...) -> do_writev()
//   fs/read_write.c:1029  vfs_writev(): all the pieces go to the file's
//                         write_iter as one iov_iter, in one call.
//   fs/read_write.c:1163  SYSCALL_DEFINE3(readv, ...) -> do_readv() ->
//   fs/read_write.c:991   vfs_readv()

// The fixed-size part of a record.
struct header {
    uint32_t magic;
    uint32_t length;  // of the text after the header
};

//----------------------------------------------------------------------

// Main function: Write a record made of a header struct and a text from
// two separate places in memory with one writev() call, then read it
// back into two separate places with one readv() call. Finally send
// three strings to standard output with one writev(), which works on a
// terminal, a pipe or a file alike.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *text = "scatter and gather";
    struct header out = { 0xC0DEF11E, (uint32_t) strlen(text) };
    struct iovec wv[2] = {
        { &out, sizeof out },
        { (void *) text, strlen(text) },
    };
    int fd = open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die(argv[1]);
    ssize_t n = writev(fd, wv, 2);
    if (n < 0) die("writev");
    printf("writev() wrote %zd bytes from 2 buffers\n", n);

    struct header in;
    char body[64] = { 0 };
    struct iovec rv[2] = {
        { &in, sizeof in },
        { body, sizeof body - 1 },
    };
    if (lseek(fd, 0, SEEK_SET) < 0) die("lseek");
    n = readv(fd, rv, 2);
    if (n < 0) die("readv");
    printf("readv() read %zd bytes into 2 buffers\n", n);
    printf("header: magic 0x%X, length %u\n", (unsigned) in.magic,
           (unsigned) in.length);
    printf("body:   \"%s\"\n", body);
    close(fd);
    fflush(stdout);

    struct iovec parts[3] = {
        { "one writev(), ", 14 },
        { "three buffers, ", 15 },
        { "one line\n", 9 },
    };
    if (writev(STDOUT_FILENO, parts, 3) < 0) die("writev");
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 12_readv 12_readv.c ../lib/fdio.c -I../lib
// ./12_readv record.bin
// writev() wrote 26 bytes from 2 buffers
// readv() read 26 bytes into 2 buffers
// header: magic 0xC0DEF11E, length 18
// body:   "scatter and gather"
// one writev(), three buffers, one line
