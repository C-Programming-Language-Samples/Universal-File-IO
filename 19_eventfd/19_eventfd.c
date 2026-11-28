//----------------------------------------------------------------------
// 19_eventfd.c
//----------------------------------------------------------------------

#ifndef __linux__
#include <stdio.h>
int main(void) {
    fprintf(stderr, "19_eventfd needs Linux: eventfd() is a Linux system "
                    "call.\nSee ../README.md to run it in Docker.\n");
    return 1;
}
#else

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/eventfd.c:414      SYSCALL_DEFINE2(eventfd2, ...) -> do_eventfd():
//   fs/eventfd.c:404      an anonymous inode named "[eventfd]" with
//   fs/eventfd.c:302      eventfd_fops.
//   fs/eventfd.c:247      eventfd_write(): exactly 8 bytes, or -EINVAL;
//                         adds the value to the counter.
//   fs/eventfd.c:214      eventfd_read(): waits while the counter is 0
//                         (or -EAGAIN with O_NONBLOCK), then returns it
//   fs/eventfd.c:180      and subtracts it: the whole count, or 1 in
//                         EFD_SEMAPHORE mode.

//----------------------------------------------------------------------

// Add value to the counter of eventfd fd.
static void add(int fd, uint64_t value) {
    if (write(fd, &value, sizeof value) != sizeof value) die("write");
}

// Read the counter of eventfd fd and print the result.
static void take(const char *who, int fd) {
    uint64_t value;
    if (read(fd, &value, sizeof value) == sizeof value) {
        printf("%s: read() = %llu\n", who, (unsigned long long) value);
    } else {
        printf("%s: read() failed: %s\n", who, strerror(errno));
    }
}

//----------------------------------------------------------------------

// Main function: Create an eventfd, a 64-bit counter inside the kernel
// that is used through a file descriptor. A child process adds 1, 2
// and 3 to it with write(); the parent reads 6 with read(), which also
// sets the counter back to 0. Then show the rules: reads of an empty
// counter, writes of the wrong size, and the EFD_SEMAPHORE mode.
int main(void) {
    int efd = eventfd(0, 0);
    if (efd < 0) die("eventfd");
    printf("eventfd: fd %d (%s)\n", efd, fdTypeName(efd));
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        for (uint64_t v = 1; v <= 3; v++) {
            add(efd, v);
            printf("child:  write(%llu)\n", (unsigned long long) v);
        }
        exit(EXIT_SUCCESS);
    }
    waitpid(pid, NULL, 0);
    take("parent", efd);

    // The counter is 0 now. Without EFD_NONBLOCK this read would wait.
    int nb = eventfd(0, EFD_NONBLOCK);
    if (nb < 0) die("eventfd");
    take("empty, non-blocking", nb);
    uint32_t small = 1;
    if (write(nb, &small, sizeof small) < 0) {
        printf("write() of 4 bytes: %s\n", strerror(errno));
    }
    close(nb);

    // As a semaphore, each read() takes 1 from the counter.
    int sem = eventfd(3, EFD_SEMAPHORE | EFD_NONBLOCK);
    if (sem < 0) die("eventfd");
    printf("semaphore with count 3:\n");
    for (int i = 0; i < 4; i++) take("  ", sem);
    close(sem);
    close(efd);
    return 0;
}

#endif

//----------------------------------------------------------------------

// Compile and run (on Linux):
// gcc -o 19_eventfd 19_eventfd.c ../lib/fdio.c -I../lib
// ./19_eventfd
// eventfd: fd 3 (anonymous inode)
// child:  write(1)
// child:  write(2)
// child:  write(3)
// parent: read() = 6
// empty, non-blocking: read() failed: Resource temporarily unavailable
// write() of 4 bytes: Invalid argument
// semaphore with count 3:
//   : read() = 1
//   : read() = 1
//   : read() = 1
//   : read() failed: Resource temporarily unavailable
