# Other functions

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/libc/bsdlib.cc

[Programs and details](../../prime/bugs/libc-bsdlib/bugs.md)

- 314 (medium): login() and logout() overwrite the utmp record of another session. Fix: In pututline() in syscalls.cc, don't use getutid() for the types INIT_PROCESS to DEAD_PROCESS. Look for the record with the same ut_line, and compare ut_id only if one of them has no ut_line and both have a ut_id. [login-id.c]
- 87 (medium): login_tty() fails with EPERM if the terminal already is the session's controlling one. Fix: In fhandler_termios::ioctl() in fhandler/termios.cc, return 0 for TIOCSCTTY if the process is a session leader, myself->ctty is this terminal, and the terminal's session is myself->sid. Do that before the check that returns EPERM. [own-tty.c]
- 268 (medium): setproctitle() frees the old title without a lock: crashes, hangs, wrong /proc/PID/cmdline. Fix: Format and cstrdup1() the new title first. Then swap `__argv[0]` and `__argv0_orig` and free the old title inside a lock_process block, which commune_process() in pinfo.cc already holds while it reads them. [title-threads.c]
- 87 (medium): After login_tty(), the second session on a pty is in the background, and read() fails. Fix: In `_pinfo::set_ctty()` in pinfo.cc, where a session leader takes over a terminal without a session (sid == pid && !tc.getsid ()), call tc.setpgid (pgid) as well, whatever the old group is. [second-session.c]
- 299 (medium): logwtmp() with an empty name records a login instead of a logout. Fix: Set ut.ut_type = user && user[0] ? USER_PROCESS : DEAD_PROCESS. [logwtmp-type.c]
- 312 (medium): login() doesn't set ut_type, ut_pid and ut_line. Fix: Copy the structure, and fill in ut_type, ut_pid and ut_line if they are 0 or empty. Don't overwrite values that are set: a terminal such as mintty, which imports login(), may fill them in for its child's session. [login-fields.c]
- 340 (low): logout() leaves utmp open if it doesn't find the line. Fix: Call endutent() before both returns of logout(). [logout-leak.c]
- 336 (low): logout() returns 1 although it couldn't change utmp. Fix: Return pututline (ut) != NULL, after endutent(). [logout-readonly.c]
- 131 (low): openpty() and forkpty() report ENOENT for every error. Fix: Remove the set_errno (ENOENT), and keep the errno of the failed open() over close (master). [openpty-errno.c]
- 165 (low): warn(), err() etc. print nothing after wide output to stderr. Fix: Format the message into a string with vasprintf(), and if fwide (stderr, 0) > 0, print it with fwprintf (stderr, L"%s", ...). [warn-wide.c]
- 173 (low): warn() and err() read errno after printing, so they can report the wrong error. Fix: Save errno at the start of vwarn(), and use the saved value for strerror(). [warn-errno.c]
- 173 (low): err (1, NULL) and warn (NULL) print a superfluous ": ". Fix: In `_vwarnx()`, call vfprintf() only if fmt isn't NULL. In vwarn(), print the ": " before the error message only then, too. [warn-null.c]

## winsup/cygwin/assert.cc

[Programs and details](../../prime/bugs/assert/bugs.md)

- 36 (medium): `__assert_func()` overflows its stack buffer when it opens a message box. Fix: Add strlen (file) and strlen (func), if func isn't NULL, to the size of the buffer. To be safe with very long C++ names, limit the strings (%.Ns) and use a buffer of fixed size. [overflow.cc]
- 34 (medium): Without a console, a failed assert() hangs in a message box instead of writing to stderr. Fix: Write the message to descriptor 2 whenever that is open, and only open the message box if there is neither a console nor an open descriptor 2, as in a GUI program started from Explorer. [daemon.c]
- 47 (medium): assert() bypasses descriptor 2: message lost on sockets, no carriage return on ptys. Fix: In `__assert_func()`, format the message into a buffer and call write (STDERR_FILENO, ...), or print it to stderr with fiprintf(), as newlib's own `__assert_func()` does. Also in pinfo.cc, spawn.cc. [stderr.c]
- 47 (low): assert() crashes with SIGSEGV if its message is longer than 16 kB. Fix: In `__assert_func()`, limit each string, e.g. with %.5000s, so that the message fits into the 16384 bytes of small_printf(). Or write the parts directly to descriptor 2, which also fixes the previous bug. [longname.cc]

## winsup/cygwin/sysconf.cc

[Programs and details](../../prime/bugs/sysconf/bugs.md)

- 948 (medium): sysinfo() returns a random freeswap if Windows has no page file. Fix: After a successful query, treat a returned length (sizeof_spi) of 0 as no page file, and leave totalswap and freeswap at 0. Also reported for fhandler/proc.cc:2286. [nopagefile.c]
- 65 (medium): sysconf (`_SC_NPROCESSORS_ONLN`) is wrong if the processor groups differ in size. Fix: Loop over ActiveGroupCount and add up GroupInfo[i]. In miscfuncs.cc, `__get_cpus_per_group()` also takes the size of group 0 for all groups, which sched.cc relies on; it should use the largest group. Also in miscfuncs.cc. [nproc_groups.c]
- 448 (medium): sysconf (`_SC_LEVEL3_CACHE_SIZE`) is several times too large on AMD CPUs with several L3 caches. Fix: If the highest extended leaf is at least 0x8000001D, compute the L3 size and associativity from subleaf 3 of that leaf, as get_cpu_cache_intel_cpuid4() does for leaf 4, if that subleaf describes a cache. Shown with a copy of the code on Linux. [l3_amd.c]
- 847 (low): confstr() crashes if the buffer is NULL but the length isn't 0. Fix: Change the condition to `if (csa[in].l && len && buf)`. [confstr_null.c]
