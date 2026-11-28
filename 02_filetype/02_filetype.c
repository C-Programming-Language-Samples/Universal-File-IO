//----------------------------------------------------------------------
// 02_filetype.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   fs/stat.c:546         SYSCALL_DEFINE2(newfstat, ...): fstat() ends
//                         here and copies the inode's i_mode, which holds
//                         the file type, into struct stat.
//   fs/open.c:967         f->f_op = fops_get(inode->i_fop): each type of
//                         file brings its own struct file_operations.
//   fs/anon_inodes.c:33   "User space expects anonymous inodes to have no
//                         file type in st_mode": eventfd and friends.

//----------------------------------------------------------------------

// Main function: Print the kind of file that each of the standard
// descriptors 0, 1 and 2 refers to, then the kind of each file named on
// the command line. The shell chooses what 0, 1 and 2 are with
// redirections; the program reads and writes them the same way
// whatever they turn out to be. The report goes to standard error, so
// that redirecting standard output does not hide it.
int main(int argc, char *argv[]) {
    const char *names[] = { "standard input", "standard output",
                            "standard error" };
    for (int fd = 0; fd <= 2; fd++) {
        fprintf(stderr, "fd %d (%s): %s%s\n", fd, names[fd],
                fdTypeName(fd), isatty(fd) ? ", a terminal" : "");
    }

    for (int i = 1; i < argc; i++) {
        // O_NONBLOCK stops open() from waiting for a writer when the
        // file is a FIFO.
        int fd = open(argv[i], O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            perror(argv[i]);
            continue;
        }
        fprintf(stderr, "%s: %s\n", argv[i], fdTypeName(fd));
        close(fd);
    }
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 02_filetype 02_filetype.c ../lib/fdio.c -I../lib
// ./02_filetype
// fd 0 (standard input): character device, a terminal
// fd 1 (standard output): character device, a terminal
// fd 2 (standard error): character device, a terminal
// echo hi | ./02_filetype > out.txt
// fd 0 (standard input): pipe or FIFO
// fd 1 (standard output): regular file
// fd 2 (standard error): character device, a terminal
// ./02_filetype < /dev/null 02_filetype.c /dev/null /tmp
// fd 0 (standard input): character device
// fd 1 (standard output): character device, a terminal
// fd 2 (standard error): character device, a terminal
// 02_filetype.c: regular file
// /dev/null: character device
// /tmp: directory
