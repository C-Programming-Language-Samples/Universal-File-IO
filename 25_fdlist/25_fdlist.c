//----------------------------------------------------------------------
// 25_fdlist.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "25_fdlist needs Linux: it uses /proc and Linux-only "
                    "descriptors.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for memfd_create()
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include "fdio.h"

#define MAX_FD 64

// In the Linux kernel (v7.3):
//   fs/proc/fd.c:174      proc_fd_link(): readlink() of /proc/self/fd/N
//                         gives the path of the descriptor's struct file.
//                         Files with no path get a made-up name:
//   fs/pipe.c:957         pipefs_dname():  "pipe:[inode]"
//   net/socket.c:393      sockfs_dname():  "socket:[inode]"
//   fs/anon_inodes.c:74   anon_inodefs_dname(): "anon_inode:" + the name
//                         from fs/eventfd.c:404, fs/timerfd.c:465,
//                         fs/signalfd.c:275, fs/eventpoll.c:2515 and
//                         fs/notify/inotify/inotify_user.c:699.
//   mm/memfd.c:339        "memfd:" + the name given to memfd_create().

static const char *label[MAX_FD];

//----------------------------------------------------------------------

// Remember what made descriptor fd, or exit if making it failed.
static void note(int fd, const char *what) {
    if (fd < 0) die(what);
    if (fd < MAX_FD) label[fd] = what;
}

//----------------------------------------------------------------------

// Main function: Open one descriptor of every kind this chapter uses,
// then list all of the process's descriptors with what /proc/self/fd
// says about each. One table of small integers holds files,
// directories, devices, pipes, sockets, timers, signals, counters,
// file system watches, epoll instances and memory files, and read(),
// write() and close() take any of them.
int main(void) {
    label[0] = "standard input";
    label[1] = "standard output";
    label[2] = "standard error";

    note(open("/etc/passwd", O_RDONLY), "open() a file");
    note(open("/tmp", O_RDONLY | O_DIRECTORY), "open() a directory");
    note(open("/dev/null", O_RDWR), "open() a device");
    int p[2];
    if (pipe(p) < 0) die("pipe");
    note(p[0], "pipe(), read end");
    note(p[1], "pipe(), write end");
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0) die("socketpair");
    note(sv[0], "socketpair()");
    note(sv[1], "socketpair()");
    note(socket(AF_INET, SOCK_STREAM, 0), "socket(), TCP");
    note(eventfd(0, 0), "eventfd()");
    note(timerfd_create(CLOCK_MONOTONIC, 0), "timerfd_create()");
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGUSR1);
    note(signalfd(-1, &mask, 0), "signalfd()");
    note(inotify_init1(0), "inotify_init1()");
    note(epoll_create1(0), "epoll_create1()");
    note(memfd_create("demo", 0), "memfd_create()");

    printf("%-3s %-19s %-24s %s\n", "fd", "made by",
           "/proc/self/fd/N points to", "fstat() type");
    for (int fd = 0; fd < MAX_FD; fd++) {
        char link[32], target[256];
        snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
        ssize_t len = readlink(link, target, sizeof target - 1);
        if (len < 0) continue;  // fd is not open
        target[len] = '\0';
        printf("%-3d %-19s %-24s %s\n", fd, label[fd] ? label[fd] : "?",
               target, fdTypeName(fd));
    }
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 25_fdlist 25_fdlist.c ../lib/fdio.c -I../lib
// ./25_fdlist
// fd  made by             /proc/self/fd/N points to fstat() type
// 0   standard input      /dev/pts/0               character device
// 1   standard output     /dev/pts/0               character device
// 2   standard error      /dev/pts/0               character device
// 3   open() a file       /etc/passwd              regular file
// 4   open() a directory  /tmp                     directory
// 5   open() a device     /dev/null                character device
// 6   pipe(), read end    pipe:[28815]             pipe or FIFO
// 7   pipe(), write end   pipe:[28815]             pipe or FIFO
// 8   socketpair()        socket:[28816]           socket
// 9   socketpair()        socket:[28817]           socket
// 10  socket(), TCP       socket:[28818]           socket
// 11  eventfd()           anon_inode:[eventfd]     anonymous inode
// 12  timerfd_create()    anon_inode:[timerfd]     anonymous inode
// 13  signalfd()          anon_inode:[signalfd]    anonymous inode
// 14  inotify_init1()     anon_inode:inotify       anonymous inode
// 15  epoll_create1()     anon_inode:[eventpoll]   anonymous inode
// 16  memfd_create()      /memfd:demo (deleted)    regular file
