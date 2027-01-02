# Bugs found in winsup/cygwin/path.cc

[README.md](../README.md) explains this.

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

## symlink() fails with EFAULT if a short target string ends right before unmapped memory

- Line 1997, low, ran on Windows.
- Problem: symlink_wsl() calls path_prefix_p (cygdrive, oldpath, cygdrive_len), which looks at oldpath[9] first, even if the string is shorter. If the memory behind it isn't mapped, symlink() fails.
- Example: The string "abc" in the last 4 bytes before an inaccessible page, then symlink (p, "short"). Actual: -1 and EFAULT. Expected: 0.
- Fix: In path_prefix_p(), compare the first len1 characters before looking at path2[len1].
- Run: `./run path/small.c 3`
- Printed:

		BUG: symlink ("abc" at the end of the mapped memory, ...) = -1, Bad address, expected 0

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
