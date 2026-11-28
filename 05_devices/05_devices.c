//----------------------------------------------------------------------
// 05_devices.c
//----------------------------------------------------------------------

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "fdio.h"

// In the Linux kernel (v7.3), drivers/char/mem.c holds these devices.
// Each one is just a struct file_operations with tiny functions:
//   drivers/char/mem.c:409   read_null() returns 0: always end of file.
//   drivers/char/mem.c:415   write_null() returns count: "all written".
//   drivers/char/mem.c:450   read_iter_zero() fills the buffer with zeros.
//   drivers/char/mem.c:553   write_full() returns -ENOSPC: "disk full".
//   drivers/char/mem.c:697   devlist[]: minor 3 is null, 5 zero, 7 full.
//   drivers/char/random.c:1448  urandom_read_iter()

//----------------------------------------------------------------------

// Print the result of a read() or write() and, for reads, the bytes.
static void report(const char *path, const char *op, size_t asked,
                   ssize_t got, const unsigned char *buf) {
    int err = errno;  // save it before printf() can change it
    printf("%-13s %-5s %4zu bytes -> ", path, op, asked);
    if (got < 0) {
        printf("-1, %s\n", strerror(err));
        return;
    }
    printf("%zd", got);
    if (buf != NULL && got > 0) {
        printf(":");
        for (ssize_t i = 0; i < got; i++) printf(" %02x", buf[i]);
    }
    if (buf != NULL && got == 0) printf(" (end of file)");
    printf("\n");
}

// Open path, read n bytes from it and report the result.
static void tryRead(const char *path, size_t n) {
    unsigned char buf[16];
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("%-13s not available: %s\n", path, strerror(errno));
        return;
    }
    report(path, "read", n, read(fd, buf, n), buf);
    close(fd);
}

// Open path, write n bytes to it and report the result.
static void tryWrite(const char *path, size_t n) {
    char buf[1000];
    memset(buf, 'x', sizeof buf);
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        printf("%-13s not available: %s\n", path, strerror(errno));
        return;
    }
    report(path, "write", n, write(fd, buf, n), NULL);
    close(fd);
}

//----------------------------------------------------------------------

// Main function: Read from and write to the special files in /dev with
// the same open(), read() and write() used for regular files. There
// is no data on any disk behind them: each read() and write() calls a
// small function in a device driver. (/dev/full exists only on Linux.)
int main(void) {
    tryWrite("/dev/null", 1000);
    tryRead("/dev/null", 16);
    tryRead("/dev/zero", 16);
    tryRead("/dev/urandom", 16);
    tryRead("/dev/full", 16);
    tryWrite("/dev/full", 1);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 05_devices 05_devices.c ../lib/fdio.c -I../lib
// ./05_devices
// /dev/null     write 1000 bytes -> 1000
// /dev/null     read    16 bytes -> 0 (end of file)
// /dev/zero     read    16 bytes -> 16: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
// /dev/urandom  read    16 bytes -> 16: 9c 3e 51 0a d7 f2 6b 18 c4 77 e0 2d 85 b9 13 4f
// /dev/full     read    16 bytes -> 16: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
// /dev/full     write    1 bytes -> -1, No space left on device
//
// On macOS the last two lines are:
// /dev/full     not available: No such file or directory
// /dev/full     not available: No such file or directory
