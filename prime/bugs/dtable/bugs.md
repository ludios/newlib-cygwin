# Bugs found in winsup/cygwin/dtable.cc

[README.md](../README.md) explains this.

## Writing to stdout fails with EBADF if a Windows program opened it for appending

- Line 460, high, ran on Windows.
- Problem: init_std_file_from_handle() only looks for FILE_WRITE_DATA in the handle's access rights. Windows programs that open a file for appending only ask for FILE_APPEND_DATA; libuv (Node), Go and Rust do that. The descriptor then becomes O_RDONLY, so every write() to it fails with EBADF and all output is lost.
- Example: A Windows program opens a log file with FILE_GENERIC_WRITE & ~FILE_WRITE_DATA and starts a Cygwin program with it as stdout and stderr, e.g. Node's spawn() with fs.openSync('out.log', 'a') in stdio. write (1, "hello\n", 6) returns -1 with EBADF instead of 6.
- Fix: If the handle isn't a pipe and has FILE_APPEND_DATA but not FILE_WRITE_DATA, treat it as writable (GENERIC_WRITE, O_WRONLY), and set O_APPEND after init(). (Tried.)
- Run: `./run dtable/append.c`
- Printed:

		BUG: write (1, "hello\n", 6) fails with errno 9 (Bad file descriptor), expected 0; the file has 6 bytes, expected 12

## close (0) also closes stdout if a Windows program passed one handle for both

- Line 178, medium, ran on Windows.
- Problem: stdio_init() only duplicates the handle if stdout and stderr are the same. If stdin and stdout are the same handle, two descriptors share it, and closing one closes the other's. Windows gives the value to the next open(), so later output silently goes to the wrong file.
- Example: A Windows program calls CreateProcess() with hStdInput == hStdOutput, which is common for sockets and two-way pipes. The Cygwin program calls close (0), opens another file, then write (1, "for stdout\n", 11): it returns 11, but the text ends up in the other file instead of the one of stdout.
- Fix: In stdio_init(), also duplicate the handles of stdout and stderr if they equal that of stdin, as the code already does for stdout == stderr. (Tried.)
- Run: `./run dtable/samehandle.c`
- Printed:

		BUG: write (1, ...) returned success; the file of stdout has 0 bytes, expected 11; another file has 11 bytes, expected 0

## read() from a socket that a Windows program passes as stdin fails with EINVAL

- Line 381, medium, ran on Windows.
- Problem: init_std_file_from_handle() makes a socket fhandler for the handle, but only calls fhandler_base::init(). The event, mutex and shared state that every receive needs are never created, and the socket's type and address family stay unknown. So reading always fails, while writing works.
- Example: A Windows program accepts a TCP connection and starts a Cygwin program with the socket as stdin and stdout, like inetd or ncat -e. read (0, b, 10) returns -1 with EINVAL instead of the data that has arrived.
- Fix: For a socket, call set_socket_handle() instead of init(), with the family from getsockname() and the type from SO_TYPE. (Tried.)
- Run: `CC_ARGS=-lws2_32 ./run dtable/sockstdin.c`
- Printed:

		BUG: read (0, ...) from the socket fails with errno 22 (Invalid argument), expected 5 bytes and 0

## Locks on a file that a Windows program passes as stdin exclude nobody

- Line 482, medium, ran on Windows.
- Problem: Cygwin finds the locks of a file by its inode number, which is only stored when Cygwin opens the file itself. For a descriptor made from an inherited handle, the number is a hash of the path, and unique_id stays 0. So flock() and fcntl() on it succeed although another process has locked the file.
- Example: A process locks a file with fcntl (fd, F_SETLK, ...) or flock (fd, LOCK_EX). A Windows program starts another Cygwin program with that file as stdin, e.g. cmd /c "prog < file". There, flock (0, LOCK_EX | LOCK_NB) returns 0 instead of failing with EAGAIN.
- Fix: After init() of a disk file, call pc.get_finfo (handle), set ino from pc.get_ino () as fhandler_disk_file::open() does, and call set_unique_id (). Tried with a changed DLL: both kinds of locks work.
- Run: `./run dtable/stdlock.c`
- Printed:

		BUG: this process locks a file (0), then flock (0, LOCK_EX | LOCK_NB) in another process that gets the file as stdin returns success, expected Resource temporarily unavailable

## A child can never use a descriptor that another thread was opening during fork()

- Line 979, medium, ran on Windows.
- Problem: open() reserves a slot of the descriptor table until the file is open. fork() and exec() copy the reservation, but the thread that would end it doesn't exist in the child. So the number stays unusable in the child and in every program that it executes.
- Example: One thread waits in open ("fifo", O_RDONLY), which has reserved descriptor 3, while another one calls fork() or posix_spawn(). In the child, open() returns 4 instead of 3, and dup2 (0, 3) always fails with EBUSY. Linux frees the number in dup_fd() (fs/file.c).
- Fix: In the loops of fixup_after_fork() and fixup_after_exec(), call fds.unreserve (i) for each slot that has no fhandler. (Tried.)
- Run: `./run dtable/reserved.c`
- Printed:

		BUG: after fork (), open () returns 4, dup2 (0, 3) returns -1 (Device or resource busy), expected 3, 3

## fork() fails while a descriptor of a FIFO is open that was opened with O_PATH

- Line 984, medium, ran on Windows.
- Problem: fixup_after_fork() and fixup_after_exec() call those of fhandler_fifo for each open FIFO. These reopen shared memory that open() with O_PATH never made, and call api_fatal() when that fails. So every fork() of the process fails, and a program that gets the descriptor through exec dies at its start. The fix belongs into fhandler/fifo.cc.
- Example: fd = open ("fifo", O_PATH); fork () returns -1 with EAGAIN and prints "fatal error in forked process - Can't reopen shared memory during fork", instead of returning a process id.
- Fix: In fhandler_fifo::fixup_after_fork() and fixup_after_exec() in fhandler/fifo.cc, return right after calling the function of fhandler_base if nohandle () or O_PATH is set, as fhandler_fifo::fcntl() already checks.
- Run: `./run dtable/fifopath.c`
- Printed:

		BUG: fork() with an O_PATH descriptor of a FIFO returns -1 (Resource temporarily unavailable), status ffffffff, expected a process id and 0

## fstat (0) crashes if a Windows program passes a file whose name is over 255 bytes

- Line 520, medium, ran on Windows.
- Problem: If path_conv reports an error for the name of an inherited handle, build_fh_name() returns an fhandler_nodevice without any path, and init_std_file_from_handle() uses it with the valid handle. read() works, but fstat() uses the missing path in get_ino() and crashes. Windows allows names of 255 UTF-16 units, which can have over 255 bytes in UTF-8.
- Example: cmd /c "cat < NAME", where NAME has 100 Chinese characters (300 bytes). cat calls fstat (0) and dies from SIGSEGV, instead of printing the file.
- Fix: Call fh->set_name (name) in the error case of build_fh_name(). With a changed DLL, that stopped the crash. For right results of fstat (), init_std_file_from_handle() should use an fhandler_disk_file if the handle is a disk file.
- Run: `./run dtable/longname.c`
- Printed:

		BUG: fstat: exit status c0000005, expected 0

## stdin and stdout on network drives get a wrong name that doesn't exist

- Line 1126, medium, ran on Windows.
- Problem: handle_to_fn() only knows the prefixes \Device\LanmanRedirector\ and `\Device\WinDfs\Root\`. Windows reports files on network shares and mapped drives as `\Device\Mup\SERVER\SHARE\`... The result is a name like /cygdrive/c/Device/Mup/SERVER/SHARE/..., so Cygwin thinks that the file doesn't exist. Reading and writing still work.
- Example: A Windows program starts a Cygwin one with a file on `\\server\share` or on a mapped drive as stdout. access ("/dev/stdout", W_OK) fails with ENOENT, /proc/self/fd/1 links to the wrong name, and after fchmod (1, 0640), fstat () calls the file a directory (mode 40640 instead of 100640).
- Fix: Treat the prefix \Device\Mup\ like the other two: replace it with `\\` to get `\\SERVER\SHARE\`... Tried with a changed DLL: it works for a share; a mapped drive then gets the name of its share.
- Run: `./run dtable/unc.c`
- Printed:

		BUG: /proc/self/fd/1 is '/cygdrive/c/Device/Mup/localhost/C$/b/dtable/test/unc.txt', expected '//localhost/C$/b/dtable/test/unc.txt'

## A program dies, or uses the wrong port, if its stdin or stdout is a COM port

- Line 412, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/serial.cc:244, because [that file](../fhandler-serial/bugs.md) has the same bug.
- Problem: init_std_file_from_handle() always picks COM1 for a serial handle, and fhandler_serial::init() (fhandler/serial.cc) ignores the handle and opens the port again. Ports can't be opened twice, so for COM1 that fails and the program ends with a fatal error. Any other port silently becomes COM1, and it is read-only, because init() passes access bits as open flags.
- Example: cmd /c "bash -c true < COM1" prints "fatal error - couldn't initialize fd 0 for /dev/com1". With COM2 as stdout, descriptor 1 is /dev/com1, and write (1, "abc", 3) fails with EBADF (./run -c './com COM2').
- Fix: fhandler_serial::init() should keep the handle that it gets, call fhandler_base::init(), and only do the setup of open() that follows. init_std_file_from_handle() should find the number of the port from the name of the handle, by comparing it with QueryDosDevice ("COMn").
- Run: `./run dtable/com.c`
- Printed:

		BUG: stdout is COM1, exit code 256: the program didn't even start

## Starting a Windows program moves the position of O_APPEND files with O_CLOEXEC, too

- Line 929, medium, ran on Windows.
- Problem: Before starting a Windows program, set_file_pointers_for_exec() moves all files with O_APPEND to their end, so that the program appends. It does so also for descriptors with O_CLOEXEC, which the program never gets. The process, and everyone who shares the file position, then reads from the end and misses data.
- Example: fd = open ("f", O_RDWR | O_APPEND | O_CLOEXEC), read 3 of 10 bytes, run hostname.exe with posix_spawn (), read again: read () returns 0 instead of 3 bytes. Python opens all files with O_CLOEXEC, so mode "a+" with subprocess.run () has the same problem.
- Fix: Skip descriptors with close_on_exec () in set_file_pointers_for_exec(). (Tried.)
- Run: `./run dtable/appendpos.c`
- Printed:

		BUG: O_APPEND | O_CLOEXEC: after running a program, read () returns 0 bytes, expected 3

## cygwin_attach_handle_to_fd() writes outside of the descriptor table

- Line 321, medium, ran on Windows.
- Problem: The function stores the fhandler at the given descriptor without checking that the table is that large. The table starts with 32 entries and only grows on demand, so larger numbers overwrite other memory of Cygwin's heap. With fd -1 and a full table, it writes to entry -1.
- Example: cygwin_attach_handle_to_fd ("/dev/null", 1000, handle, 0, GENERIC_READ | GENERIC_WRITE) returns 1000, but fcntl (1000, F_GETFD) then fails with EBADF, as the pointer went to foreign memory. With 100000000, the process crashes.
- Fix: Return -1 if fd is negative after find_unused_handle(), or not below OPEN_MAX. If it is not below size, call find_unused_handle (fd) first, as dup3() does, which makes the table larger. (Tried.)
- Run: `./run dtable/attach.c`
- Printed:

		BUG: cygwin_attach_handle_to_fd ("/dev/null", 1000, ...) returns 1000, then fcntl (1000, F_GETFD) returns -1 (Bad file descriptor), expected 0

## Each exec() leaks the memory of all descriptors with O_CLOEXEC

- Line 945, low, ran on Windows.
- Problem: fixup_close() removes close-on-exec descriptors from the table of the new program, but release() only decrements the reference count, and nobody deletes the fhandler. The memory stays in Cygwin's heap, which the next exec() and fork() copy again. It is about 600 bytes for each descriptor and exec().
- Example: A program that opens 100 files with O_CLOEXEC and executes itself 190 times: Cygwin's heap grows by 11 MB. Without such descriptors, it doesn't grow.
- Fix: In fixup_close(), take a reference before release (i), and afterwards delete fh if dec_refcnt () returns 0 or less. Tried with a changed DLL: the heap doesn't grow anymore.
- Run: `T=60 ./run dtable/execleak.c`
- Printed:

		BUG: after 190 times exec () with 100 descriptors with O_CLOEXEC, Cygwin's heap is 11136 kB larger, expected about 0

## access ("/dev/dsp") fails with ENOENT while the process has /dev/dsp open

- Line 760, low, ran on Windows.
- Problem: If build_fh_pc() finds an open fhandler of the same device, it copies only the name and not the rest of the path_conv, so the device seems not to exist. Terminals avoid this by setting a file attribute themselves. Line 767 also takes the name from native (), so the descriptor of /dev/dsp is called \Device\Null.
- Example: fd = open ("/dev/dsp", O_WRONLY); access ("/dev/dsp", W_OK) and statvfs ("/dev/dsp", &v) return -1 with ENOENT instead of 0. readlink ("/proc/self/fd/3") gives \Device\Null instead of /dev/dsp.
- Fix: Call fh->set_name (pc) in line 760, and use dev ().name () instead of native () in line 767. (Tried.)
- Run: `./run dtable/dspaccess.c`
- Printed:

		BUG: with /dev/dsp open, access ("/dev/dsp", W_OK) returns -1 (No such file or directory), expected 0

## What else was checked

I read all of dtable.cc and the callers that matter, ran every reported program with the fork's DLL, and ran all but execleak's fix-free variants also with the official 3.6.12, where the same bugs appear; I tried all fixes except those for FIFOs and COM ports in a changed DLL. Wrong suspicions: /dev/tty without a controlling terminal, stat() of unknown device nodes, O_ACCMODE 3 for read-write handles, dup2() of a popen() descriptor before exec, and most kinds of descriptors across dup, fork and exec. Not reported, because other agents have these files: cancelling a thread that waits in open() of a FIFO leaves its descriptor reserved forever, so dup2() onto it fails with EBUSY (syscalls.cc), and lseek() on a descriptor of /proc/registry/HKEY_CURRENT_USER crashes (registry.cc, dtable/regseek.c). Not settled: exec always closes descriptors from popen() (line 963), even without FD_CLOEXEC and unlike on Linux, but that seems to be on purpose; I couldn't test volumes without a drive letter, which should get wrong names like network drives.
