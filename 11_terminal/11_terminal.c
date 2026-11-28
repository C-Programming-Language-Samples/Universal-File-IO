//----------------------------------------------------------------------
// 11_terminal.c
//----------------------------------------------------------------------

#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include "fdio.h"

// In the Linux kernel (v7.3):
//   drivers/tty/tty_io.c:459   tty_fops: the terminal's file_operations.
//   drivers/tty/tty_io.c:903   tty_read() hands the read to the line
//   drivers/tty/tty_io.c:923   discipline: ld->ops->read.
//   drivers/tty/n_tty.c:2184   n_tty_read(): in canonical mode (ICANON) it
//                              collects a whole line, handles Backspace,
//                              and returns only after Enter.
//   drivers/tty/n_tty.c:1774   n_tty_set_termios(): where tcsetattr()
//                              switches the mode.

static int tty = -1;
static struct termios saved;

//----------------------------------------------------------------------

// Put the terminal back the way it was.
static void restore(void) {
    tcsetattr(tty, TCSAFLUSH, &saved);
}

// Write a string to the terminal.
static void say(const char *s) {
    writeAll(tty, s, strlen(s));
}

//----------------------------------------------------------------------

// Main function: Open the terminal itself, /dev/tty, and read from it
// in two modes. In canonical mode, the normal one, read() returns once
// per line, after Enter. In non-canonical mode, without echo, read()
// returns each key as soon as it is pressed; keys such as the arrows
// arrive as several bytes. Press q to stop.
int main(void) {
    tty = open("/dev/tty", O_RDWR);
    if (tty < 0) die("/dev/tty");
    if (tcgetattr(tty, &saved) < 0) die("tcgetattr");
    atexit(restore);

    char buf[256];
    say("Canonical mode. Type a line and press Enter:\n");
    ssize_t n = read(tty, buf, sizeof buf);
    if (n < 0) die("read");
    char line[300];
    snprintf(line, sizeof line, "read() returned %zd bytes at once\n\n", n);
    say(line);

    struct termios raw = saved;
    raw.c_lflag &= ~(tcflag_t) (ICANON | ECHO);  // no line editing, no echo
    raw.c_cc[VMIN] = 1;   // read() returns after at least 1 byte
    raw.c_cc[VTIME] = 0;  // and waits as long as it takes
    if (tcsetattr(tty, TCSAFLUSH, &raw) < 0) die("tcsetattr");

    say("Non-canonical mode. Press keys, q to quit:\n");
    for (;;) {
        n = read(tty, buf, sizeof buf);
        if (n <= 0) break;
        int len = snprintf(line, sizeof line, "read() returned %zd byte%s:",
                           n, n == 1 ? "" : "s");
        for (ssize_t i = 0; i < n && len < 250; i++) {
            unsigned char ch = (unsigned char) buf[i];
            len += snprintf(line + len, sizeof line - (size_t) len,
                            isprint(ch) ? " '%c'" : " %d", ch);
        }
        snprintf(line + len, sizeof line - (size_t) len, "\n");
        say(line);
        if (n == 1 && buf[0] == 'q') break;
    }
    return 0;  // atexit() runs restore()
}

//----------------------------------------------------------------------

// Compile and run:
// gcc -o 11_terminal 11_terminal.c ../lib/fdio.c -I../lib
// ./11_terminal
// Canonical mode. Type a line and press Enter:
// hello
// read() returned 6 bytes at once
//
// Non-canonical mode. Press keys, q to quit:
// read() returned 1 byte: 'a'
// read() returned 1 byte: 10
// read() returned 3 bytes: 27 '[' 'A'
// read() returned 1 byte: 'q'
//
// (a, Enter, the up arrow, q.) The program opens /dev/tty, so it talks
// to the terminal even when standard input and output are redirected:
// ./11_terminal < /dev/null > /dev/null
