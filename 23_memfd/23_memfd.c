//----------------------------------------------------------------------
// 23_memfd.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "23_memfd needs Linux: memfd_create() is a Linux system "
                    "call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for memfd_create() and the F_SEAL_* flags
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   mm/memfd.c:503        SYSCALL_DEFINE2(memfd_create, ...)
//   mm/memfd.c:456        memfd_alloc_file() -> shmem_file_setup() (line
//                         469): a file in shmem, the RAM-based file
//                         system behind tmpfs, with no directory entry.
//   mm/memfd.c:339        the "memfd:" prefix of its name.
//   mm/shmem.c:5176       shmem_file_operations: a real file's operations,
//   mm/shmem.c:3307       so read(), write() and lseek() all work.
//   mm/memfd.c:320        memfd_fcntl() -> memfd_add_seals() (line 231):
//                         F_ADD_SEALS forbids writes, growing or shrinking.

//----------------------------------------------------------------------

// Main function: Create an anonymous file in memory with memfd_create().
// It has no name in any directory, but it is a regular file: write(),
// lseek(), read() and ftruncate() work on it, and it can be opened a
// second time through /proc/self/fd. Then seal it against writes.
int main(void) {
    int fd = memfd_create("demo", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    if (fd < 0) die("memfd_create");

    char link[64], target[256];
    snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
    ssize_t len = readlink(link, target, sizeof target - 1);
    if (len < 0) die("readlink");
    target[len] = '\0';
    printf("memfd_create(\"demo\"): fd %d (%s)\n", fd, fdTypeName(fd));
    printf("%s -> %s\n", link, target);

    const char *text = "this file lives only in memory\n";
    writeAll(fd, text, strlen(text));
    struct stat st;
    if (fstat(fd, &st) < 0) die("fstat");
    printf("after write(): size %lld bytes\n", (long long) st.st_size);

    char buf[128];
    if (lseek(fd, 0, SEEK_SET) < 0) die("lseek");
    ssize_t n = read(fd, buf, sizeof buf - 1);
    if (n < 0) die("read");
    buf[n] = '\0';
    printf("lseek() and read(): %s", buf);

    int again = open(link, O_RDONLY);
    if (again < 0) die(link);
    n = read(again, buf, sizeof buf - 1);
    if (n < 0) die("read");
    buf[n] = '\0';
    printf("open(\"%s\") as fd %d and read(): %s", link, again, buf);
    close(again);

    if (fcntl(fd, F_ADD_SEALS, F_SEAL_WRITE | F_SEAL_SHRINK |
                               F_SEAL_GROW) < 0) {
        die("fcntl");
    }
    printf("sealed against writing, shrinking and growing\n");
    if (write(fd, "x", 1) < 0) {
        printf("write():     %s\n", strerror(errno));
    }
    if (ftruncate(fd, 0) < 0) {
        printf("ftruncate(): %s\n", strerror(errno));
    }
    close(fd);  // the last reference: the memory is freed
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 23_memfd 23_memfd.c ../lib/fdio.c -I../lib
// ./23_memfd
// memfd_create("demo"): fd 3 (regular file)
// /proc/self/fd/3 -> /memfd:demo (deleted)
// after write(): size 31 bytes
// lseek() and read(): this file lives only in memory
// open("/proc/self/fd/3") as fd 4 and read(): this file lives only in memory
// sealed against writing, shrinking and growing
// write():     Operation not permitted
// ftruncate(): Operation not permitted
