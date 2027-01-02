# Bugs found in winsup/cygwin/libc/bsdlib.cc

[README.md](../README.md) explains this.

## login() and logout() overwrite the utmp record of another session

- Line 314, medium, ran on Windows.
- Problem: login() and logout() write through pututline() in syscalls.cc, which looks for the record to replace with getutid(). That compares only ut_id, which has just 2 characters, and two empty ut_ids count as equal. So login() without ut_id, or for pty100 while pty10 is logged in (ut_id "10" in both), removes the other session's record, and logout() marks the wrong record as dead.
- Example: login() for alice on pty1 and then for bob on pty2, both with an empty ut_id: utmp then contains only bob. On Linux it contains both. With records for pty10 and pty100 that both have ut_id "10", logout ("pty100") replaces the one of pty10 and leaves the one of pty100 logged in.
- Fix: In pututline() in syscalls.cc, don't use getutid() for the types INIT_PROCESS to DEAD_PROCESS. Look for the record with the same ut_line, and compare ut_id only if one of them has no ut_line and both have a ut_id.
- Run: `./run libc-bsdlib/login-id.c`
- Printed:

		BUG utmp after logout ("pty100"): "pty100::8 pty100:bob:7"; expected "pty10:alice:7 pty100::8"

## login_tty() fails with EPERM if the terminal already is the session's controlling one

- Line 87, medium, ran on Windows.
- Problem: TIOCSCTTY, which login_tty() uses, fails with EPERM as soon as the process has any controlling terminal, even if it is this one. login_tty() then returns -1 and leaves descriptors 0 to 2 as they were. Linux and FreeBSD return 0 if the terminal already belongs to this session. The cause is in fhandler_termios::ioctl() in fhandler/termios.cc.
- Example: In a child: setsid (); fd = open (slave_name, O_RDWR); login_tty (fd). The open() without O_NOCTTY already makes it the controlling terminal. Actual: -1 with EPERM, and stdin isn't the terminal. Expected: 0, and stdin, stdout and stderr are the terminal.
- Fix: In fhandler_termios::ioctl() in fhandler/termios.cc, return 0 for TIOCSCTTY if the process is a session leader, myself->ctty is this terminal, and the terminal's session is myself->sid. Do that before the check that returns EPERM.
- Run: `./run libc-bsdlib/own-tty.c`
- Printed:

		BUG login_tty() after setsid() and open(): -1 (Operation not permitted), stdin is not a terminal; expected 0, stdin is a terminal

## setproctitle() frees the old title without a lock: crashes, hangs, wrong /proc/PID/cmdline

- Line 268, medium, ran on Windows.
- Problem: setproctitle() puts back the original argv[0] and frees the old title before it formats the new one, all without a lock. Two threads that call it at once free the same cygheap block twice, which corrupts the heap of the DLL. Another process that reads /proc/PID/cmdline meanwhile gets the original arguments or a cut-off string, and can wait a second for it.
- Example: Two threads call setproctitle ("thread %d", i) in a loop: the process crashes with SIGSEGV or hangs, although it should just end up with one of the titles. If one thread keeps changing the title, 63 of 69 reads of /proc/PID/cmdline by another process were wrong, and the slowest took 1.015 s (title-race.c in the same directory).
- Fix: Format and cstrdup1() the new title first. Then swap `__argv[0]` and `__argv0_orig` and free the old title inside a lock_process block, which commune_process() in pinfo.cc already holds while it reads them.
- Run: `T=25 ./run libc-bsdlib/title-threads.c`
- Printed:

		BUG setproctitle() in 2 threads at the same time: the process crashes (status 0xb); expected: exits with status 0

## After login_tty(), the second session on a pty is in the background, and read() fails

- Line 87, medium, ran on Windows.
- Problem: When a session ends, the terminal keeps the dead session's foreground process group as long as any process has the slave open. set_ctty() in pinfo.cc, which login_tty() reaches through TIOCSCTTY, only sets the foreground group if there is none. So the next session leader is in the background of its own terminal. Linux always puts it into the foreground.
- Example: A process keeps master and slave open, and forks two children, one after the other, that call login_tty (open (slave_name, O_RDWR | O_NOCTTY)). In the second one, tcgetpgrp (0) returns the pid of the first, and read (0, ...) fails with EIO. Expected: its own pid, and the input.
- Fix: In `_pinfo::set_ctty()` in pinfo.cc, where a session leader takes over a terminal without a session (sid == pid && !tc.getsid ()), call tc.setpgid (pgid) as well, whatever the old group is.
- Run: `./run libc-bsdlib/second-session.c`
- Printed:

		BUG session 2: login_tty() 0, tcgetpgrp() 810, read() -1 (Input/output error); expected 0, 811 (the process itself), 6

## logwtmp() with an empty name records a login instead of a logout

- Line 299, medium, ran on Windows.
- Problem: logwtmp (line, "", "") is how programs record a logout; sshd-session.exe, for example, imports this function for that. Linux then writes a record of type DEAD_PROCESS. Cygwin always writes USER_PROCESS, so wtmp never gets a logout record from it, but a login of a user without a name. Programs that look at ut_type get that wrong.
- Example: logwtmp ("pty5", "alice", "example"); logwtmp ("pty5", "", ""). The second record in /var/log/wtmp has type 7 (USER_PROCESS). On Linux it has type 8 (DEAD_PROCESS).
- Fix: Set ut.ut_type = user && user[0] ? USER_PROCESS : DEAD_PROCESS.
- Run: `./run libc-bsdlib/logwtmp-type.c`
- Printed:

		BUG wtmp after logwtmp ("pty5", "", ""): "pty5:alice:7 pty5::7"; expected "pty5:alice:7 pty5::8"

## login() doesn't set ut_type, ut_pid and ut_line

- Line 312, medium, ran on Windows.
- Problem: According to login(3) of Linux, login() itself sets ut_type to USER_PROCESS, ut_pid to the caller's pid, and ut_line to the terminal on stdin, stdout or stderr. Cygwin writes the structure as it is. A program that relies on that gets a record of type 0 without pid and line, which programs such as who ignore. pututline() never finds such a record again, so each call adds another one to utmp.
- Example: In a child of forkpty(): clear a struct utmp, set only ut_user, ut_host and ut_time, and call login (&ut). Actual: a record with type 0, pid 0 and no line. Expected: type 7, the pid of the process, and its terminal.
- Fix: Copy the structure, and fill in ut_type, ut_pid and ut_line if they are 0 or empty. Don't overwrite values that are set: a terminal such as mintty, which imports login(), may fill them in for its child's session.
- Run: `./run libc-bsdlib/login-fields.c`
- Printed:

		BUG wtmp after login(): "type 0, pid 0, line "; expected "type 7, pid 1435, line pty0"

## logout() leaves utmp open if it doesn't find the line

- Line 340, low, ran on Windows.
- Problem: If getutline() finds nothing, logout() returns without endutent(), so the descriptor of utmp stays open, and child processes inherit it. If the program then closes descriptors that it doesn't know and opens a file, that gets the same number. A later login() writes its record into that file and closes the program's descriptor.
- Example: logout ("pty9") without such a record leaves one descriptor open; Linux leaves none. After closing all descriptors from 3 on and opening a file with 2000 bytes, login() makes that file 2320 bytes long and closes its descriptor.
- Fix: Call endutent() before both returns of logout().
- Run: `./run libc-bsdlib/logout-leak.c`
- Printed:

		BUG a data file after login(): "2320 bytes, descriptor closed"; expected "2000 bytes, descriptor open"

## logout() returns 1 although it couldn't change utmp

- Line 336, low, ran on Windows.
- Problem: logout() ignores the result of pututline(). If the user may read utmp but not write to it, getutline() finds the record, pututline() fails, and logout() still reports success. Linux returns 0.
- Example: chmod 444 /var/run/utmp, then logout ("pty7") as a normal user with a record for pty7. Actual: it returns 1, and the record is unchanged. Expected: 0.
- Fix: Return pututline (ut) != NULL, after endutent().
- Run: `./run libc-bsdlib/logout-readonly.c`
- Printed:

		BUG logout() with a read-only utmp: "1, utmp: pty7:alice:7"; expected "0, utmp: pty7:alice:7"

## openpty() and forkpty() report ENOENT for every error

- Line 131, low, ran on Windows.
- Problem: openpty() overwrites the errno of the open() that failed with ENOENT. So if the process has no free descriptors, the program prints "No such file or directory" instead of "Too many open files", and can't tell the cases apart.
- Example: Open files until open() fails with EMFILE, then call openpty(). Actual errno: ENOENT. Linux: EMFILE, also if only one descriptor is free.
- Fix: Remove the set_errno (ENOENT), and keep the errno of the failed open() over close (master).
- Run: `./run libc-bsdlib/openpty-errno.c`
- Printed:

		BUG openpty() with 0 free descriptors: -1, No such file or directory; expected -1, Too many open files

## warn(), err() etc. print nothing after wide output to stderr

- Line 165, low, ran on Windows.
- Problem: The functions print with fprintf(), which fails in newlib if stderr has been used for wide characters. So the message is lost, and err() ends the program without a word. glibc handles this case in its warn() and err(), and perror() works on Cygwin, too.
- Example: fwprintf (stderr, L"wide\n"); errno = ENOENT; warn ("foo"). Actual: no output from warn(). Linux prints "PROGRAM: foo: No such file or directory".
- Fix: Format the message into a string with vasprintf(), and if fwide (stderr, 0) > 0, print it with fwprintf (stderr, L"%s", ...).
- Run: `./run libc-bsdlib/warn-wide.c`
- Printed:

		BUG warn ("foo") after fwprintf (stderr): printed ""; expected "warn-wide: foo: No such file or directory\n"

## warn() and err() read errno after printing, so they can report the wrong error

- Line 173, low, ran on Windows.
- Problem: vwarn() calls get_errno() only after it has printed the program's message. If that fails, e.g. because of a character that the locale doesn't have, the error of the printing is reported instead of the one that the program meant. The BSDs and glibc save errno first.
- Example: errno = ENOENT; warn ("%ls", L"\x20ac") in the locale "C". Actual: "...: Invalid or incomplete multibyte or wide character". Linux: "...: No such file or directory".
- Fix: Save errno at the start of vwarn(), and use the saved value for strerror().
- Run: `./run libc-bsdlib/warn-errno.c`
- Printed:

		BUG warn ("%ls") with errno ENOENT: "warn-errno: : Invalid or incomplete multibyte or wide character"; expected "...: No such file or directory"

## err (1, NULL) and warn (NULL) print a superfluous ": "

- Line 173, low, ran on Windows.
- Problem: A format of NULL is allowed and common, e.g. err (1, NULL) after malloc(). vwarn() doesn't check for it: it passes NULL to vfprintf(), which only happens to print nothing in newlib, and then prints ": " anyway.
- Example: errno = ENOMEM; warn (NULL). Actual: "PROGRAM: : Cannot allocate memory". Linux and the BSDs: "PROGRAM: Cannot allocate memory".
- Fix: In `_vwarnx()`, call vfprintf() only if fmt isn't NULL. In vwarn(), print the ": " before the error message only then, too.
- Run: `./run libc-bsdlib/warn-null.c`
- Printed:

		BUG warn (NULL): "PROGRAM: : Cannot allocate memory"; expected "PROGRAM: Cannot allocate memory"

## What else was checked

I read every function in the file and its helpers (utmp functions, TIOCSCTTY and set_ctty(), the code behind /proc/PID/cmdline), and ran programs on Windows; for everything but setproctitle(), which glibc lacks, I compared with Linux. These suspicions were wrong: a long program name doesn't overflow the buffer in setproctitle(), a NULL format doesn't crash warn(), mixed-up lines from several threads also happen on Linux, and daemon(), forkpty() and login_tty() behave like on Linux with closed standard descriptors and with a descriptor that isn't a terminal. The causes of three bugs are in other files (syscalls.cc, fhandler/termios.cc, pinfo.cc), but login(), logout() and login_tty() show them. I built no changed DLL, so the suggested fixes are untested, and I left out the 1 s sleep in daemon(), because a FIXME already questions it.
