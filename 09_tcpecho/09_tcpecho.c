//----------------------------------------------------------------------
// 09_tcpecho.c
//----------------------------------------------------------------------

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   net/socket.c:1830     SYSCALL_DEFINE3(socket, ...)
//   net/socket.c:1979     bind, net/socket.c:2017 listen,
//   net/socket.c:2125     accept: returns a new descriptor whose struct
//                         file uses socket_file_ops (net/socket.c:157).
//   net/socket.c:1226     sock_read_iter() -> sock_recvmsg() ->
//   net/ipv4/tcp.c:2932   tcp_recvmsg()
//   net/socket.c:1247     sock_write_iter() -> sock_sendmsg() ->
//   net/ipv4/tcp.c:1446   tcp_sendmsg()

//----------------------------------------------------------------------

// Main function: Listen on the TCP port given on the command line, on
// the loopback address 127.0.0.1 only, and echo back whatever each
// client sends. The echo is copyFd(client, client): the same loop that
// copies a file, with one socket as both input and output. Clients are
// served one at a time. Stop the server with Ctrl-C.
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s port\n", argv[0]);
        return EXIT_FAILURE;
    }
    int port = atoi(argv[1]);

    // A client that disconnects while we write would raise SIGPIPE.
    signal(SIGPIPE, SIG_IGN);

    int server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) die("socket");
    int on = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short) port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(server, (struct sockaddr *) &addr, sizeof addr) < 0) {
        die("bind");
    }
    if (listen(server, 8) < 0) die("listen");
    printf("echo server on 127.0.0.1:%d (fd %d, %s)\n", port, server,
           fdTypeName(server));
    fflush(stdout);

    for (;;) {
        struct sockaddr_in peer;
        socklen_t len = sizeof peer;
        int client = accept(server, (struct sockaddr *) &peer, &len);
        if (client < 0) die("accept");
        printf("client %s:%d connected on fd %d\n",
               inet_ntoa(peer.sin_addr), ntohs(peer.sin_port), client);
        fflush(stdout);

        long long n = copyFd(client, client);
        printf("client disconnected after %lld bytes\n", n);
        fflush(stdout);
        close(client);
    }
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 09_tcpecho 09_tcpecho.c ../lib/fdio.c -I../lib
// ./09_tcpecho 8080
// echo server on 127.0.0.1:8080 (fd 3, socket)
//
// In another terminal (type lines, Ctrl-D to disconnect):
// nc 127.0.0.1 8080
// hello
// hello
//
// The server prints:
// client 127.0.0.1:52611 connected on fd 4
// client disconnected after 6 bytes
