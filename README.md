Every example here does its input and output through file descriptors, with the same few system calls: `open()`, `read()`, `write()` and `close()`. This is the universal I/O model of UNIX. A descriptor can refer to a regular file, a pipe, a socket, a terminal or a device, and on Linux also to a timer, a signal queue, a counter, a file system watch or a file in memory, and these calls do not change. `lib` holds `writeAll()`, `copyFd()` and `fdTypeName()`, which never ask what kind of file they were given; 02 to 25 use them. 01 is the copy loop written out without them.

01 to 17 run on macOS and Linux. 18 to 25 need Linux; on macOS they compile, print a message and exit (see [Linux in Docker](#linux-in-docker)). 09 runs until stopped with Ctrl-C, and 21 until Ctrl-C or `kill`. 11 needs a terminal.

## How read() reaches each kind of file

`open()` looks up the table of functions for the kind of file it opens, a `struct file_operations`, and stores a pointer to it in the new `struct file` ([fs/open.c:967](https://github.com/torvalds/linux/blob/v7.3/fs/open.c#L967)). A descriptor is an index into the process's table of pointers to these. `read()` finds the `struct file` and calls the function from its table ([fs/read_write.c:571](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L571)):

```
read(fd, buf, n)
└── SYSCALL_DEFINE3(read)         fs/read_write.c:723
    └── ksys_read()               fs/read_write.c:705    fd -> struct file, f_pos
        └── vfs_read()            fs/read_write.c:554
            └── file->f_op->read or ->read_iter
                ├── regular file (ext4)  ext4_file_read_iter   fs/ext4/file.c:132
                ├── pipe or FIFO         anon_pipe_read        fs/pipe.c:344
                ├── socket               sock_read_iter        net/socket.c:1226
                ├── terminal             tty_read              drivers/tty/tty_io.c:903
                ├── /dev/null            read_null             drivers/char/mem.c:409
                ├── /dev/zero            read_iter_zero        drivers/char/mem.c:450
                ├── /proc file           seq_read_iter         fs/seq_file.c:172
                ├── eventfd              eventfd_read          fs/eventfd.c:214
                ├── timerfd              timerfd_read_iter     fs/timerfd.c:300
                ├── signalfd             signalfd_read_iter    fs/signalfd.c:201
                └── inotify              inotify_read          fs/notify/inotify/inotify_user.c:249
```

`write()`, `poll()`, `lseek()` and `close()` work the same way, through `.write`/`.write_iter`, `.poll`, `.llseek` and `.release`. The table itself is at [include/linux/fs.h:1919](https://github.com/torvalds/linux/blob/v7.3/include/linux/fs.h#L1919). All line numbers are for the Linux v7.3 release, [github.com/torvalds/linux/tree/v7.3](https://github.com/torvalds/linux/tree/v7.3). Each `.c` file lists the kernel code behind it at the top.

## The examples

| Example | What it shows | Where in the kernel |
| --- | --- | --- |
| [01_copy](01_copy) | Copy with `open()`, `read()`, `write()`, `close()`. Either name can be a file, `/dev/stdin`, `/dev/tty` or a FIFO | [fs/open.c:967](https://github.com/torvalds/linux/blob/v7.3/fs/open.c#L967), [fs/read_write.c:571](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L571) |
| [02_filetype](02_filetype) | What descriptors 0, 1 and 2 are, set by the shell's redirections | [fs/stat.c:546](https://github.com/torvalds/linux/blob/v7.3/fs/stat.c#L546) |
| [03_buffering](03_buffering) | stdio is a buffer on top of `write()`; `fdopen()` on a pipe | [fs/read_write.c:747](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L747) |
| [04_seek](04_seek) | `lseek()`, a file with a hole, `ESPIPE` on a pipe | [fs/read_write.c:387](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L387), [fs/open.c:1007](https://github.com/torvalds/linux/blob/v7.3/fs/open.c#L1007) |
| [05_devices](05_devices) | `/dev/null`, `/dev/zero`, `/dev/urandom`, `/dev/full` | [drivers/char/mem.c:409](https://github.com/torvalds/linux/blob/v7.3/drivers/char/mem.c#L409), [drivers/char/mem.c:553](https://github.com/torvalds/linux/blob/v7.3/drivers/char/mem.c#L553) |
| [06_pipe](06_pipe) | `pipe()` and `fork()`, end of file, `EPIPE` | [fs/pipe.c:344](https://github.com/torvalds/linux/blob/v7.3/fs/pipe.c#L344), [fs/pipe.c:536](https://github.com/torvalds/linux/blob/v7.3/fs/pipe.c#L536) |
| [07_fifo](07_fifo) | A named pipe, opened by its path | [fs/pipe.c:1204](https://github.com/torvalds/linux/blob/v7.3/fs/pipe.c#L1204) |
| [08_socketpair](08_socketpair) | `read()` and `write()` on UNIX domain sockets | [net/socket.c:157](https://github.com/torvalds/linux/blob/v7.3/net/socket.c#L157), [net/socket.c:1226](https://github.com/torvalds/linux/blob/v7.3/net/socket.c#L1226) |
| [09_tcpecho](09_tcpecho) | A TCP echo server that is `copyFd(client, client)` | [net/ipv4/tcp.c:2932](https://github.com/torvalds/linux/blob/v7.3/net/ipv4/tcp.c#L2932) |
| [10_dup2](10_dup2) | `dup()` shares one offset; `dup2()` redirects standard output | [fs/file.c:1292](https://github.com/torvalds/linux/blob/v7.3/fs/file.c#L1292), [include/linux/fs.h:1255](https://github.com/torvalds/linux/blob/v7.3/include/linux/fs.h#L1255) |
| [11_terminal](11_terminal) | Line-at-a-time and key-at-a-time reads from `/dev/tty` | [drivers/tty/tty_io.c:903](https://github.com/torvalds/linux/blob/v7.3/drivers/tty/tty_io.c#L903), [drivers/tty/n_tty.c:2184](https://github.com/torvalds/linux/blob/v7.3/drivers/tty/n_tty.c#L2184) |
| [12_readv](12_readv) | `writev()` and `readv()`: several buffers in one call | [fs/read_write.c:1029](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L1029) |
| [13_pread](13_pread) | `pread()` and `pwrite()` leave the offset alone | [fs/read_write.c:753](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L753) |
| [14_append](14_append) | `O_APPEND` against `lseek()` + `write()` with 4 writers | [fs/read_write.c:1748](https://github.com/torvalds/linux/blob/v7.3/fs/read_write.c#L1748) |
| [15_nonblock](15_nonblock) | `O_NONBLOCK`, `EAGAIN`, pipe capacity, partial writes | [fs/fcntl.c:39](https://github.com/torvalds/linux/blob/v7.3/fs/fcntl.c#L39), [fs/pipe.c:449](https://github.com/torvalds/linux/blob/v7.3/fs/pipe.c#L449) |
| [16_poll](16_poll) | `poll()` on standard input and a pipe at once | [fs/select.c:877](https://github.com/torvalds/linux/blob/v7.3/fs/select.c#L877), [fs/pipe.c:734](https://github.com/torvalds/linux/blob/v7.3/fs/pipe.c#L734) |
| [17_fdpassing](17_fdpassing) | Send an open descriptor to another process | [net/core/scm.c:69](https://github.com/torvalds/linux/blob/v7.3/net/core/scm.c#L69), [net/core/scm.c:378](https://github.com/torvalds/linux/blob/v7.3/net/core/scm.c#L378) |
| [18_proc](18_proc) (Linux) | `/proc` and `/sys`: text made when it is read | [fs/seq_file.c:172](https://github.com/torvalds/linux/blob/v7.3/fs/seq_file.c#L172), [fs/proc/uptime.c:12](https://github.com/torvalds/linux/blob/v7.3/fs/proc/uptime.c#L12) |
| [19_eventfd](19_eventfd) (Linux) | A 64-bit counter you `write()` to and `read()` | [fs/eventfd.c:214](https://github.com/torvalds/linux/blob/v7.3/fs/eventfd.c#L214), [fs/eventfd.c:247](https://github.com/torvalds/linux/blob/v7.3/fs/eventfd.c#L247) |
| [20_timerfd](20_timerfd) (Linux) | A timer: `read()` returns how many times it expired | [fs/timerfd.c:300](https://github.com/torvalds/linux/blob/v7.3/fs/timerfd.c#L300) |
| [21_signalfd](21_signalfd) (Linux) | Signals taken with `read()` instead of a handler | [fs/signalfd.c:201](https://github.com/torvalds/linux/blob/v7.3/fs/signalfd.c#L201) |
| [22_inotify](22_inotify) (Linux) | File system events, read as records | [fs/notify/inotify/inotify_user.c:249](https://github.com/torvalds/linux/blob/v7.3/fs/notify/inotify/inotify_user.c#L249) |
| [23_memfd](23_memfd) (Linux) | A regular file that lives only in memory; seals | [mm/memfd.c:503](https://github.com/torvalds/linux/blob/v7.3/mm/memfd.c#L503), [mm/shmem.c:5176](https://github.com/torvalds/linux/blob/v7.3/mm/shmem.c#L5176) |
| [24_epoll](24_epoll) (Linux) | One event loop over stdin, timerfd, signalfd and eventfd | [fs/eventpoll.c:2651](https://github.com/torvalds/linux/blob/v7.3/fs/eventpoll.c#L2651), [fs/eventpoll.c:1329](https://github.com/torvalds/linux/blob/v7.3/fs/eventpoll.c#L1329) |
| [25_fdlist](25_fdlist) (Linux) | Every kind of descriptor at once, as `/proc/self/fd` shows them | [fs/proc/fd.c:174](https://github.com/torvalds/linux/blob/v7.3/fs/proc/fd.c#L174), [fs/anon_inodes.c:74](https://github.com/torvalds/linux/blob/v7.3/fs/anon_inodes.c#L74) |

Each example compiles with the command at the end of its `.c` file, for example:

```
cd 06_pipe
gcc -o 06_pipe 06_pipe.c ../lib/fdio.c -I../lib
./06_pipe
```

## Linux in Docker

Docker Desktop on a Mac runs a real Linux kernel, so 18 to 25 work in a container. From this folder:

```
docker run --rm -it -v "$PWD":/src -w /src gcc:14 bash
cd 19_eventfd
gcc -o 19_eventfd 19_eventfd.c ../lib/fdio.c -I../lib
./19_eventfd
```

The folder is shared with the container, so a program compiled there is a Linux program that replaces the macOS one of the same name; compile it again on the Mac to run it there. `-it` gives the container a terminal, which 11 needs. inotify (22) does not see changes made from the Mac side of the shared folder, so watch a directory inside the container, such as `/tmp`. For the `strace` line in 03, run `apt-get update && apt-get install -y strace` first.

```
.
├── 01_copy
│   └── 01_copy.c
├── 02_filetype
│   └── 02_filetype.c
├── 03_buffering
│   └── 03_buffering.c
├── 04_seek
│   └── 04_seek.c
├── 05_devices
│   └── 05_devices.c
├── 06_pipe
│   └── 06_pipe.c
├── 07_fifo
│   └── 07_fifo.c
├── 08_socketpair
│   └── 08_socketpair.c
├── 09_tcpecho
│   └── 09_tcpecho.c
├── 10_dup2
│   └── 10_dup2.c
├── 11_terminal
│   └── 11_terminal.c
├── 12_readv
│   └── 12_readv.c
├── 13_pread
│   └── 13_pread.c
├── 14_append
│   └── 14_append.c
├── 15_nonblock
│   └── 15_nonblock.c
├── 16_poll
│   └── 16_poll.c
├── 17_fdpassing
│   └── 17_fdpassing.c
├── 18_proc
│   └── 18_proc.c
├── 19_eventfd
│   └── 19_eventfd.c
├── 20_timerfd
│   └── 20_timerfd.c
├── 21_signalfd
│   └── 21_signalfd.c
├── 22_inotify
│   └── 22_inotify.c
├── 23_memfd
│   └── 23_memfd.c
├── 24_epoll
│   └── 24_epoll.c
├── 25_fdlist
│   └── 25_fdlist.c
└── lib
    ├── fdio.c
    └── fdio.h
```
