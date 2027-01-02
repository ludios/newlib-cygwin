# Bugs found in winsup/utils/lsattr.c

[README.md](../README.md) explains this.

## lsattr -R leaks a descriptor per directory and fails after about 3200 directories

- Line 164, medium, ran on Windows. The list has it at winsup/utils/chattr.c:211, because [that file](../utils-chattr/bugs.md) has the same bug.
- Problem: lsattr_dir() calls opendir(), but never closedir(), so each directory that it has listed keeps a descriptor and a DIR until lsattr ends. Cygwin has at most 3200 descriptors per process, so in a larger tree every later open() and opendir() fails with EMFILE. The attributes of the rest are missing, and the exit status is still 0.
- Example: lsattr -Rn on a directory with 3400 subdirectories, each with one file, lists only 3195 of the 3400 files, prints "Too many open files" 205 times and exits with 0. Expected: all 3400 files. With closedir() added, lsattr listed all 3400 without an error.
- Fix: Call closedir (dir) before free (subpath) at the end of lsattr_dir(). chattr_dir() in chattr.c needs the same.
- Also in: utils/chattr.c
- Run: `T=170 ./run utils-lsattr/leak.sh`
- Printed:

		BUG: lsattr -R listed 3195 of 3400 files, status 0, 205 errors, the first: lsattr: Too many open files while trying to open many/d814/f

## lsattr -R prints the name of the parent directory as the header of each subdirectory

- Line 157, medium, ran on Windows.
- Problem: Before it lists a subdirectory, lsattr_dir() prints path, the directory that it is in, instead of subpath, the one that it is about to list. So every header is wrong, and all subdirectories of a directory get the same header.
- Example: mkdir -p top/a; touch top/a/x; lsattr -R top prints the header "top:" above the contents of top/a. Expected, as on Linux: "top/a:".
- Fix: Print subpath instead of path in the printf() of the header.
- Run: `./run utils-lsattr/header.sh`
- Printed:

		BUG: the header above the contents of top/a is "top:", expected "top/a:"

## lsattr without arguments exits with 0 and prints nothing if the directory is unreadable

- Line 266, low, ran on Windows.
- Problem: Without arguments, main() ignores the return value of lsattr_dir ("."). lsattr_dir() also prints no message if opendir() fails. So a failure looks like an empty directory.
- Example: mkdir np; cd np; touch f; chmod 0 .; lsattr prints nothing and exits with 0. "lsattr ." exits with 1 there, and on Linux both exit with 1.
- Fix: Write ret = lsattr_dir (".") in main(). It would also help to print strerror (errno) in lsattr_dir() if opendir() fails.
- Run: `./run utils-lsattr/unreadable.sh`
- Printed:

		BUG: lsattr in an unreadable directory exits with 0 and prints "", expected 1; lsattr . exits with 1 and prints ""

## lsattr prints the error of close() instead of that of the failed ioctl()

- Line 108, low, ran on Windows.
- Problem: If ioctl (FS_IOC_GETFLAGS) fails, lsattr() calls close() before it uses errno for the message. If close() fails, too, or changes errno, the message tells the wrong reason. That happens with /proc/registry, where close() returns -1 with EACCES.
- Example: lsattr -d /proc/registry prints "Permission denied while trying to fetch flags". Expected: "Invalid argument", which is the error of ioctl(), and what lsattr prints for /proc/version.
- Fix: Print the message first, then call close (fd). chattr() in chattr.c has the same order in two places.
- Also in: utils/chattr.c
- Run: `./run utils-lsattr/errno.sh`
- Printed:

		BUG: for /proc/registry, lsattr prints the error of close (), not the one of ioctl (), "Invalid argument"

## lsattr --version describes itself as "Get POSIX ACL information"

- Line 172, low, ran on Windows.
- Problem: print_version() still has the description of getfacl, from which it was copied. So lsattr --version says that the program does something else.
- Example: lsattr --version prints "Get POSIX ACL information" as its second line. Expected: "List file attributes", as in lsattr --help and the documentation.
- Fix: Change the string to "List file attributes\n".
- Run: `./run utils-lsattr/version.sh`
- Printed:

		BUG: lsattr --version says "Get POSIX ACL information", expected "List file attributes"

## What else was checked

I read all of lsattr.c and the ioctl handler behind it, ran every option, most attributes, FAT32, /proc, unreadable files and directories on Windows, and compared with the lsattr of e2fsprogs on Linux. These suspicions turned out to be wrong: the buffer for the path can't overflow, because readdir() never returns more than NAME_MAX bytes; flags is always set if ioctl() succeeds; the table of attributes matches the flags that the DLL reports; and "r" for both Readonly and Reparse is documented and told apart by its position. Errors for single files inside a directory don't change the exit status, but it is the same on Linux, so I left that out. For chattr.c, I ran the descriptor leak (chattr -R +n changed 3195 of 3400 files and exited with 0), but only read the code for the order of close() and strerror().
