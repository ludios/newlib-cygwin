# Bugs found in winsup/cygwin/path.cc

[README.md](../README.md) explains this.

## A crafted .lnk file overflows the stack of every program that looks at it

- Line 2424, high, ran on Windows.
- Problem: check_shortcut() copies the description of a shortcut that begins with `":\"` with strcpy() into symlink_info::contents, which has 4096 bytes and is on the stack of path_conv::check(). The description comes from the file and may have up to 65535 bytes. So whoever can write a read-only .lnk file, e.g. in an archive or a shared directory, can overwrite the stack, return addresses included, of any program that calls stat() or readdir() there.
- Example: A read-only evil.lnk with a Cygwin shortcut header and a description of 4200 bytes, ":\AAAA...", then lstat ("evil"). Actual: SIGSEGV, or a hang with 30000 bytes; readdir() fails with EFAULT at this file, so that ls can't list the directory. Expected: an ordinary file.
- Fix: Return 0 if the description is longer than SYMLINK_MAX or reaches beyond the end of the file. Also check the lengths of the ID list and of the relative path against the size of the file, before using them.
- Run: `./run path/lnk_overflow.c`
- Printed:

		BUG: lstat() of a crafted .lnk file kills the process with signal 11, expected: an ordinary file

## Reparse point with a target of 16372 characters overflows a heap buffer in check_reparse_point_target()

- Line 2725, high, ran on Windows.
- Problem: The function converts the target of a WSL symlink to UTF-16 behind the original, in the same buffer. It computes the free space as if the buffer had NT_MAX_PATH wide characters, but the callers pass one of NT_MAX_PATH bytes. A target of more than about 10900 ASCII characters writes up to 16 KB behind the buffer.
- Example: FSCTL_SET_REPARSE_POINT with IO_REPARSE_TAG_LX_SYMLINK and a target of 16372 times 'A' (any user can do that), then lstat() in any Cygwin program. Actual: the heap is corrupt, and Windows ends the process at the next check. Expected: ENAMETOOLONG, or a cut target.
- Fix: Compute utf16_bufsize from NT_MAX_PATH / sizeof (WCHAR). Or let both callers, check_reparse_point() and readdir_check_reparse_point() in fhandler/disk_file.cc, pass a buffer from w_get().
- Run: `./run path/lx_overflow.c`
- Printed:

		BUG: lstat() of a WSL symlink with a target of 16372 characters corrupts the heap: Windows ends the process (STATUS_HEAP_CORRUPTION), expected no overflow

## stat() of /proc/self/cwd overflows the stack if the directory's path exceeds 4095 characters

- Line 3683, medium, ran on Windows.
- Problem: symlink_info::contents has SYMLINK_MAX + 1 = 4096 bytes, but set() and posixify() copy longer strings into it without a check: the target of a virtual symlink, the final path of a file below a junction or native symlink, and the target of a native symlink. The overflow destroys the stack frame of path_conv::check().
- Example: chdir() step by step into 18 nested directories with names of 250 characters, then stat ("/proc/self/cwd"). Actual: the process hangs, and even SIGKILL doesn't end it. Expected: 0, as on Linux. With 16 levels (4026 characters) it works. The same hang comes from stat() of a path of 4533 characters through a junction (junc.c), and a native symlink with a target of 1400 CJK characters gives EFAULT (longlink.c, with ADMIN=1).
- Fix: Make contents as large as the paths that it can get (NT_MAX_PATH, from tmp_pathbuf). Or check the length in set(), in posixify() and for cvtbuf, and set ENAMETOOLONG.
- Run: `./run path/deep_cwd.c`
- Printed:

		BUG: stat ("/proc/self/cwd") hangs, expected 0 or ENAMETOOLONG

## cygwin_conv_path_list (CCP_POSIX_TO_WIN_W) ignores the buffer size and overflows the buffer

- Line 4295, medium, ran on Windows.
- Problem: For the conversion to wide characters, the function replaces the caller's size by 65536, and later uses that as the limit for the caller's buffer, too. Even the documented way, which is to ask for the size first, overflows: conv_path_list_buf_size() doesn't know that a path in the list can be a symlink to a much longer path.
- Example: /test/longlink is a symlink to a directory with a path of about 1000 characters. cygwin_conv_path_list (CCP_POSIX_TO_WIN_W, "/test/longlink:/bin", NULL, 0) returns 308, and the second call, with a buffer of 308 bytes, returns 0. Actual: 2072 bytes written. Expected: -1 and ENOSPC.
- Fix: Keep the caller's size in a variable of its own, compare it with the length of the result, and return ENOSPC if it is too small. For size 0, convert the list and return the real length instead of an estimate.
- Run: `./run path/conv_list_overflow.c`
- Printed:

		BUG: cygwin_conv_path_list (CCP_POSIX_TO_WIN_W, ..., 308) wrote 2072 bytes, expected at most 308 and ENOSPC

## stat() reports an inaccessible file as a directory, with uninitialized times and sizes

- Line 3360, medium, ran on Windows.
- Problem: If neither a file's attributes nor its directory can be read, symlink_info::check() is meant to set an error, except for the root of a drive, which must be a directory. Commit 85bfa90696d6 swapped the two cases. So the file counts as an existing directory, and fstat() returns the contents of a structure that nobody has filled in.
- Example: stat ("/cygdrive/c/Windows/System32/config/SAM") without administrator's rights. Actual: 0, mode 040750, random inode, times in the year 1601 or invalid. Expected: -1 and EACCES.
- Fix: Swap the two branches of "if (basename.Length)", as the comment above it says: set the error if there is a basename, and FILE_ATTRIBUTE_DIRECTORY otherwise.
- Run: `./run path/inaccessible.c`
- Printed:

		BUG: stat() says that the file is a directory, and returns uninitialized times and sizes, expected EACCES

## One bad element in $PATH cuts off the rest of %PATH% for Windows programs

- Line 1706, medium, ran on Windows.
- Problem: conv_path_list() stops at the first element that cygwin_conv_path() can't convert, and returns its -1 as an errno value. So Windows programs get a %PATH% without the elements behind it, and cygpath -p fails with "Unknown error -1". Elements that fail are, for example, /nodir/../foo, /some/file/x, /proc/nonexist, or any with a name of more than 255 bytes.
- Example: PATH="/usr/bin:/nodir/../foo:/cygdrive/c/Windows" cmd /c "echo %PATH%". Actual: C:\b\path\bin; only. Expected: C:\b\path\bin;C:\Windows, with or without something for the bad element.
- Fix: Skip an element that can't be converted, or copy it unchanged, and go on. If the function has to fail, return get_errno() instead of -1.
- Run: `./run path/path_trunc.sh`
- Printed:

		BUG: Windows programs get 'C:\b\path\bin;' as %PATH%, without C:\Windows, expected all elements that can be converted

## A symlink named bar.lnk is also found as 'bar', so rm bar deletes it

- Line 3450, medium, ran on Windows.
- Problem: When symlink_info::check() looks for 'bar' and finds 'bar.lnk', it is meant to ignore it unless it is a Cygwin shortcut. But reparse points are handled before that test. So a WSL symlink (the default type) or native symlink named bar.lnk is accepted as 'bar'.
- Example: ln -s file bar.lnk; echo new > bar; rm -f bar. Actual: mkdir bar says "File exists", the redirection overwrites 'file', and rm deletes bar.lnk. Expected: 'bar' doesn't exist, and nothing happens to the other files.
- Fix: Before the check for reparse points, treat the file as not found if suffix.lnk_match () and ext_tacked_on () are true and it is a reparse point, as the later branch does for other files.
- Run: `./run path/lnkname.sh`
- Printed:

		BUG: bar.lnk is a symlink, but 'bar', which doesn't exist, is found, too: mkdir, > and rm use bar.lnk or its target, expected ENOENT

## mkfifo foo and mknod foo overwrite an existing file foo.lnk

- Line 2105, medium, ran on Windows.
- Problem: For devices and FIFOs, symlink_worker() appends .lnk to the name, and accepts it if that file exists, because chmod() of an existing device file also comes this way. It doesn't distinguish the two cases. So mkfifo() replaces any file or Windows shortcut that happens to have this name.
- Example: echo "important data" > foo.lnk; mkfifo foo. Actual: success, and the old content of foo.lnk is lost. Expected: foo.lnk stays as it is, and mkfifo fails with EEXIST.
- Fix: Only allow an existing file if win32_newpath existed already before .lnk was appended. Otherwise fail with EEXIST.
- Run: `./run path/mkfifo_lnk.sh`
- Printed:

		BUG: 'mkfifo foo' has overwritten the file foo.lnk, expected the old content, 'important data'

## chdir() hangs forever after getcwd() failed because of an invalid pointer

- Line 5002, medium, ran on Windows.
- Problem: cwdstuff::get() copies to the caller's buffer while it holds cwd_lock. If the pointer is invalid, the fault jumps to the `__except` in getcwd(), which returns EFAULT, but nobody releases the lock. The next chdir() in any thread waits for it forever.
- Example: getcwd ((char `*)` 8, 1000) correctly fails with EFAULT, then chdir ("/"). Actual: it never returns. Expected: 0.
- Fix: Copy the path into a buffer of tmp_pathbuf while holding the lock, and only copy it to the caller's buffer after release_read ().
- Run: `./run path/getcwd_efault.c`
- Printed:

		BUG: chdir() hangs after getcwd() with an invalid pointer failed, expected 0

## Symlinks below /proc/self/fd/N aren't found, depending on the length of the names

- Line 855, medium, ran on Windows.
- Problem: If descriptor N is a directory, path_conv::check() replaces /proc/self/fd/N/REST in path_copy by the real path, but leaves tail and path_end at the end of the old one. With a longer new path, the search for symlinks starts in the middle of it. So it misses symlinks, or resolves relative ones against the wrong directory.
- Example: fd = open ("/tmp/a_directory_with_a_rather_long_name", O_RDONLY), with a relative symlink flink -> real/file in it, then open ("/proc/self/fd/3/flink", O_RDONLY). Actual: ENOENT, and .../link/file gives EACCES. Expected: both work, as they do in a directory with a short name.
- Fix: After the copy, set tail = path_end = strchr (path_copy, '\0') before going to retry_fs_via_processfd.
- Run: `./run path/procfd_link.c`
- Printed:

		BUG: symlinks below /proc/self/fd/N aren't found, expected: all open() calls work

## symlink() to nodir/../foo fails with EFAULT with winsymlinks:lnk, native or nativestrict

- Line 1852, medium, ran on Windows.
- Problem: symlink_native() and the code for shortcuts convert the target with path_conv, but don't check whether that failed. Some errors, such as a missing directory before ".." or a symlink loop, leave it without a path. Then the code uses a NULL pointer (here, and in strlen() in line 2217), and symlink() returns EFAULT.
- Example: CYGWIN=winsymlinks:native ln -s nodir/../foo x, or ln -s loop/x y, where loop points to itself. Actual: "Bad address". Expected: a dangling symlink, as without this setting, or ENOENT with nativestrict.
- Fix: In symlink_native(), do the check whether the target exists right after resolve_symlink_target(). For shortcuts, leave out the ID list and use oldpath as the relative path if win32_oldpath.get_win32 () is NULL.
- Run: `./run path/symlink_efault.sh`
- Printed:

		BUG: with winsymlinks:native, symlink("nodir/../foo") = -1, EFAULT, expected a dangling symlink (or ENOENT with nativestrict)

## With the cygdrive prefix /, a symlink to /mnt can't be read or deleted (EIO)

- Line 2696, medium, ran on Windows.
- Problem: When reading a WSL symlink, /mnt gets replaced by the cygdrive prefix without its last slash. If the prefix is just "/", a common setting, nothing is left. Converting the empty string fails, and the function returns EIO. symlink_wsl() has an exception for this prefix, but the code for reading doesn't.
- Example: /etc/fstab with "none / cygdrive binary,posix=0,user 0 0" (or mount -c /), then ln -s /mnt x; readlink x; rm x. Actual: stat and rm fail with "Input/output error", and readlink prints nothing. Expected: /mnt, and rm works.
- Fix: Don't replace /mnt and /mnt/ if mount_table->cygdrive_len is 1, like symlink_wsl().
- Run: `./run path/mnt_eio.sh`
- Printed:

		BUG: with the cygdrive prefix /, a symlink to /mnt gives EIO, and rm fails, expected '/mnt'

## Native symlink to a symlink to a directory lacks the directory flag, so Windows can't follow it

- Line 1940, medium, ran on Windows.
- Problem: symlink_native() asks path_conv whether the target is a directory, but without following symlinks, and path_conv never reports a symlink as a directory. So it creates a file symlink. Windows programs fail with "The directory name is invalid" when they use it, though native symlinks are meant for them.
- Example: CYGWIN=winsymlinks:nativestrict, ln -s real l1; ln -s l1 l2, where real is a directory, then cmd /c "type l2\file". Actual: an error, and dir shows l2 as `<SYMLINK>`, not `<SYMLINKD>`. Expected: the contents of the file, as with l1.
- Fix: If win32_oldpath is a symlink, check its path once more with PC_SYM_FOLLOW, and set SYMBOLIC_LINK_FLAG_DIRECTORY if that is a directory.
- Run: `ADMIN=1 ./run path/linklink.sh`
- Printed:

		BUG: Windows programs can't follow l2 -> l1 -> real: 'The directory name is invalid.', expected 'hi'

## Target of a native symlink like \Windows depends on the drive of the working directory

- Line 2869, medium, ran on Windows.
- Problem: posixify() puts the drive of the current working directory before a target that begins with a single backslash. Windows uses the drive that the symlink is on. So the same symlink points to different places, depending on where the program runs.
- Example: mklink /D C:\b\path\test\rootrel \Windows, then cd /cygdrive/f; readlink /test/rootrel. Actual: /cygdrive/f/Windows. Expected: /cygdrive/c/Windows, as from drive C:, and as Windows programs on F: resolve it.
- Fix: Give posixify() the native path of the symlink, and take the drive or `\\server\share` from that instead of cwd.get_drive ().
- Run: `ADMIN=1 ./run path/rootrel.sh`
- Printed:

		BUG: the target of the symlink \Windows on C: depends on the cwd: /cygdrive/c/Windows or /cygdrive/f/Windows, expected always /cygdrive/c/Windows

## On a subst drive, files behind a symlink to a similarly named directory aren't found

- Line 3103, medium, ran on Windows.
- Problem: revert_virtual_drive() checks whether the real path begins with the directory of the virtual drive, but not whether a backslash or the end follows. So with Q: for C:\proj, it takes C:\project2\sub for a path on Q:, and makes "Q:ect2\sub" of it. By reading the code, the branch for network drives (wcsncasecmp) has the same fault.
- Example: subst Q: C:\b\path\test\proj, and a symlink proj\l1 -> C:\b\path\test\project2, then cat /cygdrive/q/l1/sub/file. Actual: "No such file or directory". Expected: the file, which type Q:\l1\sub\file shows, too. It works with a target named "other".
- Fix: In both branches, return false unless the character behind the prefix in fpath is a backslash or the terminating NUL.
- Run: `ADMIN=1 ./run path/subst.sh`
- Printed:

		BUG: on the drive Q: for ...\proj, a file behind a symlink to ...\project2 isn't found: 'cat: /cygdrive/q/l1/sub/file: No such file or directory', expected 'right' as with ...\other: 'right'

## realpath() of an unsupported `\\?\` path returns the path of an unrelated file

- Line 4149, medium, ran on Windows.
- Problem: realpath() converts paths that begin with a backslash or a drive letter with conv_to_posix_path(), but ignores its error. Then the buffer still contains whatever an earlier call left there, and realpath() resolves that. `\\?\Volume{...}\` and `\\?\GLOBALROOT\` are valid Windows paths that the conversion refuses with EINVAL.
- Example: access ("/etc/fstab", F_OK); realpath (`"\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}\\x"`, buf). Actual: "/etc/fstab". Expected: NULL and EINVAL or ENOENT.
- Fix: Check the return value of conv_to_posix_path(), and if it isn't 0, set errno to it and return NULL.
- Run: `./run path/small.c 11`
- Printed:

		BUG: realpath ("\\\\?\\Volume{...}\\x") = /etc/fstab, expected NULL and an error

## realpath() writes more than PATH_MAX bytes into the caller's buffer

- Line 4170, medium, ran on Windows.
- Problem: Cygwin allows paths of up to 32767 characters, but realpath() copies the result with strcpy() into the caller's buffer, which only has to have PATH_MAX = 4096 bytes. In a deep directory this overflows the buffer. glibc fails with ENAMETOOLONG.
- Example: chdir() step by step into a directory with a path of 4528 characters, then char buf[PATH_MAX]; realpath (".", buf). Actual: 4529 bytes written. Expected: NULL and ENAMETOOLONG.
- Fix: If resolved isn't NULL and the path has PATH_MAX or more characters, fail with ENAMETOOLONG.
- Run: `./run path/deep_cwd.c`
- Printed:

		BUG: realpath () wrote 4529 bytes into a buffer of PATH_MAX = 4096 bytes, expected ENAMETOOLONG

## getcwd (NULL, size) allocates only the length of the path, not size bytes

- Line 5001, medium, ran on Windows.
- Problem: On Linux, getcwd (NULL, size) returns a buffer of size bytes if size isn't 0, and the manual page documents that. Cygwin allocates only as much as the path needs. Programs that append something to the result, as they may on Linux, write beyond the block.
- Example: p = getcwd (NULL, 4096); strcat (p, "/file"). Actual: the block has 24 usable bytes. Expected: at least 4096.
- Fix: In cwdstuff::get(), allocate ulen bytes if the caller gave a size, and strlen + 1 only if it was 0.
- Run: `./run path/small.c 1`
- Printed:

		BUG: getcwd (NULL, 4096) allocated 24 bytes, expected at least 4096

## fchdir() goes to the wrong directory if the opened one was renamed

- Line 3893, medium, ran on Windows.
- Problem: fchdir() calls chdir() with the name that the directory had when it was opened. After a rename() it fails with ENOENT. If another directory has got the old name in the meantime, fchdir() silently goes there.
- Example: fd = open ("dir", O_RDONLY | O_DIRECTORY); rename ("dir", "moved"); mkdir ("dir", 0755); fchdir (fd). Actual: the working directory is .../dir, the new one. Expected: .../moved, as on Linux.
- Fix: Get the present path from the descriptor's handle with GetFinalPathNameByHandleW (), and if it isn't the one that the name leads to, go to that.
- Run: `./run path/fchdir_rename.c`
- Printed:

		BUG: fchdir() goes to another directory than the opened one, expected .../moved

## //server/share/link/.. gives // instead of / if link points to a directory like /tmp

- Line 372, medium, ran on Windows.
- Problem: For paths that begin with //, normalize_posix_path() protects the first slash from ".." by moving dst_start to the second one. When a symlink before the ".." gets replaced by its target, such as /tmp, dst_start stays there. So what should become / becomes //, and the next name is taken for a server.
- Example: With link -> /tmp on a network share: realpath ("//localhost/C$/b/path/test/s/link/../tmp"). Actual: NULL and ENOENT, because it looks for //tmp. Expected: /tmp. The same happens to relative paths if the working directory is on a share.
- Fix: After the stpcpy() of head.get_posix (), set dst_start anew: to dst + 1 if dst begins with two slashes, otherwise to dst.
- Run: `./run path/small.c 10`
- Printed:

		BUG: realpath ("//localhost/C$/b/path/test/s/link/../tmp") = NULL, No such file or directory, expected /tmp

## mkfifo() and mknod() ignore the umask, so everybody may use the FIFO

- Line 2332, medium, ran on Windows. The list has it at winsup/cygwin/syscalls.cc:3493, because [that file](../syscalls/bugs.md) has the same bug.
- Problem: mknod() in syscalls.cc passes the mode unchanged to symlink_worker(), which stores it in the .lnk file, and creates that file with the permissions of a symlink, for which the umask isn't used. So a FIFO created with umask 077 has mode 0666, and its file is readable for Everyone. The fix belongs into syscalls.cc.
- Example: umask (077); mkfifo ("f1", 0666); stat ("f1", &s). Actual: mode 0666. Expected: 0600.
- Fix: In mknod() in syscalls.cc, call mknod_worker() with mode & ~cygheap->umask. Also let symlink_worker() use these permission bits for the file if isdevice is set.
- Run: `./run path/mkfifo_mode.c`
- Printed:

		BUG: mkfifo() makes a FIFO that everybody can read and write, expected mode 0600 both times

## Quotes in the Windows PATH: a lone quote becomes the current directory, others cut paths

- Line 1682, medium, ran on Windows.
- Problem: If an element of %PATH% begins with a quote, conv_path_list() removes its last character without checking that it is a quote, too. An element that is only a quote makes the length underflow, and an empty element results, which means the working directory. A quoted path with a semicolon, which Windows allows, is split at the semicolon.
- Example: Start a Cygwin program from Windows with PATH=C:\Windows;";C:\b. Actual: PATH=/cygdrive/c/Windows::/cygdrive/c/b. Expected: no empty element. "C:\Program Files without the closing quote gives /cygdrive/c/Program File, and "C:\a;b" gives /cygdrive/c and b".
- Fix: Only remove the last character if the element has at least 2 and the last one is a quote, and treat a lone quote as an empty element. With ENV_CVT, don't split at semicolons between quotes.
- Run: `./run path/env_quote.c`
- Printed:

		BUG: PATH=C:\Windows;";C:\b gives /cygdrive/c/Windows::/cygdrive/c/b:/usr/bin, which shouldn't contain ::

## 16 nested symlinks with ".." in their targets end the process with api_fatal()

- Line 355, low, ran on Windows.
- Problem: Each ".." behind a symlink makes normalize_posix_path() call path_conv again. To avoid running out of path buffers, it checks that more than 4 are left. But path_conv can need 6: three of its own, two in check_sysfile() and one in conv_to_posix_path(). Then c_get() ends the process.
- Example: l1 -> l2/../dir, l2 -> l3/../dir, and so on, and l16 is a symlink of the type "sys" to C:/Windows. Then stat ("l1"). Actual: "Internal error: TP_NUM_C_BUFS too small: 50", and the process ends. Expected: a result or ELOOP.
- Fix: Call tp.check_usage (6, 4) instead of (4, 3).
- Run: `./run path/nested.c sys`
- Printed:

		BUG: with 16 symlinks, stat() ends the process with status 0x1

## cygwin_conv_path_list() writes one byte behind the buffer and returns a length as errno

- Line 1718, low, ran on Windows.
- Problem: If an element fills the buffer exactly, conv_path_list() calls cygwin_conv_path() for the next one with size 0. That returns the needed size, which conv_path_list() takes for an error number. Then it writes the final NUL byte behind the end of the buffer.
- Example: cygwin_conv_path_list (CCP_POSIX_TO_WIN_A, "/tmp:/etc", buf, 14), where "C:\b\path\tmp" takes 14 bytes. Actual: buf[14] is changed, and errno is 14 because C:\b\path\etc needs 14 bytes. Expected: buf[14] is untouched, and errno is ENOSPC.
- Fix: Before each conversion, leave the loop with ENOSPC if no space is left, and write the NUL byte over the last delimiter in that case.
- Run: `./run path/conv_list_overflow.c`
- Printed:

		BUG: cygwin_conv_path_list (CCP_POSIX_TO_WIN_A, "/tmp:/etc", buf, 14) changed buf[14]

## cygwin_conv_path (CCP_WIN_A_TO_POSIX) fails with errno 0

- Line 4055, low, ran on Windows.
- Problem: If conv_to_posix_path() fails, this case sets errno to p.error, which nobody has set, so it is 0, instead of to the local variable error. CCP_WIN_W_TO_POSIX does it right.
- Example: cygwin_conv_path (CCP_WIN_A_TO_POSIX, `"\\\\?\\Volume{...}\\x"`, buf, size). Actual: -1 with errno 0. Expected: -1 with EINVAL.
- Fix: Write set_errno (error) instead of set_errno (p.error).
- Run: `./run path/small.c 12`
- Printed:

		BUG: cygwin_conv_path (CCP_WIN_A_TO_POSIX, "\\\\?\\Volume{...}\\x") = -1, errno 0, expected EINVAL

## cygpath -w x:y prints X:y, a path on drive X:, for the file x:y

- Line 440, low, ran on Windows.
- Problem: mkrelpath() makes a path relative to the working directory. If the rest begins with a letter and a colon, get_nt_native_path() takes it for a path with a drive. It makes the letter uppercase and doesn't replace the colon by the character that stands for it in Windows file names.
- Example: touch x:y, then cygwin_conv_path (CCP_POSIX_TO_WIN_W | CCP_RELATIVE, "x:y", buf, size). Actual: X:y, which doesn't exist. Expected: the name of the existing file, as without CCP_RELATIVE.
- Fix: Let mkrelpath() leave the path absolute if what remains begins with a letter and a colon.
- Run: `./run path/small.c 13`
- Printed:

		BUG: cygwin_conv_path (CCP_POSIX_TO_WIN_W | CCP_RELATIVE, "x:y") = X:y, which doesn't exist, but without CCP_RELATIVE exists

## In a UNC working directory, \dir is looked up on a wrong share or server

- Line 1537, low, ran on Windows.
- Problem: normalize_win32_path() assumes that the drive of a network path is just `"\\"`, and removes its last character. But get_drive () returns `\\server\share`, so `\\localhost\c$` becomes `\\localhost\c`. In a program that was started in such a directory, get_drive () does return `"\\"`, because cwdstuff::set() tests the wrong character (eoBuffer[0], line 4837). Then \b\path becomes `\\b\path`, on the server b.
- Example: With the working directory `\\localhost\c$\b`: access (`"\\b\\path"`, F_OK). Actual: -1 and ENOENT. Expected: 0, because Windows resolves it to `\\localhost\c$\b\path`, which exists.
- Fix: In cwdstuff::set(), test win32.Buffer[0] == `L'\\'` instead of eoBuffer[0]. In normalize_win32_path(), drop the --tail.
- Run: `./run path/unc_init.c`
- Printed:

		BUG: in //localhost/c$/b, Cygwin doesn't find \b\path, expected the same file as Windows

## A symlink loop before ".." gives ENOTDIR instead of ELOOP

- Line 361, low, ran on Windows.
- Problem: normalize_posix_path() resolves what is before "..", but ignores the error of this path_conv. It only looks whether the result exists and is a directory. So a symlink loop, or too many nested symlinks, is reported as ENOTDIR.
- Example: ln -s loop loop; realpath ("loop/../file", buf). Actual: ENOTDIR. Expected: ELOOP, as on Linux.
- Fix: Return head.error if it isn't 0, before the checks of exists () and isdir ().
- Run: `./run path/small.c 2`
- Printed:

		BUG: realpath ("loop/../file") = NULL, Not a directory, expected ELOOP

## symlink() fails with EFAULT if a short target string ends right before unmapped memory

- Line 1997, low, ran on Windows.
- Problem: symlink_wsl() calls path_prefix_p (cygdrive, oldpath, cygdrive_len), which looks at oldpath[9] first, even if the string is shorter. If the memory behind it isn't mapped, symlink() fails.
- Example: The string "abc" in the last 4 bytes before an inaccessible page, then symlink (p, "short"). Actual: -1 and EFAULT. Expected: 0.
- Fix: In path_prefix_p(), compare the first len1 characters before looking at path2[len1].
- Run: `./run path/small.c 3`
- Printed:

		BUG: symlink ("abc" at the end of the mapped memory, ...) = -1, Bad address, expected 0

## Old-style symlink file without a final NUL byte gets a target with random characters

- Line 2528, low, ran on Windows.
- Problem: check_sysfile() reads the target of a symlink in the old format, `"!<symlink>TARGET"`, into a buffer that still contains other data, and doesn't terminate it. If the file doesn't end with a NUL byte, as when another tool or a script wrote it, old bytes of the buffer become part of the target.
- Example: A file with the 13 bytes `"!<symlink>foo"` and the system attribute, then readlink() after other calls with paths. Actual: "foor/bin". Expected: "foo".
- Fix: Read at most NT_MAX_PATH - sizeof (WCHAR) bytes, and always write a terminating L'\0' behind them, not only for Interix symlinks.
- Run: `./run path/sysfile.c`
- Printed:

		BUG: the target of an old symlink file without a NUL byte at the end gets old bytes of a buffer appended, expected 'foo'

## DOS paths `C:\d\x:y\..\z` and C:.\d are normalized wrongly

- Line 1584, low, ran on Windows.
- Problem: When going back for "..", normalize_win32_path() stops at a character that follows a colon, to protect the drive letter, which dst protects already. So with a directory named x:y, it joins two names. It also doesn't remove `".\" right behind "`C:", and Windows doesn't accept the resulting `C:\.\d`.
- Example: cygwin_conv_path (CCP_WIN_A_TO_POSIX, `"C:\\d\\x:y\\..\\z"`, ...). Actual: /cygdrive/c/d/x:yz. Expected: /cygdrive/c/d/z. open (`"C:.\\Windows"`, O_RDONLY) fails, while `"C:..\\Windows"` works.
- Fix: Drop the condition tail[-2] != ':'. In the branch for "./", test tail[-1] == `'\\'`, as the one for ".." does, instead of src[-1].
- Run: `./run path/small.c 14`
- Printed:

		BUG: C:\d\x:y\..\z = /cygdrive/c/d/x:yz, expected /cygdrive/c/d/z; C:.\d = /cygdrive/c/./d, expected /cygdrive/c/d

## cygwin_conv_path_list (..., NULL, 0) leaks memory, and reads behind an empty string

- Line 4303, low, ran on Windows.
- Problem: With CCP_WIN_W_TO_POSIX and size 0, the function returns without freeing the converted copy of the list. And conv_path_list_buf_size() skips the first character without checking it. So for an empty list it searches the memory behind the string for more elements.
- Example: 1000 calls of cygwin_conv_path_list (CCP_WIN_W_TO_POSIX, `L"C:\\Windows;C:\\b"`, NULL, 0). Actual: 32000 bytes are lost. Expected: 0. For the list "", the size is 276 or 122, depending on what is behind the string (conv_list_overflow.c shows that).
- Fix: Free winp before returning the size. In conv_path_list_buf_size(), only advance p if `*p` isn't NUL.
- Run: `./run path/small.c 15`
- Printed:

		BUG: 1000 calls of cygwin_conv_path_list (CCP_WIN_W_TO_POSIX, ..., NULL, 0) leaked 32000 bytes, expected 0

## basename ("///") returns // instead of /

- Line 5020, low, ran on Windows.
- Problem: basename() keeps two leading slashes if the path has two or more. POSIX only allows "//" as the result for a path of exactly two slashes, and wants "/" for other paths that consist of slashes only. dirname() in this file does it right.
- Example: char s[] = "///"; basename (s), with `<libgen.h>`. Actual: "//". Expected: "/".
- Fix: Use strspn (path, `"/\\")` == 2 instead of > 1, as in dirname().
- Run: `./run path/small.c 4`
- Printed:

		BUG: basename ("///") = "//", expected "/"

## readlink() with a buffer size of 0 returns 0 instead of failing with EINVAL

- Line 3730, low, ran on Windows.
- Problem: Linux documents EINVAL for a buffer size that isn't positive. Cygwin returns 0, as if the target was empty. The existing check, buflen < 0, can never be true, because buflen is unsigned.
- Example: readlink ("link", buf, 0). Actual: 0. Expected: -1 and EINVAL.
- Fix: Replace the check buflen < 0 by one that fails with EINVAL if buflen is 0.
- Run: `./run path/small.c 5`
- Printed:

		BUG: readlink ("loop", buf, 0) = 0, expected -1 and EINVAL

## What else was checked

I read all of path.cc with its headers and most helpers, and ran every reported bug on Windows with the unchanged DLL; upstream's path.cc only differs by one line that the fork removed. Wrong suspicions: appending .exe.lnk to a path doesn't overflow, a DOS path of 32769 characters writes 2 bytes too far but corrupts nothing visible, symlink_native() reads past equal names without harm, and the change of /mnt/c to /cygdrive/c in symlinks is on purpose. I couldn't settle whether check_nfs_symlink() may take a length in bytes as a number of wide characters, because the VM has no NFS server, nor whether a fork() during another thread's chdir() can copy a half-changed working directory. For the UNC bug (unc_init.c), the exact command is: ./run path/unc_init.c
