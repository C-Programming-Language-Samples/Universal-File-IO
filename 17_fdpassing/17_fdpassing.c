//----------------------------------------------------------------------
// 17_fdpassing.c
//----------------------------------------------------------------------

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   net/core/scm.c:191    __scm_send(): a message with SCM_RIGHTS
//   net/core/scm.c:69     scm_fp_copy() turns each descriptor number
//                         into its struct file, with fget().
//   net/unix/af_unix.c:1943  unix_attach_fds(): the struct file pointers
//                         travel with the message.
//   net/core/scm.c:378    scm_detach_fds() -> scm_recv_one_fd() (line
//                         354): the receiver gets a new descriptor number
//                         for the same struct file.

//----------------------------------------------------------------------

// Send descriptor fd over the UNIX domain socket sock.
static void sendFd(int sock, int fd) {
    char byte = 'F';  // a message must carry at least one byte of data
    struct iovec iov = { &byte, 1 };
    union {  // a buffer correctly aligned for a cmsghdr
        char buf[CMSG_SPACE(sizeof(int))];
        struct cmsghdr align;
    } control;
    memset(&control, 0, sizeof control);

    struct msghdr msg;
    memset(&msg, 0, sizeof msg);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control.buf;
    msg.msg_controllen = sizeof control.buf;

    struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
    c->cmsg_level = SOL_SOCKET;
    c->cmsg_type = SCM_RIGHTS;
    c->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(c), &fd, sizeof(int));
    if (sendmsg(sock, &msg, 0) < 0) die("sendmsg");
}

// Receive a descriptor from the UNIX domain socket sock and return it.
static int recvFd(int sock) {
    char byte;
    struct iovec iov = { &byte, 1 };
    union {
        char buf[CMSG_SPACE(sizeof(int))];
        struct cmsghdr align;
    } control;

    struct msghdr msg;
    memset(&msg, 0, sizeof msg);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control.buf;
    msg.msg_controllen = sizeof control.buf;
    if (recvmsg(sock, &msg, 0) <= 0) die("recvmsg");

    struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
    if (c == NULL || c->cmsg_type != SCM_RIGHTS) {
        fprintf(stderr, "no descriptor in the message\n");
        exit(EXIT_FAILURE);
    }
    int fd;
    memcpy(&fd, CMSG_DATA(c), sizeof(int));
    return fd;
}

//----------------------------------------------------------------------

// Main function: Fork. The child opens the file named on the command
// line and sends the open descriptor to the parent through a UNIX
// domain socket; the parent never opens the file, yet reads it. What
// travels is the open file itself, so this works for any descriptor: a
// file, a pipe, a socket or a terminal.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0) die("socketpair");
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0) die("fork");
    if (pid == 0) {
        close(sv[0]);
        // Use a high number so the two processes' numbers differ.
        int fd = open(argv[1], O_RDONLY);
        if (fd < 0) die(argv[1]);
        if (dup2(fd, 10) < 0) die("dup2");
        close(fd);
        printf("child:  opened %s as fd 10 and sends it\n", argv[1]);
        fflush(stdout);
        sendFd(sv[1], 10);
        close(10);  // the parent's copy stays open
        exit(EXIT_SUCCESS);
    }

    close(sv[1]);
    int fd = recvFd(sv[0]);
    waitpid(pid, NULL, 0);
    printf("parent: received it as fd %d (%s); its contents:\n", fd,
           fdTypeName(fd));
    fflush(stdout);
    copyFd(fd, STDOUT_FILENO);
    close(fd);
    close(sv[0]);
    return 0;
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 17_fdpassing 17_fdpassing.c ../lib/fdio.c -I../lib
// echo "only the child opened me" > secret.txt
// ./17_fdpassing secret.txt
// child:  opened secret.txt as fd 10 and sends it
// parent: received it as fd 4 (regular file); its contents:
// only the child opened me
