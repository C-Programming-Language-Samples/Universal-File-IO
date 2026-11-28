//----------------------------------------------------------------------
// 04_seek.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fdio.h"

#define HOLE (1024 * 1024)

// In the Linux kernel (v7.3):
//   fs/read_write.c:412   SYSCALL_DEFINE3(lseek, ...)
//   fs/read_write.c:387   vfs_llseek() returns -ESPIPE when the file has
//                         no FMODE_LSEEK, and otherwise calls
//                         file->f_op->llseek.
//   fs/open.c:1007        open() clears FMODE_LSEEK for files whose
//                         operations have no llseek, such as pipes and
//                         sockets.
//   fs/read_write.c:246   generic_file_llseek(), used by most file
//                         systems for regular files.
//   include/linux/fs.h:1277  loff_t f_pos: the offset lives in the struct
//                         file, not in the inode.

//----------------------------------------------------------------------

// Read n bytes at offset from fd and print them as hexadecimal.
static void showBytes(int fd, off_t offset, size_t n) {
    unsigned char buf[16];
    if (lseek(fd, offset, SEEK_SET) < 0) die("lseek");
    ssize_t got = read(fd, buf, n);
    if (got < 0) die("read");
    printf("offset %7lld:", (long long) offset);
    for (ssize_t i = 0; i < got; i++) printf(" %02x", buf[i]);
    printf("  \"");
    for (ssize_t i = 0; i < got; i++) putchar(buf[i] ? buf[i] : '.');
    printf("\"\n");
}

//----------------------------------------------------------------------

// Main function: Create the file named by the command-line argument,
// write "start", seek 1 MiB past the end and write "end". The gap is a
// hole: it reads as zero bytes but needs no disk blocks. Then read back
// from different offsets, and try lseek() on standard input, which
// fails with ESPIPE when standard input is a pipe.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die(argv[1]);
    writeAll(fd, "start", 5);
    if (lseek(fd, HOLE, SEEK_CUR) < 0) die("lseek");
    writeAll(fd, "end", 3);

    struct stat st;
    if (fstat(fd, &st) < 0) die("fstat");
    printf("file size: %lld bytes, disk space: %lld bytes\n",
           (long long) st.st_size, (long long) st.st_blocks * 512);

    showBytes(fd, 0, 5);
    showBytes(fd, 1000, 8);
    off_t end = lseek(fd, -3, SEEK_END);
    if (end < 0) die("lseek");
    showBytes(fd, end, 3);
    printf("current offset: %lld\n", (long long) lseek(fd, 0, SEEK_CUR));
    close(fd);

    off_t pos = lseek(STDIN_FILENO, 0, SEEK_CUR);
    if (pos < 0) {
        printf("lseek on standard input (%s): %s\n",
               fdTypeName(STDIN_FILENO), strerror(errno));
    } else {
        printf("lseek on standard input (%s): offset %lld\n",
               fdTypeName(STDIN_FILENO), (long long) pos);
    }
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 04_seek 04_seek.c ../lib/fdio.c -I../lib
// echo hi | ./04_seek holes.bin
// file size: 1048584 bytes, disk space: 8192 bytes
// offset       0: 73 74 61 72 74  "start"
// offset    1000: 00 00 00 00 00 00 00 00  "........"
// offset 1048581: 65 6e 64  "end"
// current offset: 1048584
// lseek on standard input (pipe or FIFO): Illegal seek
// ./04_seek holes.bin < 04_seek.c
// ...
// lseek on standard input (regular file): offset 0
//
// The disk space depends on the file system; without hole support it
// is the full 1 MiB.
