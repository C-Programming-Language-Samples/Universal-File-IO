//----------------------------------------------------------------------
// fdio.c
//----------------------------------------------------------------------

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fdio.h"

#define BUF_SIZE 8192

//----------------------------------------------------------------------

void die(const char *msg) {
    perror(msg);
    exit(EXIT_FAILURE);
}

//----------------------------------------------------------------------

ssize_t writeAll(int fd, const void *buf, size_t n) {
    const char *p = buf;
    size_t left = n;
    while (left > 0) {
        ssize_t written = write(fd, p, left);
        if (written < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        p += written;
        left -= (size_t) written;
    }
    return (ssize_t) n;
}

//----------------------------------------------------------------------

long long copyFd(int in, int out) {
    char buf[BUF_SIZE];
    long long total = 0;
    for (;;) {
        ssize_t n = read(in, buf, sizeof buf);
        if (n == 0) return total;
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (writeAll(out, buf, (size_t) n) < 0) return -1;
        total += n;
    }
}

//----------------------------------------------------------------------

const char *fdTypeName(int fd) {
    struct stat st;
    if (fstat(fd, &st) < 0) {
        return (errno == EBADF) ? "not open" : "unknown";
    }
    switch (st.st_mode & S_IFMT) {
        case S_IFREG:  return "regular file";
        case S_IFDIR:  return "directory";
        case S_IFCHR:  return "character device";
        case S_IFBLK:  return "block device";
        case S_IFIFO:  return "pipe or FIFO";
        case S_IFSOCK: return "socket";
        case S_IFLNK:  return "symbolic link";
        // Linux gives eventfd, timerfd, signalfd, inotify and epoll
        // descriptors an inode with no file type at all.
        case 0:        return "anonymous inode";
        default:       return "unknown";
    }
}
