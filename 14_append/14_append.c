//----------------------------------------------------------------------
// 14_append.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "fdio.h"

#define WRITERS 4
#define RECORDS 5000
#define RECORD_SIZE 8

// In the Linux kernel (v7.3):
//   fs/read_write.c:1737  generic_write_checks_count(): for a file opened
//   fs/read_write.c:1748  with O_APPEND, the kernel sets the write
//                         position to the file size inside write(), while
//                         it holds the inode lock. No other write can
//                         come between finding the end and writing there.
//   fs/fcntl.c:37         SETFL_MASK: O_APPEND can also be switched on
//                         later with fcntl(F_SETFL).

//----------------------------------------------------------------------

// Start WRITERS processes that each open path on their own and add
// RECORDS records at the end of the file, then return how many records
// the file holds. With append, they open with O_APPEND; otherwise they
// seek to the end with lseek() before each write().
static long long run(const char *path, bool append) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) die(path);
    close(fd);

    // Empty the stdout buffer first. Otherwise each child gets a copy
    // of the text in it and prints it again (see 03_buffering).
    fflush(stdout);
    for (int w = 0; w < WRITERS; w++) {
        pid_t pid = fork();
        if (pid < 0) die("fork");
        if (pid == 0) {
            int flags = O_WRONLY | (append ? O_APPEND : 0);
            int f = open(path, flags);
            if (f < 0) die(path);
            char rec[RECORD_SIZE + 1];
            for (int i = 0; i < RECORDS; i++) {
                snprintf(rec, sizeof rec, "%d:%05d\n", w, i);
                if (!append) lseek(f, 0, SEEK_END);
                // Another process can write between lseek() and write().
                writeAll(f, rec, RECORD_SIZE);
            }
            close(f);
            _exit(EXIT_SUCCESS);  // leave stdio alone: just stop
        }
    }
    for (int w = 0; w < WRITERS; w++) wait(NULL);

    struct stat st;
    if (stat(path, &st) < 0) die("stat");
    return (long long) st.st_size / RECORD_SIZE;
}

//----------------------------------------------------------------------

// Main function: Let several processes add records to the end of one
// file at the same time, first with lseek() to the end before each
// write(), then with O_APPEND. Records are lost in the first case,
// because each process can overwrite what another one wrote after its
// lseek(). With O_APPEND, finding the end and writing are one step.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }
    long long expected = (long long) WRITERS * RECORDS;
    printf("%d processes write %d records each: %lld expected\n",
           WRITERS, RECORDS, expected);

    long long n = run(argv[1], false);
    printf("lseek(SEEK_END) + write(): %6lld records, %lld lost\n",
           n, expected - n);
    n = run(argv[1], true);
    printf("O_APPEND + write():        %6lld records, %lld lost\n",
           n, expected - n);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 14_append 14_append.c ../lib/fdio.c -I../lib
// ./14_append log.txt
// 4 processes write 5000 records each: 20000 expected
// lseek(SEEK_END) + write():   9622 records, 10378 lost
// O_APPEND + write():         20000 records, 0 lost
//
// The number lost with lseek() changes from run to run.
