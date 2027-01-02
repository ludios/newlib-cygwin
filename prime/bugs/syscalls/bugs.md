# Bugs found in winsup/cygwin/syscalls.cc

[README.md](../README.md) explains this.

## mkfifo() and mknod() ignore the umask, so every user may open the FIFO

- Line 3493, high, ran on Windows.
- Problem: mknod() passes the mode unchanged to mknod_worker(), and neither that nor symlink_worker() applies the umask. So a FIFO that is made with umask 077 gets mode 0666, and Cygwin checks exactly this mode when somebody opens it. The mkfifo utility relies on the system call for the umask, too.
- Example: umask (077); mkfifo ("f", 0666); stat() says 0666, expected 0600. In a shell: umask 077; mkfifo f; ls -l f shows prw-rw-rw-.
- Fix: In mknod(), call mknod_worker() with mode & ~cygheap->umask (tried with a changed DLL). Don't do it in mknod_worker() itself, because chmod_device() uses that, too.
- Run: `./run syscalls/fifoumask.c`
- Printed:

		BUG: mkfifo (0666) with umask 077 makes mode 0666, expected 0600

## openat(), fstatat() and the other `*at()` functions overflow a buffer with very long absolute paths

- Line 4646, medium, ran on Windows.
- Problem: gen_full_path_at() copies an absolute pathname with stpcpy() into a temporary buffer of 32768 bytes, without checking the length. Only relative paths are checked against PATH_MAX. Longer paths overwrite the heap of these buffers, and Windows ends the process.
- Example: fstatat (AT_FDCWD, path, &st, 0) or openat() with an absolute path of 40000 characters: the process dies silently with exit status 127, expected -1 with ENAMETOOLONG, as from stat() and open().
- Fix: In the branch for absolute paths, fail with ENAMETOOLONG if strlen (pathname) >= NT_MAX_PATH, before copying.
- Run: `./run syscalls/atlong.c`
- Printed:

		BUG: fstatat() with an absolute path of 40000 characters: the process died or got a wrong errno, status 0x7f00, expected ENAMETOOLONG

## rename() overflows a buffer with a very long path that ends in a slash

- Line 2331, medium, ran on Windows.
- Problem: To remove trailing slashes, rename2() copies the path with stpcpy() into a temporary buffer of 32768 bytes, before anything has checked its length. It does this for the old path and, in line 2389, for the new one. mkdir() and rmdir() in dir.cc do the same.
- Example: rename (path, "/tmp/x") with a path of 40000 characters that ends in '/': the process dies, expected -1 with ENAMETOOLONG.
- Fix: Fail with ENAMETOOLONG if olen or nlen is >= NT_MAX_PATH before copying, and do the same in mkdir() and rmdir().
- Also in: dir.cc
- Run: `./run syscalls/renlong.c`
- Printed:

		BUG: rename() of 40000 characters with a trailing slash: the process died or got a wrong errno, status 0x7f00, expected ENAMETOOLONG

## rename() turns a .lnk symlink into a regular file

- Line 2487, medium, ran on Windows.
- Problem: path_conv::is_lnk_special() in local_includes/path.h is no longer true for symlinks that are stored as Windows shortcuts, since commit 890086ad3704 (January 2025). So rename() doesn't append .lnk to the new name, and a shortcut without this suffix is just a regular file with binary data. Hard links to such symlinks have the same problem in fhandler/disk_file.cc.
- Example: export CYGWIN=winsymlinks:lnk; ln -s target a; mv a b; readlink b fails, and b is a regular file, expected "target". ln -P c d has the same effect on d.
- Fix: In local_includes/path.h, make is_lnk_special() return is_lnk_symlink () || (is_fs_special () && !issocket ()), as it was before commit 890086ad3704. With a changed DLL, this fixed both mv and ln -P.
- Also in: fhandler/disk_file.cc
- Run: `./run syscalls/lnkmove.sh`
- Printed:

		BUG: after mv of a .lnk symlink, readlink says '', expected target; it is a regular file

## truncate() drops all fcntl() locks that the process has on the file

- Line 3231, medium, ran on Windows.
- Problem: truncate() opens the file, calls ftruncate(), and closes it. Closing any descriptor of a file releases all POSIX record locks of the process on that file. So the program silently loses its lock, and another process can get it. On Linux, truncate() doesn't touch locks.
- Example: fcntl (fd, F_SETLK, write lock); truncate ("file", 1); then another process can lock the same file, expected: it can't.
- Fix: Don't use a descriptor: make an fhandler with build_fh_name(), open it for writing, call its fallocate (`__FALLOC_FL_TRUNCATE`, 0, length), and close it in a way that leaves the locks of the process alone.
- Run: `./run syscalls/trunclock.c`
- Printed:

		BUG: after truncate(), another process can lock the file that we have locked with fcntl(), expected: cannot

## truncate() fails with EACCES if the file may be written but not read

- Line 3231, medium, ran on Windows.
- Problem: truncate() opens the file with O_RDWR, so it needs read permission, too. POSIX and Linux only require write permission.
- Example: chmod 0200 file, then truncate ("file", 1) as a normal user: -1 with EACCES, expected 0. open ("file", O_WRONLY) works.
- Fix: Open the file with O_WRONLY instead of O_RDWR.
- Run: `./run syscalls/truncwo.c`
- Printed:

		BUG: truncate() of a file with mode 0200: -1, Permission denied, expected 0

## fstatat() and fchownat() with AT_EMPTY_PATH use the old name instead of the descriptor

- Line 4667, medium, ran on Windows.
- Problem: With AT_EMPTY_PATH and an empty path, gen_full_path_at() returns the name under which the descriptor was opened, and the functions then look up this name. So after a rename() they work on whatever file has that name now, or fail, and they always fail for pipes. fstatat() also follows a symlink that was opened with O_PATH | O_NOFOLLOW.
- Example: fd = open ("a"); rename ("a", "b"); create a new "a"; fstatat (fd, "", &st, AT_EMPTY_PATH) returns the data of the new "a", expected that of fd. With a pipe it fails with ENOENT, expected success.
- Fix: If the path is empty, AT_EMPTY_PATH is set and dirfd isn't AT_FDCWD, return fstat (dirfd, st) in fstatat() (tried with a changed DLL), and call the fhandler's fchown() in fchownat().
- Run: `./run syscalls/emptypath.c`
- Printed:

		BUG: fstatat (fd, "", AT_EMPTY_PATH) of a renamed file returned 0 and ANOTHER file, expected the same as fstat()

## openat() and the other `*at()` functions use the wrong directory after it was renamed

- Line 4667, medium, ran on Windows.
- Problem: gen_full_path_at() puts the name that the directory had when it was opened in front of the relative path. If the directory has been renamed since, the call fails, or works in another directory that has the old name now. Avoiding exactly that is the purpose of these functions, and nothing in Cygwin's documentation mentions the difference.
- Example: fd = open ("d1", O_RDONLY | O_DIRECTORY); rename ("d1", "d2"); mkdir ("d1"); openat (fd, "new", O_CREAT | O_WRONLY, 0644) makes d1/new, expected d2/new. Without the new d1, it fails with ENOENT.
- Fix: In gen_full_path_at(), ask Windows for the current path of the directory's handle (GetFinalPathNameByHandleW()), and if it differs from the one in cfd->pc, convert it to a POSIX path and use that instead of cfd->get_name().
- Run: `./run syscalls/dirfd.c`
- Printed:

		BUG: openat (fd, "new", O_CREAT) after renaming the directory made the file in ANOTHER directory with the old name, expected in the directory of fd

## pclose() returns -1 and leaves a zombie if writing the rest fails

- Line 4618, medium, ran on Windows.
- Problem: If fclose() fails, pclose() returns at once and doesn't call waitpid(). That happens whenever the child has ended without reading everything that is still in the buffer (EPIPE). The child's exit status is lost, and it stays a zombie. glibc waits anyway and returns the status.
- Example: With SIGPIPE ignored: f = popen ("exit 3", "w"); fputs ("x", f); sleep (2); pclose (f) returns -1, expected 0x300. Afterwards, waitpid (-1, NULL, WNOHANG) still finds the child.
- Fix: Remember the result of fclose(), call waitpid() in any case, and return the status. Return -1 only if fclose() failed and the status is 0.
- Run: `./run syscalls/pclose.c`
- Printed:

		BUG: pclose() returned 0xffffffff, expected 0x300; afterwards there was a zombie, expected no

## unlink() reports success but doesn't delete an open file with the attribute "temporary"

- Line 337, medium, ran on Windows.
- Problem: try_to_bin() takes every file with FILE_ATTRIBUTE_TEMPORARY for one that open() has just made with O_TMPFILE: it only renames it, and never deletes it. On a network share, it renames the file to its own name, so nothing happens at all. On FAT32, the file stays in $RECYCLE.BIN forever. Local NTFS normally uses POSIX semantics and doesn't get there.
- Example: On a share or FAT32: chattr +t file, or a Windows program sets the attribute; keep the file open; unlink ("file") returns 0. After close(), the file is still there, expected gone.
- Fix: Give try_to_bin() a parameter that only open() sets for O_TMPFILE, and test that in lines 337 and 498 instead of the attribute.
- Run: `ADMIN=1 ./run syscalls/tempattr.c`
- Printed:

		BUG: unlink ("//localhost/c$/b/syscalls/test/ta/temp-attribute") returned 0, and after close(), //localhost/c$/b/syscalls/test/ta/temp-attribute STILL EXISTS

## Files made with O_TMPFILE and linkat() stay hidden and "temporary" for Windows

- Line 4936, medium, ran on Windows.
- Problem: fhandler_disk_file::link() wants to remove these two attributes, but fails with STATUS_INVALID_PARAMETER, because pc.file_attributes() is still 0xffffffff. Since commit c86c08e0ab41 (July 2025), fhandler_base::open() in fhandler/base.cc only records the attributes of a new file with O_CREAT, not with O_TMPFILE. So Explorer and other Windows programs don't show the file, and unlink() on a share hits the bug with the temporary attribute.
- Example: fd = open (".", O_TMPFILE | O_RDWR, 0666); linkat (fd, "", AT_FDCWD, "new", AT_EMPTY_PATH); the attributes of "new" are 0x122, expected 0x20.
- Fix: In winsup/cygwin/fhandler/base.cc, line 748, test for flags & (O_CREAT | O_TMPFILE) instead of flags & O_CREAT. With a changed DLL, the attributes were right then.
- Run: `./run syscalls/tmplink.c`
- Printed:

		BUG: after linkat (fd, "", AT_EMPTY_PATH), the attributes are 0x122, after close() 0x122, dir entry 0x122, expected no 0x2 (hidden) and 0x100 (temporary)

## rename() can't replace a FIFO or a device file, and fails with EROFS

- Line 2407, medium, ran on Windows.
- Problem: The check that keeps files out of virtual file systems also rejects a target that is a FIFO or a device file on disk. The same check for the old path has an exception for them (!oldpc.is_fs_special ()), the one for the new path doesn't.
- Example: mkfifo p; mv -f file p fails with "Read-only file system", expected success.
- Fix: Add && !newpc.is_fs_special () to the condition (tried with a changed DLL). Keep the error for message queues, because their files have no .lnk suffix, which line 2554 cuts off without looking.
- Run: `./run syscalls/renfifo.c`
- Printed:

		BUG: rename (file, existing FIFO) returned -1, Read-only file system, expected 0

## rename() crashes if the new name is the "exe" or "lnk" at the end of a longer string

- Line 2223, medium, ran on Windows.
- Problem: rename_append_suffix() compares the 4 characters at path + len - 4 with ".lnk" and ".exe", even if the path is shorter than that, so it reads in front of it. If the suffix matches there, len becomes negative, and stpncpy() overwrites the stack until the process crashes.
- Example: With an existing prog.exe: char name[] = "prog.exe"; rename ("prog", strchr (name, '.') + 1) ends with SIGSEGV, expected a file named exe.exe. The same happens with "lnk" and a FIFO.
- Fix: Only compare the suffixes if len >= 4 (tried with a changed DLL). The comparisons in lines 2381 and 2428 need the same check.
- Run: `./run syscalls/renexe.c`
- Printed:

		BUG: rename ("prog", "exe"): the process ended with status 0xb, expected success

## isatty() doesn't set errno, which makes nohup write to the wrong file

- Line 1771, medium, ran on Windows.
- Problem: For a descriptor that isn't a terminal, isatty() returns 0 but leaves errno alone. Linux sets ENOTTY. nohup of coreutils looks at errno after isatty() to see whether stdout is closed, and finds the EBADF of an earlier call for stdin.
- Example: On a terminal: nohup sh -c 'echo err >&2' <&- >log. On Cygwin, "err" ends up in nohup.out and log stays empty. On Linux, "err" is in log.
- Fix: Call set_errno (ENOTTY) in isatty() if is_tty() returns 0 (Tried.)
- Run: `./run syscalls/isatty.c`
- Printed:

		BUG: isatty (/dev/null) returned 0 and left errno alone, expected 0 and Inappropriate ioctl for device

## pwrite() with offset -1 appends to the file instead of failing with EINVAL

- Line 1447, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/disk_file.cc:1974, because [that file](../fhandler-disk_file/bugs.md) has the same bug.
- Problem: fhandler_disk_file::pwrite() in fhandler/disk_file.cc gives the offset to NtWriteFile() without checking it. Windows takes -1 as "write to the end of the file". So if a program uses the result of a failed lseek() as the offset, its data silently goes to the wrong place.
- Example: pwrite (fd, "x", 1, -1) on a file of 4 bytes returns 1, and the file has 5 bytes afterwards, expected -1 with EINVAL.
- Fix: Fail with EINVAL if offset < 0 in fhandler_disk_file::pwrite() in fhandler/disk_file.cc.
- Run: `./run syscalls/pwriteneg.c`
- Printed:

		BUG: pwrite (fd, "x", 1, -1) returned 1, No error, and the file has 5 bytes, expected -1, Invalid argument, 4 bytes

## fsync() fails with EACCES if the file was opened with O_RDONLY

- Line 2024, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/base.cc:1896, because [that file](../fhandler-base/bugs.md) has the same bug.
- Problem: fhandler_base::fsync() in fhandler/base.cc calls FlushFileBuffers(), which needs a handle with write access, and passes its error on. Linux and POSIX allow fsync() on any descriptor of a file, and programs use that to sync files that somebody else has written.
- Example: fd = open ("file", O_RDONLY); fsync (fd) returns -1 with EACCES, expected 0.
- Fix: In fhandler_base::fsync() in fhandler/base.cc, on ERROR_ACCESS_DENIED, reopen the file by its handle with write access and flush that handle. If this isn't allowed, return 0.
- Run: `./run syscalls/fsyncro.c`
- Printed:

		BUG: fsync() of a file opened with O_RDONLY returned -1, Permission denied, expected 0

## getusershell() returns every word of the comments in /etc/shells

- Line 4397, medium, ran on Windows.
- Problem: getusershell() splits /etc/shells into words and doesn't know that # begins a comment. So a shell that the administrator has commented out with "# /bin/zsh" is still returned as valid, and so are words like "Shells". glibc and the BSDs skip comments.
- Example: /etc/shells contains "# Shells that users may have:", "/bin/sh" and "# /bin/zsh". getusershell() returns "#", "Shells", ..., "/bin/sh", "#", "/bin/zsh", expected only "/bin/sh".
- Fix: As glibc does, skip everything in a line before the first '/', end a name at whitespace or '#', and skip the rest of the line after a '#'.
- Run: `./run syscalls/usershell.c`
- Printed:

		BUG: 8 words of comments returned, among them /bin/zsh, expected only /bin/sh

## setpriority() reports success for a process or group that doesn't exist

- Line 3951, medium, ran on Windows.
- Problem: The loop over all processes doesn't remember whether it has found one that matches. If there is none, error stays 0, and the function returns 0. getpriority() does this right, with ESRCH.
- Example: setpriority (PRIO_PROCESS, PID of an ended process, 5) returns 0, expected -1 with ESRCH. The same with PRIO_PGRP.
- Fix: Start with error = ESRCH, set it to 0 when the first process matches, and let later errors overwrite it.
- Run: `./run syscalls/setprio.c`
- Printed:

		BUG: setpriority (PRIO_PROCESS, PID of an ended process, 5) returned 0, No error, expected -1, No such process

## open() with O_TMPFILE | O_EXCL fails if the directory is a symlink

- Line 1488, medium, ran on Windows.
- Problem: open() doesn't follow a symlink in the last component if O_EXCL is set. That is only right together with O_CREAT. With O_TMPFILE, O_EXCL has another meaning (the file can't be linked later), and the path names the directory.
- Example: ln -s dir link; open ("link", O_TMPFILE | O_RDWR | O_EXCL, 0600) fails with ENOTDIR, expected success. Without O_EXCL, it works.
- Fix: Use PC_SYM_NOFOLLOW if O_NOFOLLOW is set, or if both O_CREAT and O_EXCL are set, instead of for O_EXCL alone.
- Run: `./run syscalls/otmpsym.c`
- Printed:

		BUG: open (symlink to a directory, O_TMPFILE | O_RDWR | O_EXCL): Not a directory, expected success

## setpgid() accepts groups that don't exist, and lets session leaders leave their group

- Line 3370, low, ran on Windows.
- Problem: setpgid() stores any positive number as the process group. It neither checks that such a group exists in the same session, nor that the process isn't a session leader. Linux and POSIX require EPERM for both. So a program doesn't notice that the group it wanted to join is already gone.
- Example: setpgid (0, PID of an ended process) returns 0, and getpgrp() returns that number, expected -1 with EPERM. After setsid(), setpgid (0, group of the parent) returns 0, too, expected EPERM.
- Fix: Fail with EPERM if p->sid == p->pid, or if pgid != pid and no process with this pgid and the same sid exists (look with winpids, as setpriority() does).
- Run: `./run syscalls/setpgid.c`
- Printed:

		BUG: setpgid (0, a group that doesn't exist)) returned 0, No error, and the process group is that one, expected -1, Operation not permitted

## open() loses a descriptor number if a signal handler or cancellation ends it while it waits

- Line 1567, low, ran on Windows.
- Problem: open() reserves the number in the descriptor table before it opens the file. If it waits for the other end of a FIFO, and a signal handler calls siglongjmp() or the thread is cancelled, nobody takes the reservation back. The number can never be used by open() again, and after about 3200 times, open() fails with EMFILE.
- Example: Leave open ("fifo", O_RDONLY) twice with siglongjmp() from a SIGALRM handler. Then the lowest free descriptor is 5 instead of 3.
- Fix: For FIFOs, don't reserve a number before open_with_arch(). Look for a free one afterwards, and close the FIFO again if there is none.
- Run: `./run syscalls/openjmp.c`
- Printed:

		BUG: after leaving open (FIFO) twice with siglongjmp(), the lowest free descriptor is 5, expected 3

## linkat() with AT_EMPTY_PATH can link the wrong file if another thread closes the descriptor

- Line 4915, low, ran on Windows with a changed DLL.
- Problem: linkat() keeps a plain pointer to the fhandler, but the cygheap_fdget that holds the reference ends with the inner block, in line 4917. If another thread closes the descriptor before line 4936, fh->link() uses freed memory, or the fhandler of another file that is there by then.
- Example: One thread calls linkat (fd, "", AT_FDCWD, "new", AT_EMPTY_PATH), another one closes fd and opens other files. "new" can become a link to one of the other files.
- Fix: Make newpath first, and call and return cfd->link (newpath) inside the block where cfd exists.
- Printed:

		linkat succeeded, ANOTHER file / BUG: linkat (fd, "", AT_EMPTY_PATH) while another thread closes fd: status 0x100, expected 0 (with Sleep (500) before the call in line 4936)

## rmdir() leaks a handle if the directory only holds files that wait for deletion

- Line 1030, low, ran on Windows.
- Problem: On FAT32 and network shares, unlink_nt() tries 20 times to delete such a directory. After the last time, status2 is still STATUS_SUCCESS, so the code takes the branch for a failed NtOpenFile() and sets fh to NULL without closing it. The leaked handle keeps the directory open until the process ends.
- Example: On F:, a Windows program has dir/x open with FILE_SHARE_DELETE, and the file has been deleted. Each rmdir ("dir") fails with ENOTEMPTY and leaves one more handle open.
- Fix: Only set fh to NULL if NtOpenFile() really failed: add !NT_SUCCESS (status2) to the condition in line 1027, and don't enter the last branch with success either.
- Run: `./run syscalls/rmdirleak.c`
- Printed:

		BUG: 5 times rmdir(), which fails with "Directory not empty", left 5 more handles open, expected 0

## pclose() crashes if the descriptor of the stream is already closed

- Line 4603, low, ran on Windows.
- Problem: pclose() reads the fhandler directly from the descriptor table and uses it without checking for NULL. If the program has closed the descriptor itself, this is a null pointer. glibc returns -1.
- Example: f = popen ("exit 0", "r"); close (fileno (f)); pclose (f) ends with SIGSEGV, expected -1.
- Fix: Get the fhandler with cygheap_fdget in an inner block, and return -1 (EBADF) if it is < 0. The block must end before fclose(), so that no reference is left.
- Run: `./run syscalls/pclosefd.c`
- Printed:

		BUG: pclose() after close (fileno (f)): the process ended with status 0xb, expected -1 from pclose()

## system() returns 127 instead of exit status 127 if /bin/sh can't be started

- Line 2887, low, ran on Windows.
- Problem: The comment says that the result should be as if the shell had called exit (127). But 127 as a wait status doesn't mean that: WIFEXITED is false and WEXITSTATUS is 0. Linux returns 127 << 8.
- Example: chroot() into an empty directory, then system ("exit 0") returns 0x7f, expected 0x7f00.
- Fix: Set res to 127 << 8.
- Run: `./run syscalls/sysnosh.c`
- Printed:

		BUG: system() without /bin/sh returned 0x7f, for which WIFEXITED is 0 and WEXITSTATUS 0, expected 0x7f00 (1 and 127)

## getutxid(), getutxline() and pututxline() write into their const argument

- Line 4303, low, ran on Windows.
- Problem: These functions, and updwtmpx(), set ut_time in the structure of the caller, although it is const. If that is a static const object, it is in read-only memory. Then the first three return NULL with EFAULT, and updwtmpx() has no handler for the fault at all.
- Example: static const struct utmpx id = { .ut_type = BOOT_TIME }; getutxid (&id) returns NULL with EFAULT, expected the entry. Without const, it works.
- Fix: Copy the argument into a local struct utmpx, set ut_time there, and pass the copy on. pututxline() then has to return the copied data, as it already does with utx.
- Run: `./run syscalls/utxconst.c`
- Printed:

		BUG: getutxid (&static_const_struct) returned NULL, Bad address, expected the entry

## mkfifo() and mknod() set a wrong errno or none if the name is too long

- Line 3449, low, ran on Windows.
- Problem: For a path of PATH_MAX characters or more, mknod() returns -1 without setting errno. For a name of 256 characters, path_conv reports ENAMETOOLONG in w32path.error, but mknod() only asks exists(), which is true then, so it fails with EEXIST.
- Example: mkfifo() with a path of 5000 characters leaves errno alone, and with a name of 256 characters sets EEXIST, expected ENAMETOOLONG for both.
- Fix: Call set_errno (ENAMETOOLONG) before leaving in line 3450, and check w32path.error before w32path.exists ().
- Run: `./run syscalls/mkfifolong.c`
- Printed:

		BUG: mkfifo() with a name of 256 characters returned -1, File exists, expected File name too long

## pathconf() reports ENOENT for every invalid path

- Line 2948, low, ran on Windows.
- Problem: Unlike the other functions, pathconf() doesn't look at fh->error (). So ENOTDIR, ELOOP and ENAMETOOLONG all become ENOENT, which a program may take as "doesn't exist yet".
- Example: pathconf ("file/x", `_PC_NAME_MAX)` where file is a regular file: ENOENT, expected ENOTDIR. With a symlink loop: ENOENT, expected ELOOP.
- Fix: Before the check of fh->exists (), call set_errno (fh->error ()) if fh->error () is set, as statvfs() does.
- Run: `./run syscalls/pathconf.c`
- Printed:

		BUG: pathconf ("pc.file/x") returned -1, No such file or directory, expected Not a directory

## readlinkat() treats any path as empty if the descriptor isn't a directory

- Line 5004, low, ran on Windows.
- Problem: If gen_full_path_at() fails with ENOTDIR or ENOENT, readlinkat() assumes that the path was empty. So a path that isn't empty gets ENOENT instead of ENOTDIR, and if the descriptor is a symlink that was opened with O_PATH | O_NOFOLLOW, the call succeeds and returns the target of that symlink.
- Example: lfd = open ("link", O_PATH | O_NOFOLLOW); readlinkat (lfd, "nonexistent", buf, 99) returns the target of "link", expected -1 with ENOTDIR. With a regular file it is ENOENT, expected ENOTDIR.
- Fix: Only go on after the error if `*pathname` is '\0', and leave with the errno of gen_full_path_at() otherwise.
- Run: `./run syscalls/readlinkat.c`
- Printed:

		BUG: readlinkat (symlink, "nonexistent") returned 6, target, expected -1, Not a directory

## futimesat() with a NULL path fails with ENOTDIR for everything but directories

- Line 4873, low, ran on Windows.
- Problem: With a NULL path, futimesat() should set the times of the descriptor itself. But gen_full_path_at() only accepts descriptors that aren't directories if AT_EMPTY_PATH is set, and futimesat() passes only `_AT_NULL_PATHNAME_ALLOWED`. For directories, it goes by their old name, too.
- Example: futimesat (descriptor of a regular file, NULL, NULL) returns -1 with ENOTDIR, expected 0.
- Fix: In futimesat(), return futimes (dirfd, times) if pathname is NULL and dirfd isn't AT_FDCWD.
- Run: `./run syscalls/futimesat.c`
- Printed:

		BUG: futimesat (descriptor of a file, NULL, NULL) returned -1, Not a directory, expected 0

## tmpfile() fails if TMPDIR names a directory that doesn't exist

- Line 5208, low, ran on Windows.
- Problem: tmpfile() only tries the directory in TMPDIR, even if the variable is empty or names a directory that is gone. glibc doesn't use TMPDIR for tmpfile() at all, so it works there.
- Example: TMPDIR=/nonexistent, then tmpfile() returns NULL with ENOENT, expected a stream, as /tmp exists.
- Fix: If open() fails with the directory from TMPDIR, try again with P_tmpdir.
- Run: `./run syscalls/tmpdir.c`
- Printed:

		BUG: tmpfile() with TMPDIR=/nonexistent: No such file or directory, expected success, as /tmp exists

## open() with O_TMPFILE, and so tmpfile(), leaks the name of the file

- Line 1534, low, ran on Windows.
- Problem: open() allocates new_path for the unique name and only frees it if build_fh_name() fails. If it succeeds, the memory is lost: the length of the directory's name plus 44 bytes for each call.
- Example: 200 times fclose (tmpfile ()) leaves 12800 more bytes allocated, expected 0.
- Fix: Call free (new_path) right after build_fh_name(), before looking at its result (keep errno).
- Run: `./run syscalls/tmpleak.c`
- Printed:

		BUG: 200 times tmpfile() and fclose() left 12800 more bytes allocated, expected about 0

## strace shows the argument of getsid() as its result, and garbage as its argument

- Line 1254, low, ran on Windows.
- Problem: The format in syscall_printf() has two conversions, but the call only passes pid. So res is missing. The function itself returns the right value.
- Example: strace of a program that calls getsid (0) in session 1671 shows "0 = getsid(-44025840)", expected "1671 = getsid(0)".
- Fix: Pass res before pid.
- Run: `./run syscalls/getsid.sh`
- Printed:

		BUG: strace shows '0 = getsid(-44025840)', expected the SID and getsid(0)

## What else was checked

I read all of syscalls.cc and compared about 150 edge cases with Linux. All 33 bugs are in upstream, too, and three are caused in other files: fhandler/base.cc (fsync, hidden O_TMPFILE files) and fhandler/disk_file.cc (pwrite). Wrong suspicions: access() and fstatat() on /proc/self/fd/N of pipes, lseek() on directories after posix_getdents(), nested chroot(), close_range() with SO_LINGER, renaming or deleting running programs, the utmp descriptor without close-on-exec (glibc does the same), and setgid() to a foreign group (a comment in newgrp.c says it is on purpose). I left out trifles: fstat() crashes on an invalid pointer, open() of a directory with O_CREAT or O_TRUNC succeeds, pipe2() accepts unknown flags, utmpname() leaks the old name, and on FAT32 a failed rmdir() of an open directory removes its read-only attribute. I didn't test seteuid() to other users, NFS, Samba servers, or Hyper-V containers, where rename() seems to leak a handle before its retry in line 2839.
