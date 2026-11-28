//----------------------------------------------------------------------
// 13_pread.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/read_write.c:753   ksys_pread64(): passes its own offset to
//                         vfs_read() and never touches f_pos. It uses
//                         CLASS(fd), not CLASS(fd_pos) as ksys_read() at
//                         line 705 does, so it does not take the f_pos
//                         lock: threads can share one descriptor.
//   fs/read_write.c:766   returns -ESPIPE for files without FMODE_PREAD,
//                         such as pipes and sockets.
//   fs/read_write.c:783   ksys_pwrite64()

//----------------------------------------------------------------------

// Print the current offset of fd.
static void showOffset(int fd) {
    printf("  file offset is %lld\n", (long long) lseek(fd, 0, SEEK_CUR));
}

//----------------------------------------------------------------------

// Main function: Use pread() and pwrite(), which read and write at an
// offset given in the call and leave the file offset alone. Then try
// pread() on a pipe, which has no offsets at all.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die(argv[1]);
    writeAll(fd, "0123456789abcdef", 16);
    printf("wrote 0123456789abcdef\n");
    showOffset(fd);

    char buf[17] = { 0 };
    if (pread(fd, buf, 4, 10) < 0) die("pread");
    printf("pread(4 bytes at offset 10): \"%s\"\n", buf);
    showOffset(fd);

    if (pwrite(fd, "XY", 2, 0) < 0) die("pwrite");
    printf("pwrite(\"XY\" at offset 0)\n");
    showOffset(fd);

    memset(buf, 0, sizeof buf);
    if (pread(fd, buf, 16, 0) < 0) die("pread");
    printf("pread(16 bytes at offset 0): \"%s\"\n", buf);
    close(fd);

    int fds[2];
    if (pipe(fds) < 0) die("pipe");
    writeAll(fds[1], "data", 4);
    if (pread(fds[0], buf, 4, 0) < 0) {
        printf("pread() on a pipe: %s\n", strerror(errno));
    }
    close(fds[0]);
    close(fds[1]);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 13_pread 13_pread.c ../lib/fdio.c -I../lib
// ./13_pread data.txt
// wrote 0123456789abcdef
//   file offset is 16
// pread(4 bytes at offset 10): "abcd"
//   file offset is 16
// pwrite("XY" at offset 0)
//   file offset is 16
// pread(16 bytes at offset 0): "XY23456789abcdef"
// pread() on a pipe: Illegal seek
