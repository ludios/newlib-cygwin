# Bugs found in winsup/cygwin/fhandler/procsys.cc

[README.md](../README.md) explains this.

## Below /proc/sys, symlinks on a real disk, and everything behind them, look like character devices

- Line 199, medium, ran on Windows.
- Problem: exists() opens the file with NtOpenFile() and follows reparse points, which fails with STATUS_IO_REPARSE_TAG_NOT_HANDLED for Cygwin's own symlinks, whether they are the last or an inner component. exists() doesn't know this error and returns its default, virt_chr. So symlinks can't be followed or removed, and any path through one seems to exist. Windows' app execution aliases and network shares that don't exist are shown as devices, too.
- Example: ln -s dir C:/x/link; then lstat("/proc/sys/GLOBAL??/C:/x/link") gives S_IFCHR instead of S_IFLNK, open(".../link/file") fails with EACCES instead of working, and stat(".../link/nonexistent") returns 0 instead of ENOENT. The same happens below /proc/sys/Device/HarddiskVolumeShadowCopy1/, the documented use.
- Fix: In exists(), also return virt_fsfile for STATUS_IO_REPARSE_TAG_NOT_HANDLED, STATUS_BAD_NETWORK_PATH and STATUS_BAD_NETWORK_NAME, so that path_conv looks at the file as usual. With a DLL changed like this, all cases worked.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/reparse.c`
- Printed:

		BUG: lstat ("/proc/sys/GLOBAL??/C:/b/fhandler-procsys/test/rp.d/link") returns 0, mode 020660, expected 0, mode 0120777

## stat() on a named pipe below /proc/sys connects to the pipe's server and takes its instance

- Line 109, medium, ran on Windows.
- Problem: exists() opens the pipe with NtOpenFile() to find out what it is. For a named pipe, each open is a client that connects and disconnects at once. So the server's ConnectNamedPipe() completes, its read fails with ERROR_BROKEN_PIPE, and the next real client gets ERROR_PIPE_BUSY until the server has recovered.
- Example: A program waits in ConnectNamedPipe() on `\\.\pipe\foo` with one instance. stat("/proc/sys/Device/NamedPipe/foo"), which ls -l /proc/sys/Device/NamedPipe/ does for each pipe, makes the server see a client that has already gone. Expected: stat() has no effect on the server, as with a FIFO or socket on Linux.
- Fix: Before NtOpenFile(), recognize paths below \Device\NamedPipe\ and look up the name there with NtQueryDirectoryFile() (the directory can be listed) instead of opening the pipe. Return virt_pipe if it is found.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/pipe_stat.c`
- Printed:

		BUG: after stat(), the server of the pipe has got a client, and its ReadFile() fails with error 109, expected: it still waits for a client, error 536

## opendir() on a directory below /proc/sys leaks a handle each time

- Line 357, medium, ran on Windows.
- Problem: opendir() opens the object directory, copies its contents into a buffer, and then returns without closing dir_hdl. Only the error path closes it, and the DIR doesn't keep the handle, so nothing can close it later.
- Example: 1000 times opendir("/proc/sys") and closedir() leave 1000 more handles open in the process. Expected: none.
- Fix: Call NtClose (dir_hdl) on success, too, e.g. right after the loop that reads the directory, and drop it from the error path behind that. Tried out: no leak anymore.
- Run: `./run fhandler-procsys/dirleak.c`
- Printed:

		BUG: 1000 times opendir() and closedir() of /proc/sys leave 1000 more handles open, expected about 0

## opendir() on an empty directory below /proc/sys fails with ENMFILE

- Line 336, medium, ran on Windows.
- Problem: For an object directory without entries, NtQueryDirectoryObject() returns STATUS_NO_MORE_ENTRIES, which isn't a success status. opendir() treats that as an error, so ls and find report "No more files" instead of showing an empty directory.
- Example: opendir() on an empty object directory returns NULL with errno 89 (ENMFILE). On Windows 11, an elevated find /proc/sys hits this e.g. for /proc/sys/Sessions/1/DosDevices and many directories of AppContainers. Expected: a directory with only . and ..
- Fix: If the status is STATUS_NO_MORE_ENTRIES, set context to 0 and leave the loop as if it had succeeded. (Tried.)
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/emptydir.c`
- Printed:

		BUG: opendir() of an empty object directory fails with errno 89 (No more files), expected: works

## close() leaks the buffers of posix_getdents() for /proc/sys, and it crashes after execve()

- Line 479, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/virtual.cc:165, because [that file](../fhandler-virtual/bugs.md) has the same bug.
- Problem: posix_getdents() keeps a hidden DIR in the fhandler. fhandler_base::close() frees it, and fhandler_base::fixup_after_exec() forgets its pointer, but fhandler_virtual (virtual.cc) replaces both functions and does neither. So each descriptor leaks the DIR, with the 64 KB buffer of /proc/sys, and after execve() the new program uses a pointer into the old one's heap.
- Example: 100 times open("/proc/sys"), posix_getdents(), close() leak 6.6 MB, and nothing for "/". If the program clears FD_CLOEXEC, which posix_getdents() has set, and calls execve(), posix_getdents() in the new program crashes with an access violation or fails with EBADF. Expected: it returns entries, as it does for "/".
- Fix: In fhandler/virtual.cc, call clear_getdents() in fhandler_virtual::close() (tried out, stops the leak), and getdents_dir (NULL) in fhandler_virtual::fixup_after_exec().
- Also in: fhandler/virtual.cc, fhandler/proc.cc, fhandler/process.cc, fhandler/registry.cc
- Run: `./run fhandler-procsys/getdents_leak.c`
- Printed:

		BUG: 100 times open(), posix_getdents() and close() of /proc/sys leak 6595200 bytes, expected 0

## access() says that nobody may read /proc/sys, whose mode is always drwxrwx---

- Line 58, low, ran on Windows.
- Problem: For /proc/sys itself, exists() returns before it looks at the permissions of the object root. So fstat() keeps its guess: mode 0770, owner 544 (Administrators), group 18 (SYSTEM). access() then denies everything to everybody else, including elevated administrators, although everyone may list the directory.
- Example: access("/proc/sys", R_OK | X_OK) returns -1 with EACCES, and test -r /proc/sys is false, while opendir("/proc/sys") works. Expected: 0, and a mode such as 0775.
- Fix: In exists(), if buf is set, open the root directory `"\\"` with READ_CONTROL and call get_object_attribute(), as for other directories, before returning virt_rootdir.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/access.c`
- Printed:

		BUG: opendir("/proc/sys") works, but access ("/proc/sys", R_OK | X_OK) returns -1 (Permission denied), mode 040770, uid 544, gid 18; expected 0

## readlink() below /proc/sys returns nonsense if the target doesn't begin with a backslash

- Line 241, low, ran on Windows.
- Problem: fill_filebuf() puts "/proc/sys" in front of each target, without checking whether it begins with a backslash. Targets that are DOS paths or plain names give paths like /proc/sysC:/WINDOWS/System32, which don't exist.
- Example: readlink("/proc/sys/KnownDlls/KnownDllPath") returns "/proc/sysC:/WINDOWS/System32", and stat() on the link fails with ENOENT. Expected: e.g. /proc/sys/GLOBAL??/C:/WINDOWS/System32. Cygwin's own links winpid.N in /proc/sys/BaseNamedObjects/cygwin1S5-... show /proc/sys312 instead of 312.
- Fix: Add "/proc/sys" only if the target is empty or begins with a backslash. Add "/proc/sys/GLOBAL??/" if it begins with a drive letter and a colon, and return anything else unchanged.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/relative.c`
- Printed:

		BUG: readlink ("/proc/sys/KnownDlls/KnownDllPath") returns "/proc/sysC:/WINDOWS/System32", expected e.g. "/proc/sys/GLOBAL??/C:/WINDOWS/System32"

## rewinddir() below /proc/sys loses . and .., and doesn't read the directory again

- Line 408, low, ran on Windows. The list has it at winsup/cygwin/fhandler/virtual.cc:114, because [that file](../fhandler-virtual/bugs.md) has the same bug.
- Problem: readdir() in dir.cc adds . and .. at the end if the flags of the DIR say that they haven't been returned yet. fhandler_virtual::rewinddir() sets these flags, which is only right for /proc, whose tables contain . and .., and it keeps the old list of objects. seekdir() has the opposite fault: the flags are cleared, so . and .. come again after seeking to a position behind them.
- Example: Read all entries, create an object, call rewinddir(), and read again: . and .. are missing, and so is the new object. POSIX wants the same as after a new opendir(). After seekdir (d, telldir (d)) at the end, readdir() returns . and .. again instead of NULL.
- Fix: Give fhandler_procsys a rewinddir() that reads the directory again, sets the position to 0 and leaves the flags cleared. In seekdir(), set dirent_saw_dot and dirent_saw_dot_dot if pos is more than 0 or 1 behind `__d_internal`, respectively.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/seek.c`
- Printed:

		BUG: readdir() finds 3 entries, 2 of them . and ..; after rewinddir(), it finds 0 of . and .., expected 2

## Files with characters like * or ? in their names can't be found through /proc/sys

- Line 113, low, ran on Windows.
- Problem: On disk, Cygwin replaces the characters " * : < > ? | in names by private Unicode characters. Neither exists() nor get_nt_native_path() in path.cc does that for paths below /proc/sys, but readdir() does convert the names back. So readdir() returns names that lstat() and unlink() can't find.
- Example: touch `'C:/x/a*b'`; then readdir() of /proc/sys/GLOBAL??/C:/x returns `"a*b"`, but lstat() on it fails with ENOENT, and so does rm. Expected: works, as with other names in the same directory.
- Fix: In path.cc, once exists() has found a real file system at some inner component, call transform_chars() on the part of the native path behind it. exists() must also return virt_fsfile instead of virt_none for STATUS_OBJECT_NAME_INVALID if the parent isn't an object directory.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/special.c`
- Printed:

		BUG: in /proc/sys/GLOBAL??/C:/b/fhandler-procsys/test/sp.dir, readdir() returns "a*b", but lstat() on it fails with No such file or directory, expected: works

## lstat() fails with ENOENT for devices that readdir() lists in /proc/sys/Device

- Line 121, low, ran on Windows.
- Problem: Drivers of some devices answer each open with STATUS_OBJECT_NAME_NOT_FOUND or STATUS_OBJECT_NAME_INVALID. exists() takes that for a missing file, although it already knows that the object exists: NtOpenDirectoryObject() has just failed with STATUS_OBJECT_TYPE_MISMATCH, and the parent is an object directory.
- Example: ls -l /proc/sys/Device or find /proc/sys on a plain Windows 11 prints "No such file or directory" for 00000036, 00000037, 00000038 and lwm. Expected: character devices.
- Fix: Remember whether NtOpenDirectoryObject() on the path itself returned STATUS_OBJECT_TYPE_MISMATCH. If so, and if internal is true, return virt_chr for the "not found" and "name invalid" errors of NtOpenFile().
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/unopenable.c`
- Printed:

		BUG: for 4 devices in /proc/sys/Device, lstat() fails with ENOENT although they exist, e.g. "00000036", expected 0

## opendir() fails with EFBIG for object directories with more than a few thousand objects

- Line 345, low, ran on Windows.
- Problem: opendir() gives up if the list of objects doesn't fit into 512 KB. That is enough for roughly 4000 to 8000 objects, depending on the length of their names. Programs can create more named events, mutexes or sections than that.
- Example: A directory with 8000 events whose names have about 30 characters: opendir() returns NULL with errno 27 (EFBIG, "File too large"). Expected: works.
- Fix: Keep doubling the buffer until the status isn't STATUS_MORE_ENTRIES or realloc() fails, instead of stopping after 4 rounds.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/bigdir.c`
- Printed:

		BUG: opendir() of a directory with 8000 objects fails with errno 27 (File too large), expected: works

## stat() shows objects with non-ASCII names below /proc/sys as directories

- Line 35, low, ran on Windows.
- Problem: mk_unicode_path() casts each byte of the UTF-8 path to WCHAR, because "the NT device namespace is ASCII only", which isn't true. Since char is signed, bytes above 0x7f even become 0xFFxx. So exists() doesn't find the object and returns virt_fsfile, and path_conv then treats it as a file on a disk.
- Example: Create an event \BaseNamedObjects\procsys-Müller: lstat() on it below /proc/sys returns mode 040755, a directory, while the same event without the umlaut is a character device (020660).
- Fix: Convert the path with sys_mbstowcs() in mk_unicode_path(), then replace the slashes. (Tried.)
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/nonascii.c`
- Printed:

		BUG: lstat() on an event with an umlaut in its name returns mode 040755, expected 020660, as for other events

## open() below /proc/sys fails with EBADF for events and keys, and with O_PATH

- Line 466, low, ran on Windows.
- Problem: open() passes everything that isn't a directory to fhandler_base::open(), which calls NtCreateFile(). That only works for devices and files. For other objects, such as events, keys and symbolic links to directories, it fails with STATUS_OBJECT_TYPE_MISMATCH, which becomes EBADF.
- Example: open("/proc/sys/DosDevices", O_PATH | O_NOFOLLOW) fails with EBADF, while the same works for /proc/self and on Linux. open("/proc/sys/REGISTRY", O_RDONLY) fails with EBADF, as if the program had used a wrong descriptor. Expected: e.g. ENXIO.
- Fix: With O_PATH, set the flags, call nohandle (true) and return 1, as for directories. Otherwise, change the errno to ENXIO if fhandler_base::open() failed because the object isn't a file.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/opath.c`
- Printed:

		BUG: lstat ("/proc/sys/DosDevices") returns 0, open (..., O_PATH | O_NOFOLLOW) fails (Bad file descriptor), expected: works

## lseek() on an open device below /proc/sys always fails, without setting errno

- Line 216, low, ran on Windows.
- Problem: fhandler_procsys has no lseek(), so fhandler_virtual::lseek() runs. It calls fill_filebuf(), which here only works for symbolic links, and returns -1 without setting errno. The real handle is never asked.
- Example: lseek (fd, 0, SEEK_SET) on /proc/sys/Device/Null returns -1 and leaves errno at 0, while it returns 0 for /dev/null. dd if='/proc/sys/GLOBAL??/NUL' skip=1 reports "cannot skip to specified offset". It fails for directories, too.
- Fix: Add fhandler_procsys::lseek(), which calls fhandler_base::lseek() if there is a handle. For directories, which have none, let it only set the position.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/seekdev.c`
- Printed:

		BUG: lseek (fd, 0, SEEK_SET) on /proc/sys/Device/Null returns -1, errno 0, expected 0, or -1 with an errno

## readdir() below /proc/sys returns a d_ino that is never the st_ino of the entry

- Line 382, low, ran on Windows.
- Problem: st_ino is a hash of the native path. readdir() continues the hash of the directory with the name, but forgets the backslash between them in subdirectories. In addition, hash_path_name (ino_t, const char `*)` in path.cc includes the terminating NUL in the hash, because sys_mbstouni() counts it, so even the entries of /proc/sys itself are wrong.
- Example: Compare d_ino of each entry of /proc/sys/Device with st_ino from lstat(): 186 of 188 differ, all but . and .. Expected: the same, as POSIX says.
- Fix: Add `L"\\"` to the hash before the name, unless the directory is /proc/sys itself, and make sys_mbstouni() (wchar.h) return the length without the NUL, as its comment says. Hashing the separator and dbi->ObjectName instead was tried out: all numbers match.
- Also in: dir.cc
- Run: `./run fhandler-procsys/dino.c`
- Printed:

		BUG: in /proc/sys/Device, 186 of 188 entries have a d_ino that isn't st_ino, e.g. 00000030: d_ino 0x683d32c3590da3f1, st_ino 0x74868e8a0031e87, expected 0

## readdir() in /proc/sys/BaseNamedObjects returns names with a slash, which nothing can open

- Line 380, low, ran on Windows.
- Problem: Names of NT objects may contain a slash, and readdir() copies them unchanged into d_name. A name with a slash is not allowed there, and stat() on it looks for a subdirectory and fails. The code for /proc/registry encodes such characters as %2f.
- Example: On a plain Windows 11, readdir() of /proc/sys/BaseNamedObjects returns e.g. "EVENT_READYROOT/CIMV2WMI SELF-INSTRUMENTATION EVENT PROVIDER", and lstat() on it fails with ENOENT, so ls -l and find print errors. Expected: a name without a slash that works.
- Fix: Encode a slash in an object's name as %2f (and % as %25) in readdir(), and decode it in mk_unicode_path(), as registry.cc does for keys.
- Run: `CC_ARGS=-lntdll ./run fhandler-procsys/slash.c`
- Printed:

		BUG: readdir() of /proc/sys/BaseNamedObjects returns 3 names with a slash, e.g. "EVENT_READYROOT/CIMV2WMI SELF-INSTRUMENTATION EVENT PROVIDER", and lstat() fails for 3 of them, expected 0

## What else was checked

I read all of procsys.cc with virtual.cc and the parts of path.cc, dir.cc and base.cc that it depends on, and showed every reported bug with the unchanged DLL. With a changed DLL I also confirmed the causes of the symlink, handle leak, empty directory, posix_getdents() leak, non-ASCII and d_ino bugs. These suspicions were wrong: read() on a directory does give EISDIR, creating files with special characters in their names works, block devices get another fhandler and aren't affected by the lseek() bug, and the EINVAL for O_CREAT | O_EXCL can't be reached. Not settled: open() on a named pipe below /proc/sys always fails with ENOENT because path.cc turns it into FH_PIPE, but the documentation says that direct device access isn't supported yet, so I left that out.
