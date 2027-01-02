# Bugs found in winsup/cygwin/assert.cc

[README.md](../README.md) explains this.

## `__assert_func()` overflows its stack buffer when it opens a message box

- Line 36, medium, ran on Windows.
- Problem: In a process without a console (e.g. one linked with -mwindows), the message is built in an alloca() buffer of 100 + strlen(failedexpr) characters. The fixed text, the line number, the file name and the function name must share those 100, so a file and function name of more than about 50 characters together write past the buffer. That overwrites the saved registers, the return address and the callers' variables, and in a thread with a shallow stack probably also the DLL's per-thread data above them.
- Example: A C++ program linked with -mwindows fails assert (n > 0) in a template member function, in a thread, with a file name of 101 characters. After a click on OK, the program ends with SIGSEGV instead of SIGABRT. With a short file and function name it ends with SIGABRT, as on Linux.
- Fix: Add strlen (file) and strlen (func), if func isn't NULL, to the size of the buffer. To be safe with very long C++ names, limit the strings (%.Ns) and use a buffer of fixed size.
- Run: `CC_ARGS=-mwindows ./run assert/overflow.cc`
- Printed:

		BUG: a failed assertion ended the program with status 0xb, expected SIGABRT (0x6)

## Without a console, a failed assert() hangs in a message box instead of writing to stderr

- Line 34, medium, ran on Windows.
- Problem: If CONOUT$ can't be opened, `__assert_func()` only calls MessageBoxW(), even if descriptor 2 is open and refers to a log file or a pipe. The comment means this for Windows programs, but daemons can lose their console, too: closing the last descriptor of a pty slave can call FreeConsole(). The message never reaches the log, and the process stays until somebody clicks on OK, which nobody can do in a service or ssh session; neither SIGTERM nor SIGKILL ended it.
- Example: script -qc "./prog" /dev/null, where prog forks a daemon that calls setsid(), redirects descriptors 0 to 2 to /dev/null and a log file after the pty is gone, and then fails an assertion: it hangs, and the log lacks the message. Expected: the message is in the log, and the daemon ends with SIGABRT. A program linked with -mwindows and started with 2>file hangs in the same way, and the file stays empty.
- Fix: Write the message to descriptor 2 whenever that is open, and only open the message box if there is neither a console nor an open descriptor 2, as in a GUI program started from Explorer.
- Run: `./run assert/daemon.c`
- Printed:

		BUG: after a failed assertion, the daemon still runs 5 s later, and its log file lacks the message, expected that it has ended, and the message

## assert() bypasses descriptor 2: message lost on sockets, no carriage return on ptys

- Line 47, medium, ran on Windows.
- Problem: The message goes through small_printf() (smallprint.cc), which calls WriteFile() on the Windows standard error handle instead of writing to descriptor 2. For a socket that fails with ERROR_INVALID_PARAMETER (87), because the handle is overlapped and no OVERLAPPED is passed, and nothing checks for the error. For a pty it skips the output processing (ONLCR), so the line ends with a bare \n and the next output starts in the middle of the line.
- Example: socketpair (AF_UNIX, SOCK_STREAM, 0, p); in a child, dup2 (p[1], 2); fprintf (stderr, "start\n"); assert (!"expression"); The parent only receives "start", while on Linux it also gets the message. With a pty from openpty() as stderr, the master reads the message with \n at the end, but "start" with \r\n.
- Fix: In `__assert_func()`, format the message into a buffer and call write (STDERR_FILENO, ...), or print it to stderr with fiprintf(), as newlib's own `__assert_func()` does.
- Also in: pinfo.cc, spawn.cc
- Run: `./run assert/stderr.c`
- Printed:

		BUG: stderr is a socketpair: the message is lost, and only "start" arrived, expected both

## assert() crashes with SIGSEGV if its message is longer than 16 kB

- Line 47, low, ran on Windows.
- Problem: small_printf() in smallprint.cc formats into char buf[16384] without any limit except 32767 bytes for each string. The expression, the file name and the function name together can be longer, because `__PRETTY_FUNCTION__` of C++ templates with nested types grows quickly, and an expression can contain a long string literal. The overflow overwrites small_printf()'s return address.
- Example: A failed assert() in a function template whose type parameter makes `__PRETTY_FUNCTION__` about 23 kB long. The process ends with SIGSEGV, and a handler for SIGABRT would not run. On Linux, it writes the whole message and ends with SIGABRT.
- Fix: In `__assert_func()`, limit each string, e.g. with %.5000s, so that the message fits into the 16384 bytes of small_printf(). Or write the parts directly to descriptor 2, which also fixes the previous bug.
- Run: `./run assert/longname.cc`
- Printed:

		BUG: a failed assertion ended the program with status 0xb and wrote 23630 bytes, expected SIGABRT (0x6) and more than 16384 bytes

## What else was checked

I checked both functions of assert.cc and what they depend on: small_printf(), the formatters, the standard handles, abort(), and when a process has a console; all four bugs ran on the unchanged DLL, and the same programs are right on Linux (overflow.cc, daemon.c, stderr.c, longname.cc). I suspected that FlushFileBuffers() would hang if stderr is a pipe that nobody reads, but winsup.h replaces it with a function that skips pipes, and files, O_APPEND files, pipes and FIFOs all get the message. That the SIGSEGV in overflow.cc comes from overwritten per-thread data is my conclusion from the stack layout; a run with short names, which ends with SIGABRT, only shows that the long names cause it. I did not find out why even SIGKILL doesn't end a process that waits in the message box; the cause is probably in the signal code, not in this file.
