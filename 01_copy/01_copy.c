//----------------------------------------------------------------------
// 01_copy.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define BUF_SIZE 4096

// In the Linux kernel (v7.3):
//   fs/open.c:1434        SYSCALL_DEFINE4(openat, ...): open() ends here.
//   fs/open.c:967         f->f_op = fops_get(inode->i_fop): open() looks
//                         up the table of functions for this kind of file
//                         and stores it in the struct file.
//   include/linux/fs.h:1919  struct file_operations: that table.
//   fs/read_write.c:723   SYSCALL_DEFINE3(read, ...) calls ksys_read(),
//   fs/read_write.c:571   and vfs_read() calls file->f_op->read or
//                         file->f_op->read_iter: the table's function.
//   fs/read_write.c:747   SYSCALL_DEFINE3(write, ...) works the same way.
//   fs/open.c:1545        SYSCALL_DEFINE1(close, ...)

//----------------------------------------------------------------------

// Main function: Copy the file named by the first command-line
// argument to the file named by the second, using only open(), read(),
// write() and close(). Neither name has to be a regular file: it can be
// /dev/stdin, /dev/stdout, /dev/null, /dev/tty or a FIFO, and the loop
// does not change.
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s source destination\n", argv[0]);
        return EXIT_FAILURE;
    }

    int in = open(argv[1], O_RDONLY);
    if (in < 0) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }

    // Create the destination if needed, with permissions rw-rw-rw-
    // minus the umask. O_TRUNC empties an existing regular file and is
    // ignored for devices and FIFOs.
    int out = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (out < 0) {
        perror(argv[2]);
        return EXIT_FAILURE;
    }

    // read() returns the number of bytes read, 0 at end of file and -1
    // on error. A write() to a pipe or socket can write fewer bytes than
    // asked. To keep this loop short it treats that as an error;
    // writeAll() in ../lib/fdio.c writes the rest instead.
    char buf[BUF_SIZE];
    ssize_t n;
    while ((n = read(in, buf, sizeof buf)) > 0) {
        if (write(out, buf, (size_t) n) != n) {
            perror("write");
            return EXIT_FAILURE;
        }
    }
    if (n < 0) {
        perror("read");
        return EXIT_FAILURE;
    }

    if (close(in) < 0 || close(out) < 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 01_copy 01_copy.c
// echo "hello, file" > a.txt
// ./01_copy a.txt b.txt
// cat b.txt
// hello, file
// ./01_copy a.txt /dev/stdout
// hello, file
// echo "hello, pipe" | ./01_copy /dev/stdin /dev/stdout
// hello, pipe
// ./01_copy a.txt /dev/null
// ./01_copy /dev/tty out.txt
// (type some lines, then Ctrl-D; out.txt holds what you typed)
