//----------------------------------------------------------------------
// 18_proc.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "18_proc needs Linux: /proc and /sys are Linux file "
                    "systems.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/seq_file.c:172     seq_read_iter(): most files in /proc are
//                         seq_files. Their text is made by a function at
//                         the moment read() asks for it.
//   fs/proc/uptime.c:12   uptime_proc_show() writes /proc/uptime;
//   fs/proc/uptime.c:41   proc_create_single() registers it.
//   fs/proc/fd.c:57       the pos:, flags:, mnt_id: lines of
//                         /proc/self/fdinfo/N.
//   fs/proc/base.c:3293   ONE("status", ...) -> fs/proc/array.c:438
//                         proc_pid_status() for /proc/self/status.
//   fs/kernfs/file.c:287  kernfs_fop_read_iter(): /sys files, also with
//                         seq_read_iter(). Each sysfs file claims a size
//   fs/sysfs/file.c:317   of PAGE_SIZE, whatever it holds.

//----------------------------------------------------------------------

// Print the size that fstat() gives for path, then its contents, read
// with the same copyFd() that copies regular files.
static void show(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        perror(path);
        return;
    }
    struct stat st;
    if (fstat(fd, &st) < 0) die("fstat");
    printf("==> %s, size by fstat(): %lld <==\n", path,
           (long long) st.st_size);
    fflush(stdout);
    long long n = copyFd(fd, STDOUT_FILENO);
    printf("(read() returned %lld bytes in all)\n\n", n);
    close(fd);
}

//----------------------------------------------------------------------

// Main function: Read the files in /proc and /sys named on the command
// line, or a few examples, with open() and read(). These files are not
// stored anywhere: the kernel writes their text when they are read. So
// their size from fstat() means nothing (0 in /proc, 4096 in /sys), and
// the only way to read them is the usual one, until read() returns 0.
int main(int argc, char *argv[]) {
    if (argc > 1) {
        for (int i = 1; i < argc; i++) show(argv[i]);
        return 0;
    }
    show("/proc/version");
    show("/proc/uptime");
    show("/proc/self/fdinfo/0");
    show("/sys/class/net/lo/mtu");
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 18_proc 18_proc.c ../lib/fdio.c -I../lib
// ./18_proc
// ==> /proc/version, size by fstat(): 0 <==
// Linux version 6.12.54-linuxkit (root@buildkitsandbox) (gcc ... 2025
// (read() returned 168 bytes in all)
//
// ==> /proc/uptime, size by fstat(): 0 <==
// 54.93 395.52
// (read() returned 13 bytes in all)
//
// ==> /proc/self/fdinfo/0, size by fstat(): 0 <==
// pos:	0
// flags:	0400002
// mnt_id:	142
// ino:	5
// (read() returned 41 bytes in all)
//
// ==> /sys/class/net/lo/mtu, size by fstat(): 4096 <==
// 65536
// (read() returned 6 bytes in all)
//
// ./18_proc /proc/self/status /proc/cpuinfo
