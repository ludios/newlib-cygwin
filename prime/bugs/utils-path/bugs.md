# Bugs found in winsup/utils/path.cc

[README.md](../README.md) explains this.

## cygcheck and strace resolve relative paths wrongly below a mount like "F:/ /f"

- Line 439, medium, ran on Windows.
- Problem: from_fstab_line() stores the paths of fstab as they are, while the DLL removes a slash at the end. rel_vconcat() then appends the rest of the current directory right behind the mount point, so F:\dir becomes /fdir instead of /f/dir, which is looked up below Cygwin's root. In the same way, a cygdrive prefix written as /mnt/ never matches, because vcygpath() expects a slash at path[n].
- Example: /etc/fstab has "F:/ /f vfat binary 0 0". Then "cd /f/dir; strace -o out ls" prints "can't open out: No such file or directory", and "cygcheck ./prog.exe" prints "could not find './prog.exe'". Expected: both work, as the same paths do in Cygwin.
- Fix: In from_fstab_line(), remove a slash at the end of native_path and of posix_path (unless it is "/"), as mount_info::add_item() does.
- Run: `./run utils-path/{second,driveroot}.sh`
- Printed:

		BUG: strace -o trace-566 prints 'strace.exe: can't open trace-566: No such file or directory', expected a file

## cygcheck and strace look in a directory "none" for usertemp mounts; mount -a fails

- Line 410, medium, ran on Windows.
- Problem: The DLL knows the documented file system type usertemp, which maps e.g. /tmp to the Windows temp directory. from_fstab_line() treats it like any other type, so the native path is the word "none". In mount.exe, which uses the same function, "mount -a" stops at this line with an error and doesn't mount the lines after it.
- Example: /etc/fstab has the line of the User's Guide, "none /tmp usertemp binary,posix=0 0 0". "strace -o /tmp/trace ls" prints "can't open /tmp/trace", "cygcheck /tmp/prog.exe" doesn't find the program, and "mount -a" prints "mount: /tmp: Invalid argument". Expected: all three work.
- Fix: If fs_type is "usertemp", use the result of GetTempPathW() as the native path and add MOUNT_USER_TEMP and MOUNT_IMMUTABLE to the flags, as mount_info::from_fstab_line() in the DLL does.
- Run: `./run utils-path/{second,usertemp}.sh`
- Printed:

		BUG: mount -a prints 'mount: /tmp: Invalid argument', status 1, and mounts 0 of the 2 lines

## cygcheck and strace ignore fstab lines with the options "sparse" or "bind"

- Line 295, medium, ran on Windows.
- Problem: The table oopts[] in this file is an old copy of the one in winsup/cygwin/mount.cc and lacks "sparse" and "bind". read_flags() fails for an unknown option, so the whole line is dropped. Paths below such a mount point, or below a cygdrive prefix set in such a line, are then looked up below Cygwin's root.
- Example: /etc/fstab has the User's Guide example "none /mnt cygdrive posix=1,sparse 0 0", or "/two /data/bind none bind 0 0". "cygcheck /mnt/c/dir/ls.exe" and "cygcheck /data/bind/prog.exe" print "could not find ...". Expected: the list of DLLs.
- Fix: Add "sparse" (MOUNT_SPARSE) and "bind" (MOUNT_BIND) to oopts[]. For a bind line, convert the first field with the mounts read so far, as the DLL does.
- Run: `./run utils-path/{second,options}.sh`
- Printed:

		BUG: cygcheck prints 'cygcheck: could not find '/data/sparse/prog.exe'', expected the list of DLLs

## cygcheck and strace convert paths with ".." or "/./" to a wrong directory

- Line 837, medium, ran on Windows.
- Problem: vcygpath() looks for the longest matching mount point before ".." and "." are removed. /usr/bin is a mount point for ROOT\bin, so /usr/bin/../libexec/x becomes `ROOT\bin\..\libexec\x`, i.e. /libexec/x instead of /usr/libexec/x. Relative symlinks in /usr/bin such as ../libexec/x fail, too, because cygcheck resolves them with the same function.
- Example: "cygcheck link" with /usr/bin/link -> ../libexec/prog.exe prints "could not find 'link'" and `" -> ROOT\bin\..\libexec\prog.exe"`, although the link runs. "strace /usr/bin/../libexec/prog.exe" prints "error creating process", and "cygcheck /usr/./bin/ls.exe" finds nothing. Expected: ROOT\usr\libexec\prog.exe and ROOT\bin\ls.exe.
- Fix: Remove "." and ".." components from the absolute POSIX path before the loop over mount_table.
- Run: `./run utils-path/{second,dotdot}.sh`
- Printed:

		BUG: strace /usr/bin/../libexec/prog.exe -d . prints 'strace.exe: error creating process C:\b\utils-path\tmp\r.6zlFPm\bin\..\libexec\prog.exe, (error 2)', expected '.'

## cygcheck and strace fail with non-ASCII letters in fstab, root, current directory or symlink targets

- Line 470, medium, ran on Windows.
- Problem: The file mixes encodings: bytes of fstab are UTF-8, GetCurrentDirectory() gives the ANSI code page, and wcstombs() in the "C" locale fails for everything above U+00FF. Its result for the root directory isn't checked, so the root is cut off and followed by whatever is on the stack. In readlink(), wcstombs (NULL, ...) still returns a length for such a string, so readlink() returns true with a truncated target.
- Example: If Cygwin is installed below a directory named д, "cygcheck /bin/ls.exe" prints "could not find '/bin/ls.exe'". With "C:/.../ü /u ntfs binary 0 0" in fstab, "strace -o /u/prog.txt ls" can't open the file. In a directory д, "strace ./prog.exe" tries to start `...\?\prog.exe`. Expected: all of this works, as in Cygwin itself.
- Fix: Use UTF-8 for all strings in this file: WideCharToMultiByte (CP_UTF8) instead of wcstombs(), and GetCurrentDirectoryW(). Then convert with CP_UTF8 in wide_path.h and in strace.cc (`_wfopen`, CreateProcessW), and convert the command line of both programs to UTF-8.
- Also in: utils/wide_path.h
- Run: `./run utils-path/{second,nonascii}.sh`
- Printed:

		BUG: strace ./prog.exe prints 'strace.exe: error creating process C:\b\utils-path\tmp\r.i4ULgS\?\prog.exe, (error 2)'

## cygcheck can't follow symlinks on network drives: `"\\server\..."` is taken as a relative path

- Line 826, medium, ran on Windows.
- Problem: vcygpath() only takes a path as absolute if it begins with "/" or has a colon as its second character. cygcheck passes the Windows path of a resolved symlink through cygpath() again, so `"\\server\share\prog.exe"` gets appended to the current directory. Therefore every symlink fails if Cygwin or the mount point is on a network drive, and paths such as \dir\prog.exe or `\\server\share\prog.exe` on the command line fail, too.
- Example: fstab has "//localhost/c$/dir /srv ntfs binary 0 0", and /srv/link points to prog.exe. "cygcheck /srv/link" prints `" -> \\localhost\c$\dir\prog.exe"` and "could not find '/srv/link'". Expected: the list of DLLs, as "cygcheck /srv/prog.exe" prints it.
- Fix: Test isslash (s[0]) instead of s[0] == '/'. A path that begins with one or two backslashes then matches no mount point, except "/" for a single one, so return such native paths unchanged before the lookup.
- Run: `ADMIN=1 ./run utils-path/{second,unc}.sh`
- Printed:

		BUG: cygcheck /srv/link prints 'cygcheck: could not find '/srv/link'   -> \\localhost\c$\b\utils-path\tmp\r.iKLkTi\share\prog.exe'

## cygcheck and strace take ".//x" for "/x"; strace -o writes to the wrong file

- Line 823, medium, ran on Windows.
- Problem: vcygpath() removes "./" at the beginning by skipping two characters, without looking for further slashes. What remains of ".//x" begins with a slash and is treated as an absolute path. Such paths are common in scripts that join "./" and "/x".
- Example: "strace -o .//trace ls" silently creates or overwrites /trace in Cygwin's root directory, expected is trace in the current directory. "cygcheck .//prog.exe" prints "could not find './/prog.exe'".
- Fix: After skipping the ".", skip all slashes that follow it, and go on with the relative path.
- Run: `./run utils-path/dotslash.sh`
- Printed:

		BUG: strace -o .//trace-1937 writes to /trace-1937, expected /tmp/tmp.iqPNBweA3a/trace-1937

## cygcheck and strace ignore an fstab with a single line and no newline at the end

- Line 541, medium, ran on Windows.
- Problem: After the loop, from_fstab() only parses the last line, which has no newline, if got > buf. If the file has just one line, got is still equal to buf, so the line is ignored. Cygwin itself reads it.
- Example: printf 'none /mnt cygdrive binary,posix=0,user 0 0' > /etc/fstab; "cygcheck -s" shows the cygdrive prefix /cygdrive, and "cygcheck /mnt/c/..." finds nothing. Expected: /mnt, as with a newline at the end. /etc/fstab.d/$USER is read by the same function.
- Fix: Drop the condition got > buf and make sure that buf holds an empty string if nothing was read. from_fstab_line() returns false for an empty line anyway.
- Run: `./run utils-path/{second,oneline}.sh`
- Printed:

		BUG: cygcheck -s prints 'cygdrive prefix                   /cygdrive  user    binary,auto', expected /mnt

## cygcheck doesn't find programs in /usr/bin if fstab overrides the root directory

- Line 481, low, ran on Windows.
- Problem: from_fstab() makes the default entries for /usr/bin and /usr/lib from the directory of cygwin1.dll before it reads fstab. The DLL makes them afterwards, from the root directory that is then valid. So with the documented option "override", cygcheck and strace use other directories for /usr/bin and /usr/lib than Cygwin does.
- Example: /etc/fstab has "C:/new / ntfs override,binary 0 0". mount shows C:/new/bin on /usr/bin, but cygcheck -s shows the bin directory of the DLL, and "cygcheck /usr/bin/ls.exe" prints "could not find '/usr/bin/ls.exe'".
- Fix: Add the entries for /usr/bin and /usr/lib after the system-wide fstab has been read, if it has none, using the native path of the entry for "/".
- Run: `./run utils-path/{second,override}.sh`
- Printed:

		BUG: cygcheck /usr/bin/ls.exe prints 'cygcheck: could not find '/usr/bin/ls.exe'', and cygcheck -s:

## readlink() writes a zero byte behind its buffer for long .lnk symlinks

- Line 231, low, ran on Windows.
- Problem: For a target in UTF-16, readlink() checks the converted length against maxlen, but then executes path[len] = '\0' with len being the size of the UTF-16 data in bytes. For targets of about 2048 characters or more, this is behind the 4096 bytes of the static buffer in find_app_on_path(). There it can hit the static buffer of find_on_path(), which holds the path of the symlink itself.
- Example: CYGWIN=winsymlinks:lnk ln -s TARGET lnk, with a TARGET of 2198 characters (1095 times "./", then prog.exe). "cygcheck ./lnk" prints " -> C:\b\prog.exe" and finds nothing, because the path of the symlink was cut. Expected: the directory of the symlink, as with winsymlinks:sys.
- Fix: Move path[len] = '\0' into the last else branch, behind the memcpy(). wcstombs() with wlen + 1 already writes the terminating zero.
- Run: `./run utils-path/longlnk.sh`
- Printed:

		BUG: cygcheck ./lnk prints 'cygcheck: could not find './lnk'   -> C:\b\prog.exe', expected -> C:\b\utils-path\tmp\tmp.oPQUqmjJiX\prog.exe

## get_word() and get_dword() return uninitialized memory at the end of a file

- Line 98, low, ran on Windows.
- Problem: ReadFile() succeeds with 0 bytes at the end of a file. Both functions ignore the number of bytes read and return their uninitialized variable. So is_exe() and is_symlink() decide by chance for an empty file, and for a truncated DLL cygcheck goes on with random offsets.
- Example: "cygcheck ./cygintl-8.dll" with an empty file, e.g. after a failed update, prints "is not a DLL: magic number 10d (269)", with another number each time. Expected: an error, or 0.
- Fix: If fewer than 2 or 4 bytes were read, call SetLastError (ERROR_HANDLE_EOF) and return -1.
- Run: `./run utils-path/emptyfile.sh`
- Printed:

		BUG: the file has 0 bytes, but the magic numbers above are not 0

## cygcheck, strace and mount -a write behind mount_table[255] with a very long fstab

- Line 353, low, ran on Windows.
- Problem: Neither from_fstab_line() nor its callers check whether the table, which has 255 entries and needs an empty one at the end, is full. More valid lines overwrite the variables behind it. Cygwin itself has a limit of 64 mounts and stops reading there.
- Example: An /etc/fstab with 1000 lines like "C:/one /m1 ntfs binary 0 0": "cygcheck /bin/ls.exe" and "mount -a" end with a segmentation fault, with 3000 lines strace does, too. With 300 lines, they overwrite memory without a visible effect. Expected: the superfluous lines are ignored, or an error from mount -a.
- Fix: Let from_fstab_line() return false before it fills a new entry if m is the last element of mount_table.
- Run: `T=60 ./run utils-path/{second,manylines}.sh`
- Printed:

		BUG: 1000 lines: status of cygcheck: 139, strace: 0, mount -a: 139 (139 is a segmentation fault; 1 for mount -a is right, as Cygwin has a limit)

## cygcheck and strace ignore upper and lower case when they look for mount points

- Line 671, low, ran on Windows.
- Problem: path_prefix_p() always uses strncasecmp(). By default, mount points are case-sensitive in Cygwin (posix=1). So a path whose first components differ from a mount point only in case is converted with the wrong mount.
- Example: fstab mounts C:/one on /Data, and there is a real directory /data. /data/prog.exe runs, but "cygcheck /data/prog.exe" looks in C:\one and prints "could not find '/data/prog.exe'".
- Fix: Give path_prefix_p() an argument that selects strncmp(), and use that in vcygpath() for entries without MOUNT_NOPOSIX. Keep strncasecmp() for the Windows paths in rel_vconcat().
- Run: `./run utils-path/{second,case}.sh`
- Printed:

		BUG: cygcheck /data/prog.exe prints 'cygcheck: could not find '/data/prog.exe'', expected the list of DLLs

## cygcheck -s doesn't show the mount options dos and ihash, nor the default posix=0

- Line 944, low, ran on Windows.
- Problem: read_flags() accepts "dos" and "ihash", but getmntent() in this file doesn't print them, unlike mount. The cygdrive prefix is case-insensitive by default, and the DLL sets MOUNT_NOPOSIX for it, but this file only does so if fstab says posix=0. So the output that users send with problem reports differs from the real mount table.
- Example: fstab has "C:/one /one2 ntfs binary,dos,ihash,noacl 0 0" and "none /cygdrive cygdrive binary,user 0 0". mount prints (binary,noacl,dos,ihash) and posix=0 for the drives, cygcheck -s prints "binary,noacl" and "binary,auto".
- Fix: Append ",dos" and ",ihash" in getmntent(), and set MOUNT_NOPOSIX for the default cygdrive entry and before read_flags() for lines of the type cygdrive, as the DLL does.
- Run: `./run utils-path/{second,flags}.sh`
- Printed:

		BUG: cygcheck -s doesn't show dos and ihash

## is_symlink() accepts .lnk files that aren't read-only, due to operator precedence

- Line 150, low, ran on Windows.
- Problem: "!local.dwFileAttributes & FILE_ATTRIBUTE_READONLY" is parsed as (!attributes) & 1, which is always 0. So the check never rejects a file. Cygwin only takes a shortcut as a symlink if it is read-only, so cygcheck follows files that Cygwin doesn't.
- Example: CYGWIN=winsymlinks:lnk ln -s prog.exe foo; attrib -r foo.lnk. "./foo" fails with "No such file or directory", but "cygcheck ./foo" prints " -> ...\prog.exe" and its DLLs.
- Fix: Write !(local.dwFileAttributes & FILE_ATTRIBUTE_READONLY).
- Run: `./run utils-path/readonly.sh`
- Printed:

		BUG: cygcheck ./foo prints ' -> C:\b\utils-path\tmp\tmp.aYaCiAYZDg\prog.exe', but Cygwin says: /tmp/s3766981_26522: line 6: ./foo: No such file or directory

## What else was checked

I checked all of path.cc as it is used by cygcheck, strace and mount (profiler uses it too, but I didn't run that), and compared it with the mount and symlink code of the DLL; the fork hasn't changed the file, and upstream's is identical. Suspicions that turned out wrong: two-letter and "/" cygdrive prefixes, UNC roots for plain paths, the skipping of incomplete fstab lines (cygcheck does that better than the DLL), and cygcheck started in a directory with more than 260 characters, which I only read about in spawn.cc. Left out: an fstab with a line of 64 KB or more seems to make from_fstab() loop forever and write one byte behind buf, which nobody will have; symlinks in the middle of a path aren't resolved; and default (WSL) symlinks aren't followed, which also needs a change in is_symlink() and readlink() here, but utils-cygcheck already has a script for it (wsl-symlink.sh). A safety check refused two of my commands, so the final scripts delete nothing, and small test directories remain in C:\b\utils-path\tmp and F:\utils-path, plus a few trace files in C:\b\utils-path.
