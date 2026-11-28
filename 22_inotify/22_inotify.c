//----------------------------------------------------------------------
// 22_inotify.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "22_inotify needs Linux: inotify is a Linux system "
                    "call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#define _GNU_SOURCE  // for mkdtemp()
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/inotify.h>
#include <sys/wait.h>
#include "fdio.h"

#define MASK (IN_CREATE | IN_MODIFY | IN_CLOSE_WRITE | IN_MOVED_FROM | \
              IN_MOVED_TO | IN_DELETE | IN_DELETE_SELF)

// In the Linux kernel (v7.3):
//   fs/notify/inotify/inotify_user.c:707  SYSCALL_DEFINE1(inotify_init1, ...)
//   fs/notify/inotify/inotify_user.c:699  an anonymous inode, "inotify".
//   fs/notify/inotify/inotify_user.c:717  SYSCALL_DEFINE3(inotify_add_watch, ...)
//   fs/notify/inotify/inotify_user.c:249  inotify_read(): waits for events
//   fs/notify/inotify/inotify_user.c:199  and copy_event_to_user() copies
//                         each one as a struct inotify_event plus a name.
//   fs/notify/inotify/inotify_user.c:357  inotify_fops

//----------------------------------------------------------------------

// Print one event: its kinds and the file name, if any.
static void printEvent(const struct inotify_event *e) {
    static const struct { uint32_t bit; const char *name; } kinds[] = {
        { IN_CREATE, "CREATE" },         { IN_MODIFY, "MODIFY" },
        { IN_CLOSE_WRITE, "CLOSE_WRITE" }, { IN_MOVED_FROM, "MOVED_FROM" },
        { IN_MOVED_TO, "MOVED_TO" },     { IN_DELETE, "DELETE" },
        { IN_DELETE_SELF, "DELETE_SELF" }, { IN_IGNORED, "IGNORED" },
        { IN_ISDIR, "ISDIR" },
    };
    printf("  ");
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        if (e->mask & kinds[i].bit) printf("%s ", kinds[i].name);
    }
    printf("%s\n", e->len > 0 ? e->name : "(the directory itself)");
}

// Make some changes in dir, then remove it.
static void makeChanges(const char *dir) {
    char a[300], b[300];
    snprintf(a, sizeof a, "%s/a.txt", dir);
    snprintf(b, sizeof b, "%s/b.txt", dir);
    int fd = open(a, O_WRONLY | O_CREAT, 0644);
    if (fd < 0) die(a);
    writeAll(fd, "hi\n", 3);
    close(fd);
    if (rename(a, b) < 0) die("rename");
    if (unlink(b) < 0) die("unlink");
    if (rmdir(dir) < 0) die("rmdir");
}

//----------------------------------------------------------------------

// Main function: Watch the directory named on the command line, or a
// new temporary one, and print what happens in it. The events come
// from read() on an inotify descriptor, several at a time, each a
// struct inotify_event followed by a file name. With no argument, a
// child process creates, writes, renames and deletes a file, then
// removes the directory, which ends the watch.
int main(int argc, char *argv[]) {
    char tmp[] = "/tmp/inotify-demo-XXXXXX";
    bool demo = (argc < 2);
    const char *dir = demo ? mkdtemp(tmp) : argv[1];
    if (dir == NULL) die("mkdtemp");

    int ifd = inotify_init1(0);
    if (ifd < 0) die("inotify_init1");
    if (inotify_add_watch(ifd, dir, MASK) < 0) die(dir);
    printf("watching %s with fd %d (%s)\n", dir, ifd, fdTypeName(ifd));
    fflush(stdout);

    pid_t pid = -1;
    if (demo) {
        pid = fork();
        if (pid < 0) die("fork");
        if (pid == 0) {
            makeChanges(dir);
            exit(EXIT_SUCCESS);
        }
    }

    // The buffer must be aligned for struct inotify_event.
    char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
    bool done = false;
    while (!done) {
        ssize_t n = read(ifd, buf, sizeof buf);
        if (n <= 0) die("read");
        printf("read() returned %zd bytes:\n", n);
        const struct inotify_event *e;
        for (char *p = buf; p < buf + n; p += sizeof *e + e->len) {
            e = (const struct inotify_event *) p;
            printEvent(e);
            if (e->mask & IN_IGNORED) done = true;  // the watch is gone
        }
        fflush(stdout);
    }
    if (demo) waitpid(pid, NULL, 0);
    close(ifd);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 22_inotify 22_inotify.c ../lib/fdio.c -I../lib
// ./22_inotify
// watching /tmp/inotify-demo-IjYR97 with fd 3 (anonymous inode)
// read() returned 32 bytes:
//   CREATE a.txt
// read() returned 64 bytes:
//   MODIFY a.txt
//   CLOSE_WRITE a.txt
// read() returned 96 bytes:
//   MOVED_FROM a.txt
//   MOVED_TO b.txt
//   DELETE b.txt
// read() returned 32 bytes:
//   DELETE_SELF (the directory itself)
//   IGNORED (the directory itself)
//
// How the events are split between reads changes from run to run.
// To watch a directory of your own, and change it from another terminal:
// ./22_inotify /tmp
