# Bugs found in winsup/cygwin/fhandler/virtual.cc

[README.md](../README.md) explains this.

## lseek() on /proc files accepts negative offsets; read() then returns memory before the buffer

- Line 135, medium, ran on Windows.
- Problem: fhandler_virtual::lseek() stores and returns whatever offset results, also a negative one. read() then copies from filebuf + position, so it returns memory of the cygheap that lies before the file's buffer, as if it were the file. Any program that seeks back from the end by more than the file's size gets garbage and no error, also through fseek().
- Example: fd = open ("/proc/version", O_RDONLY); lseek (fd, -48, SEEK_SET) returns -48 and read (fd, b, 48) returns 48 foreign bytes. lseek (fd, -1000, SEEK_END) returns -836. Linux returns -1 with EINVAL for both.
- Fix: Compute the new offset in a local variable; if it is negative, fail with EINVAL and leave position alone.
- Also in: fhandler/mqueue.cc
- Run: `./run fhandler-virtual/seekneg.c`
- Printed:

		BUG: lseek (fd, -48, SEEK_SET) returned -48 (No error), expected -1 (Invalid argument)

## lseek() on a directory of /proc fails without errno, and crashes for `/proc/registry/HKEY_*`

- Line 130, medium, ran on Windows.
- Problem: lseek() always calls fill_filebuf(), also for directories, which have no contents to fill in. For /proc, /proc/PID, /proc/net, /proc/sys and /dev/disk this returns false without setting errno, so lseek() returns -1 with a stale errno. For /proc/registry/HKEY_CURRENT_USER or HKEY_LOCAL_MACHINE, fhandler_registry::fill_filebuf() passes its value_name, which is NULL there, to wcscasecmp(), and the program crashes.
- Example: lseek (open ("/proc", O_RDONLY), 0, SEEK_SET) returns -1 with errno 0; Linux and other directories of Cygwin return 0. "grep x < /proc/registry/HKEY_CURRENT_USER" aborts and python's os.lseek() on such a descriptor gets SIGSEGV. "tail -c +5 /proc/registry/HKEY_CURRENT_USER" and "dd if=... skip=1" die silently, without the error message "Is a directory".
- Fix: Only call fill_filebuf() if !pc.isdir () (not diropen, which fhandler_procsys::open() doesn't set). With that in a changed DLL, all these cases worked.
- Run: `./run fhandler-virtual/seekdir_fd.c`
- Printed:

		BUG: /proc/registry/HKEY_CURRENT_USER: lseek (fd, 0, SEEK_SET) crashed with signal 11

## lseek() in two threads on one /proc descriptor corrupts the DLL's heap, process hangs or crashes

- Line 130, medium, ran on Windows.
- Problem: Nothing protects filebuf, filesize and position. lseek() frees and reallocates filebuf each time for files such as /proc/self/environ, cmdline and maps, so two threads free the same block twice, and a read() in another thread can copy from a freed block. On Linux, such calls may disturb each other's offset, but never the process.
- Example: Two threads call lseek (fd, 0, SEEK_SET) in a loop on the same descriptor of /proc/self/environ: the process hangs or gets SIGSEGV within 3 seconds, in every run. If each thread opens the file itself (argument "own"), nothing happens. /proc/self/stat and /proc/meminfo did not fail, because their buffer is reused.
- Fix: Add a lock to fhandler_virtual that lseek(), read(), dup() and close() take around filebuf, filesize and position. read() must not hold it while it writes to the program's buffer, because a fault there would skip the unlock.
- Run: `./run fhandler-virtual/threads.c`
- Printed:

		BUG: a process hangs after lseek() on /proc/self/environ in two threads

## Descriptors of a /proc file made by dup() or fork() don't share the file offset

- Line 158, medium, ran on Windows.
- Problem: The offset (position) is a plain member of each fhandler. dup() copies its value once, and a child process gets its own copy, so reading through one descriptor doesn't move the other. POSIX requires a common offset, and disk files in Cygwin have one.
- Example: { head -n 1; head -n 1; } < /proc/meminfo prints the line MemTotal twice; Linux prints MemTotal and then MemFree. After fd2 = dup (fd); read (fd2, b, 10), lseek (fd, 0, SEEK_CUR) returns 0 instead of 10.
- Fix: Keep the offset in a small shared memory section whose handle dup() duplicates and child processes inherit. There is no fix of one line; otherwise document the limitation.
- Run: `./run fhandler-virtual/offset.c`
- Printed:

		BUG: offset after a child has read 10 bytes: 0, expected 10

## fdopendir() and posix_getdents() on a /proc file succeed and list a directory

- Line 48, medium, ran on Windows.
- Problem: Commit 80f722e97cf7 moved the ENOTDIR check from the opendir() methods into opendir(3). But fdopendir() and posix_getdents() call the methods directly, so nobody checks for them anymore. They then return the entries of /proc or /proc/PID for a plain file, and for a file on a disk just "." and "..".
- Example: fdopendir (open ("/proc/version", O_RDONLY)) returns a DIR with 26 entries. Linux returns NULL with ENOTDIR.
- Fix: In dir.cc, let fdopendir() and posix_getdents() fail with ENOTDIR if !cfd->pc.isdir (), as opendir() does. That also fixes disk files.
- Also in: fhandler/disk_file.cc
- Run: `./run fhandler-virtual/fdopendir_file.c`
- Printed:

		BUG: fdopendir (/proc/version) worked, and readdir() returned 26 entries: . .. codesets cpuinfo ..., expected ENOTDIR

## close() leaks memory and process handles after posix_getdents() on a directory of /proc

- Line 165, medium, ran on Windows.
- Problem: posix_getdents() makes an internal DIR, which fhandler_base::close() frees with clear_getdents(). fhandler_virtual::close() replaces that function but doesn't call clear_getdents(). For /proc, each DIR also holds a list of all processes, with open handles.
- Example: 1000 times open ("/proc", O_RDONLY), posix_getdents(), close() leaks 14 MB and 2000 handles with two other processes running. /tmp leaks nothing.
- Fix: Call clear_getdents() in fhandler_virtual::close(). (Tried.)
- Run: `./run fhandler-virtual/getdents_leak.c`
- Printed:

		BUG: 1000 times open ("/proc"), posix_getdents(), close() leaked 14208000 bytes and 2000 handles, expected 0

## rewinddir() on /proc and /proc/PID/fd keeps showing the old processes and descriptors

- Line 113, medium, ran on Windows.
- Problem: fhandler_virtual::rewinddir() only resets the position. The list of processes (made in fhandler_proc::opendir()) and that of descriptors (fhandler_process::opendir()) are never read again, so new entries never appear. POSIX says that rewinddir() shows the current state of the directory, as a new opendir() would.
- Example: d = opendir ("/proc"); read all; fork(); rewinddir (d); readdir() doesn't return the child's pid. Linux returns it. Programs that keep the DIR open and call rewinddir() for each round see the same processes forever.
- Fix: Give fhandler_proc (proc.cc) a rewinddir() that replaces the winpids object in `dir->__handle`, and fhandler_process (process.cc) one that calls fill_filebuf() for the fd directory. fhandler_procsys and fhandler_dev_disk inherit this function, too, and also read their list only in opendir().
- Also in: fhandler/netdrive.cc
- Run: `./run fhandler-virtual/rewind_stale.c`
- Printed:

		BUG: after rewinddir(), /proc shows the new process: 0, expected 1

## A failed dup() frees the buffer of the original descriptor

- Line 153, medium, ran on Windows.
- Problem: dtable::dup_worker() first copies the whole fhandler, including the pointer filebuf. If fhandler_base::dup() then fails, the copy is deleted, and its destructor frees the buffer that the original still uses. Later reads return other data, and close() frees the block a second time, which corrupts the cygheap.
- Example: dup() always fails with EBADF for a file below /proc/registry/HKEY_PERFORMANCE_DATA (a bug of registry.cc, which doesn't mark the pseudo handle with nohandle). After that, read() on the original descriptor returns the contents of a file that was opened later. A redirection such as "cat < /proc/registry/HKEY_PERFORMANCE_DATA/2" should do the same inside bash (not run).
- Fix: Set the child's filebuf to NULL before calling fhandler_base::dup(). (Tried.)
- Run: `./run fhandler-virtual/dupfail.c`
- Printed:

		BUG: after that, read() from the original descriptor returned the contents of another file, which was opened later

## pread() on /proc files fails with ESPIPE although lseek() works

- Line 179, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/base.cc:1288, because [that file](../fhandler-base/bugs.md) has the same bug.
- Problem: fhandler_virtual doesn't implement pread(), so the one of fhandler_base answers, which always fails with ESPIPE. That errno means that the file can't seek, but these files can. On Linux, pread() works on files of /proc.
- Example: pread (open ("/proc/version", O_RDONLY), b, 10, 0) returns -1 with ESPIPE. Linux returns 10.
- Fix: Add fhandler_virtual::pread() that copies from filebuf at the given offset without changing position.
- Run: `./run fhandler-virtual/pread.c`
- Printed:

		BUG: pread (fd, b, 10, 0) on /proc/version returned -1 (Illegal seek), expected 10

## After execve(), posix_getdents() on an inherited /proc descriptor returns nothing or crashes

- Line 37, low, ran on Windows.
- Problem: fhandler_base::fixup_after_exec() forgets the DIR of posix_getdents(), because it was in the memory of the old program. fhandler_virtual overrides that function with an empty one, so the new program uses the stale pointer. posix_getdents() then returns 0 (end of the directory) or crashes, and lseek() can write to that address.
- Example: fd = open ("/proc", O_RDONLY); posix_getdents (fd, ...); fcntl (fd, F_SETFD, 0); execve() a program that calls posix_getdents (fd, ...): it returns 0 instead of the entries, or the program dies if the old address isn't mapped. F_SETFD is necessary because posix_getdents() sets FD_CLOEXEC (see the separate bug). It works with /tmp.
- Fix: Remove the empty fhandler_virtual::fixup_after_exec(), so that the one of fhandler_base runs. (Tried.)
- Run: `./run fhandler-virtual/getdents_exec.c`
- Printed:

		BUG: /proc: posix_getdents() after execve() returned 0 (Bad file descriptor), expected > 0

## After rewinddir() or seekdir(), /proc/sys and /proc/sysvipc no longer return "." and ".."

- Line 114, low, ran on Windows.
- Problem: rewinddir() and seekdir() set the flags that say that "." and ".." were already returned. That is right for directories whose own table contains them. For /proc/sys and everything below it, and for /proc/sysvipc without cygserver, readdir() in dir.cc adds them at the end, and skips them now. rewinddir() affects both; seekdir() only affects /proc/sysvipc, because fhandler_procsys has its own.
- Example: opendir ("/proc/sys"), count the entries: 57. rewinddir(), count again: 55. For /proc/sysvipc it is 2, then 0. Linux returns the same entries both times.
- Fix: Don't set the flags in rewinddir() and seekdir(), and let fhandler_dev_disk::readdir() set them, as the readdir() functions of the other tables already do.
- Run: `./run fhandler-virtual/rewind_dots.c`
- Printed:

		BUG: /proc/sys: 57 entries with 2 of . and .., after rewinddir() 55 with 0

## opendir() on virtual directories leaks the DIR when it fails

- Line 82, low, ran on Windows.
- Problem: If there is no free descriptor or open() fails, opendir() returns NULL without freeing dir, its name and its dirent. That is about 400 bytes each time.
- Example: As an ordinary user, call opendir ("/proc/registry/HKEY_LOCAL_MACHINE/SECURITY") 1000 times (EACCES): 432000 bytes are lost. With a full descriptor table, opendir ("/proc") leaks as well, while opendir ("/tmp") doesn't.
- Fix: If res is still NULL after the inner if, free `dir->__d_dirent`, `dir->__d_dirname` and dir. (Tried.)
- Run: `./run fhandler-virtual/opendir_leak.c`
- Printed:

		BUG: 1000 times opendir ("/proc/registry/HKEY_LOCAL_MACHINE/SECURITY") (Permission denied) leaked 432000 bytes, expected 0

## posix_getdents() sets FD_CLOEXEC on the program's descriptor

- Line 90, low, ran on Windows.
- Problem: opendir (fd) marks the descriptor close-on-exec also if the program passed it. POSIX allows that for fdopendir(), but posix_getdents() uses the same function, and must not change the flag. A child program then doesn't get the descriptor.
- Example: fd = open ("/proc", O_RDONLY); fcntl (fd, F_GETFD) is 0; after posix_getdents (fd, ...) it is 1. With getdents64() on Linux it stays 0.
- Fix: Only set the flag in the opendir() methods if fd < 0. Or let posix_getdents() in dir.cc save the flag and restore it with set_close_on_exec().
- Also in: fhandler/disk_file.cc
- Run: `./run fhandler-virtual/cloexec.c`
- Printed:

		BUG: /proc: FD_CLOEXEC is 0 before posix_getdents(), 1 afterwards

## acl() on virtual files pretends that SETACL worked, and GETACL contradicts stat()

- Line 253, low, ran on Windows.
- Problem: For SETACL, facl() returns the 0 of fhandler_base::facl(), so setfacl reports success although nothing changes; chmod fails with EPERM, and Linux says "Operation not supported". For GETACL it always reports the current user as the owner and r--r--r-- or r-xr-xr-x, also where stat() has another owner and mode, as below /proc/registry and /proc/sys.
- Example: "setfacl -m u:SYSTEM:rwx /proc/version" exits with 0. acl ("/proc/registry/HKEY_LOCAL_MACHINE/SECURITY", GETACL, ...) says r-xr-xr-x, while stat() says mode 000 and opendir() fails with EACCES.
- Fix: Fail with ENOTSUP for SETACL. For GETACL, call fstat() and fill the three entries from st_mode, st_uid and st_gid.
- Run: `./run fhandler-virtual/acl.c`
- Printed:

		BUG: /proc/registry/HKEY_LOCAL_MACHINE/SECURITY: mode 000, owner 4294967295 with stat(), mode 555, owner 197608 with acl()

## What else was checked

I checked every function of virtual.cc together with all its subclasses, dir.cc, lseek() in syscalls.cc, dtable::dup_worker() and the cygheap; upstream's virtual.cc is identical. I ran a program for each bug on Windows, compared with Linux wherever the program could run there, and a DLL with small fixes confirmed the causes of the bugs in lseek(), fdopendir(), close(), exec, the failed dup(), rewinddir()'s flags and the opendir() leak. Dropped suspicions: fdopendir() setting FD_CLOEXEC (POSIX leaves it open), the values of fstatvfs(), and the EPERM of fchmod()/fchown(). Not settled: programs that bash starts and that crash inside lseek() on a registry key, such as dd, od and tail, end with exit status 0 and no message, whose cause is outside this file (perhaps pinfo::set_exit_code(), which doesn't set EXITCODE_SET for 0xC0000005).
