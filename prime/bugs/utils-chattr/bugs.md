# Bugs found in winsup/utils/chattr.c

[README.md](../README.md) explains this.

## chattr -R leaks a descriptor per directory, so it fails after about 3195 directories

- Line 211, medium, ran on Windows.
- Problem: chattr_dir() calls opendir(), but never closedir(). Cygwin gives each DIR a descriptor, and a process can have at most 3200 of them. So after about 3195 directories, every further open() fails with EMFILE, and the files in the remaining directories stay unchanged.
- Example: chattr -R +h d, where d has 3301 subdirectories with one file each. Actual: 3195 files are changed, then 106 errors "Too many open files while trying to open d/..." follow, and the status is 0. Expected: all 3301 files are changed.
- Fix: Call closedir (dir) before free (subpath) at the end of chattr_dir().
- Also in: utils/lsattr.c
- Run: `T=150 ./run utils-chattr/leak.sh`
- Printed:

		BUG: chattr -R +h changed 3195 files in 3195 directories, and ended with status 0 (expected: 3301 and 0)

## chattr can't change any attribute of offline files, such as online-only OneDrive files

- Line 149, medium, ran on Windows.
- Problem: chattr() reads all flags with FS_IOC_GETFLAGS, changes some, and passes the result to FS_IOC_SETFLAGS. That ioctl, in winsup/cygwin/fhandler/disk_file.cc, fails with EINVAL if FS_OFFLINE_FL or FS_REPARSE_FL is set, although these flags were set before and nobody wants to change them. Online-only OneDrive files have both attributes, so even +p (Pinned), which is meant for such files, fails on them.
- Example: attrib +O f; chattr +h f. Actual: "chattr: Invalid argument while trying to set flags on f", status 1, and f isn't hidden. The same happens with -a and +p. Expected: the attribute is changed, and Offline stays. Only Offline was tested, not Reparse or a real OneDrive file.
- Fix: In fhandler_disk_file::ioctl() in disk_file.cc, refuse only flags outside FS_FL_USER_VISIBLE, and then mask with FS_FL_USER_MODIFIABLE, as ext4 does for the same reason; fs_ioc_setflags() already keeps the other attributes. Or mask newflags with FS_FL_USER_MODIFIABLE in chattr().
- Run: `./run utils-chattr/offline.sh`
- Printed:

		BUG: chattr +h on ---a----o----- f: status 1, chattr: Invalid argument while trying to set flags on f (expected: 0), now ---a----o----- f

## chattr -R ends with status 0 although it couldn't change some files

- Line 205, medium, ran on Windows.
- Problem: chattr_dir() ignores the results of chattr(), of its own recursive call, and of a failed lstat(), and returns 0 whenever opendir() worked. So chattr -R only reports a failure in its exit status if it concerns an argument itself, and a script can't tell that files below it weren't changed.
- Example: mkdir d; touch d/f; chmod 000 d/f; chattr -R +h d; echo $?. Actual: it prints "Permission denied while trying to open d/f", and then 0. Expected: 1, as with chattr +h d/f. Linux's chattr -R also ends with 1 in this case.
- Fix: Add a variable ret = 0 to chattr_dir(), set it to 1 if lstat(), chattr() or the recursive chattr_dir() fails, and return it.
- Also in: utils/lsattr.c
- Run: `./run utils-chattr/status.sh`
- Printed:

		BUG: chattr -R +h d couldn't open d/f, and ended with status 0 (expected: 1, as chattr +h d/f: 1)

## chattr -f (--force) doesn't suppress error messages

- Line 294, medium, ran on Windows.
- Problem: The option sets the variable fopt, but nothing ever reads it. The help and the manual say "suppress error messages", and Linux's -f does that.
- Example: chattr -f +h /nonexistent. Actual: it prints "chattr: No such file or directory while trying to stat /nonexistent". Expected: no message, only status 1, as on Linux.
- Fix: Print the messages about files in chattr(), chattr_dir() and main() only if fopt is 0.
- Run: `./run utils-chattr/force.sh`
- Printed:

		BUG: chattr -f printed "chattr: No such file or directory while trying to stat /nonexistent" (expected: nothing)

## chattr +rc, =rc and +re make the file read-only, then fail to compress or encrypt it

- Line 161, low, ran on Windows. The list has it at winsup/cygwin/fhandler/disk_file.cc:2767, because [that file](../fhandler-disk_file/bugs.md) has the same bug.
- Problem: chattr passes all flags in one FS_IOC_SETFLAGS. fs_ioc_setflags() in winsup/cygwin/fhandler/disk_file.cc sets the DOS attributes first, including Readonly, and then needs write access to the file to compress or encrypt it, which Windows now refuses. So the command fails with EACCES and is only half done.
- Example: echo hi > f; chattr +rc f. Actual: "Permission denied while trying to set flags on f", status 1, and lsattr shows r--a----------. Expected: status 0 and r--a---c------, which chattr +c f; chattr +r f gives.
- Fix: In fs_ioc_setflags() in disk_file.cc, if Readonly gets newly set, leave it out of the first NtSetInformationFile(), and set it at the end, after compressing and encrypting. Clearing it must stay first.
- Run: `./run utils-chattr/readonly.sh`
- Printed:

		BUG: chattr +rc f: status 1, chattr: Permission denied while trying to set flags on f (expected: 0), now r--a---------- f

## chattr takes an empty file name for a mode, and ignores the files after it

- Line 318, low, ran on Windows.
- Problem: strchr ("+-=", argv[optind][0]) also finds the terminating NUL if the argument is an empty string, so it doesn't return NULL. Then get_flags() refuses the "mode", and chattr prints its usage and ends before it has changed any file. The condition before that also reads one byte beyond the empty string.
- Example: chattr +h "" f, e.g. from an unset variable in a script. Actual: the usage message, and f isn't changed. Expected, as on Linux: "No such file or directory while trying to stat ", f is changed, and the status is 1.
- Fix: Also leave the loop if the argument is empty: if (!opt || `!*opt)` break;.
- Run: `./run utils-chattr/empty.sh`
- Printed:

		BUG: chattr +h "" f printed "Usage: chattr [-RVfHv] [+-=mode]... [file]...

## What else was checked

I read all of chattr.c and the ioctls behind it in disk_file.cc, ran every flag with + and - on a file and a directory, tried most of them on FAT32 too, and compared the exit status, -f and empty-name cases with Linux's chattr. These turned out to be fine: the flag table and its string of letters match, parsing of arguments such as -h, -hs and -- works, the buffer for subpaths is large enough, errno survives the close() before the message, and recursion skips symlinks and FIFOs. +C on a file, and +S and +e on a directory, do nothing and report success; I left that out because -R probably needs it. I didn't test a real OneDrive file: that it has the attributes Offline and Reparse is general knowledge, and only Offline was shown to cause the failure.
