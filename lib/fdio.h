//----------------------------------------------------------------------
// fdio.h
//----------------------------------------------------------------------

#ifndef FDIO_H
#define FDIO_H

#include <stddef.h>
#include <sys/types.h>

// Helpers for file descriptors. None of them asks what kind of file a
// descriptor refers to. They work the same on regular files, pipes,
// FIFOs, sockets, terminals and devices, because read() and write() do.

// Print msg and the error in errno to standard error, then exit.
void die(const char *msg);

// Write all n bytes of buf to fd. A write() to a pipe, socket or
// terminal can write fewer bytes than asked; this function calls
// write() again for the rest, and again after a signal interrupts it.
// Return n, or -1 on error.
ssize_t writeAll(int fd, const void *buf, size_t n);

// Copy bytes from in to out until read() returns 0 (end of file).
// Return the number of bytes copied, or -1 on error.
long long copyFd(int in, int out);

// Return a name for the kind of file fd refers to, such as
// "regular file", "pipe or FIFO", "socket" or "character device".
const char *fdTypeName(int fd);

#endif
