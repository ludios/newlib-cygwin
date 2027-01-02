# Bugs found in winsup/cygwin/mount.cc

[README.md](../README.md) explains this.

## mount() copies paths of 260 bytes or more into arrays of 260 bytes

- Line 1785, high, ran on Windows.
- Problem: Nothing checks the length of the paths before add_item(), mount_item::init() and write_cygdrive_info() copy them. A long Windows path or cygdrive prefix overwrites the mount table, which is in memory that all processes of the user share, and a long mount point overflows the stack buffer posixtmp. Long paths in /etc/fstab take the same way.
- Example: mount ("C:/<800 bytes>", "/m1", 0) returns 0, and then stat ("/m2"), another mount, fails with ENOENT. mount ("C:/x", "/<1000 bytes>", 0) crashes. After mount (NULL, "/<300 bytes>", MOUNT_CYGDRIVE), stat ("/test") fails with EFAULT, also in a new process. Expected: -1 with ENAMETOOLONG and an unchanged table.
- Fix: In add_item(), normalize the POSIX path into a tmp_pathbuf buffer, too, and return ENAMETOOLONG if one of the two results doesn't fit into CYG_MAX_PATH. Check the length of the cygdrive prefix in write_cygdrive_info() and from_fstab_line(), too.
- Run: `./run mount/mountlong.c`
- Printed:

		BUG after that: stat /m2 = -1 (No such file or directory), expected 0; BUG mount() with a mount point of 1000 bytes: the process died from signal 11 (Segmentation fault); mount (prefix of 300 bytes) = 0, then stat /test = -1 (Bad address)

## conv_to_posix_path() turns the Windows path of the root directory plus backslash into "//"

- Line 1024, high, ran on Windows.
- Problem: If the path is exactly that of a mount and ends in a backslash, the function appends a slash to the mount point. For the root mount, "/" becomes "//", which is the list of network servers. cygpath, realpath(), cd, the conversion of PATH and junctions all use this.
- Example: cygpath -u `'C:\cygwin64\'` prints // instead of /. After mklink /J jroot `C:\cygwin64\`, readlink jroot prints // and ls jroot lists "wsl$" instead of the root directory. cd `'C:\cygwin64\'` ends up in //, too.
- Fix: Only append the slash if the mount point isn't the root: if (addslash || (!nextchar && append_slash && mi.posix_pathlen > 1)). (Tried.)
- Run: `./run mount/rootslash.c`
- Printed:

		BUG C:\b\mount\ -> //, expected /

## A line with less than 4 fields in /etc/fstab makes Cygwin ignore later lines

- Line 1210, medium, ran on Windows.
- Problem: from_fstab_line() goes on at cend + 1 even if cend was the end of the line, so it reads the missing fields from the next line, and writes a NUL into that. NT_readline::gets() then finds no newline after the NUL, takes the next line for the last one, and everything after it is dropped.
- Example: /etc/fstab with "C:/1 /1 ntfs" (no options) and then three complete lines for /2, /3 and /4. Only /2 gets mounted, and a message complains about the option 'C:/2'. Expected: only the incomplete line is ignored, as mount does on Linux.
- Fix: Remember before writing the NUL whether `*cend` was already the end of the line, and if so, continue at cend instead of cend + 1, for each field. (Tried.)
- Also in: utils/path.cc
- Run: `./run mount/fstabline.sh`
- Printed:

		BUG: /3 and /4 are not mounted, although their lines are complete, expected only /1 missing

## fs_info cache takes a local volume for a remote one, and vice versa

- Line 283, medium, ran on Windows.
- Problem: The cache finds entries by a hash of the volume's label, serial number and creation time. Windows returns the same ones for C: and for a share of C: on the same machine. So whichever a process uses first decides what it believes about both: remote or local, type, flags and allowed file names.
- Example: A process calls stat ("//localhost/c$/Windows") and then creates "/test/name.". C: counts as "cifs", so the file gets U+F02E instead of the dot on the disk, and other processes get ENOENT for "/test/name.". In the other order, unlink() of an open file on the share returns 0, but leaves the name behind.
- Fix: Call NtQueryVolumeInformationFile() with FileFsDeviceInformation before fsi_cache.search(), and make FILE_REMOTE_DEVICE part of the hash.
- Run: `./run mount/remcache.c`
- Printed:

		type of / is cifs; BUG another process: stat ("/test/name.") = -1, expected 0

## fs_info::update() takes NTFS shares of Windows 11 for "cifs" and renames files

- Line 395, medium, ran on Windows.
- Problem: A remote file system only counts as NTFS if it has all of MINIMAL_WIN_NTFS_FLAGS, which include FILE_CASE_SENSITIVE_SEARCH. The SMB server of Windows 11 (seen with build 26300 and its default settings) doesn't report that flag. So its shares count as "cifs", and Cygwin replaces dots and spaces at the end of file names there.
- Example: mount //localhost/c$/b/mount/test /share; mount shows type cifs instead of ntfs, and touch /share/dot. creates `"dot<U+F02E>"` on the disk. Expected: ntfs and "dot.".
- Fix: Remove FILE_CASE_SENSITIVE_SEARCH from MINIMAL_WIN_NTFS_FLAGS. (Tried.)
- Run: `./run mount/cifs.c`
- Printed:

		Windows says: NTFS, flags c700fe; BUG type of the share is cifs, expected ntfs; BUG file "dot." is called "dot<U+F02E>" on the disk, expected "dot."

## After seteuid(), the new user's mount table can lack /usr/bin and /usr/lib

- Line 581, medium, ran on Windows.
- Problem: got_usr_bin and got_usr_lib are static and never reset. If one process sets up the mount tables of two users, they are still true the second time, so init() doesn't add the automatic mounts of /usr/bin and /usr/lib. The second table stays like that as long as processes of this user use it.
- Example: A process that runs as SYSTEM, is the first one of SYSTEM in this Cygwin, and calls seteuid() for a user without other processes. stat ("/usr/bin/ls.exe") then fails with ENOENT. A process that calls seteuid() for two users one after the other has the same problem.
- Fix: Set got_usr_bin and got_usr_lib to false in mount_info::init() if user_init is false, before create_root_entry(). (Tried.)
- Run: `./run mount/usrbin.c 197608; ADMIN=1 ./run mount/usrbin.sh`
- Printed:

		start, euid 18: /usr/bin /usr/lib / /cygdrive/c /cygdrive/f; after seteuid, euid 197608: / /cygdrive/c /cygdrive/f; BUG /usr/bin is not mounted, stat (/usr/bin/ls.exe) = -1, expected 0

## mount() with MOUNT_BIND binds the wrong directory for ".." or double slashes

- Line 1839, medium, ran on Windows.
- Problem: conv_to_win32_path() expects a normalized path, but mount() and from_fstab_line() (line 1243) pass the source as it is. So a mount in the middle of the path gets resolved before "..", or isn't found at all because of a double slash. mount() still returns 0.
- Example: mount -o bind /usr/lib/../share /bound mounts C:/cygwin64/share instead of C:/cygwin64/usr/share. mount -o bind /usr//bin /bound mounts C:/cygwin64/usr/bin instead of C:/cygwin64/bin.
- Fix: Call normalize_posix_path() for the source before conv_to_win32_path(), in mount() and in from_fstab_line(), and return its error.
- Run: `./run mount/bindnorm.c`
- Printed:

		BUG mount (/usr/lib/../share, /bound, MOUNT_BIND) = 0: mounted C:/b/mount/share, expected C:/b/mount/usr/share

## Bind mounts in /etc/fstab get "user", "noumount" and "auto" from their source

- Line 1247, medium, ran on Windows.
- Problem: With "bind" as the only option, the line's flags are replaced by those of the mount that the source is in, including MOUNT_SYSTEM and MOUNT_CYGDRIVE. So a bind mount of something below /cygdrive becomes a user mount that looks like a drive, and the option "user" in "bind,user" is lost for other sources. In mount(), MOUNT_CYGDRIVE gets copied, too (line 1844).
- Example: /etc/fstab: "/cygdrive/c/one /d none bind 0 0". mount shows /d with "user,noumount,auto", any user can umount /d, and mount -m leaves it out. Expected: a system mount, as the documentation says. With "/two /c none bind,user 0 0", umount /c fails with EPERM, but should work.
- Fix: Keep the line's own flags, and only add those of the source without MOUNT_SYSTEM, MOUNT_CYGDRIVE, MOUNT_IMMUTABLE and MOUNT_AUTOMATIC. Do the same in mount(). Tried out for fstab, it works.
- Run: `./run mount/bindflags.sh`
- Printed:

		C:/b/mount/tmp/r2/one on /d type ntfs (binary,posix=0,user,noumount,auto,bind); umount /d worked; umount: /c: Operation not permitted

## Nested getmntent() loops share one position, so the outer loop never ends

- Line 1947, medium, ran on Windows.
- Problem: setmntent() returns its argument, and the position is a single variable per thread. A second setmntent() resets the position of the first list. Also, a getmntent() after the end starts again with the drives instead of returning NULL again.
- Example: while (getmntent (f)) { g = setmntent (MOUNTED, "r"); while (getmntent (g)); endmntent (g); } never ends. On Linux, the outer loop runs once per mount.
- Fix: Let setmntent() allocate a small struct with the position and the drive mappings, return it as the FILE `*`, use it in getmntent() and getmntent_r(), and free it in endmntent().
- Run: `./run mount/mntnest.c`
- Printed:

		BUG getmntent() after the end: /cygdrive/c, expected NULL; BUG outer loop ran 500 times, expected 5 (the program stops it there)

## cygwin_conv_path() writes into the constant Windows path that it converts

- Line 939, medium, ran on Windows.
- Problem: For a wide path that begins with `\\?\` and has no drive letter, conv_to_posix_path() replaces a character in the caller's string and later puts an 'C' there. If the string is read-only, that fails with EFAULT. It also treats every such path as a UNC path, so `\\?\Volume{...}` gives nonsense and is changed for good.
- Example: cygwin_conv_path (CCP_WIN_W_TO_POSIX, `L"\\\\?\\UNC\\localhost\\share\\file"`, buf, size) with a string constant returns -1 with EFAULT, instead of 0 and //localhost/share/file. With `L"\\\\?\\Volume{...}\\file"`, it returns /cygdrive/c/ume{...}/file, and the argument becomes `\\?\VoCume{...}\file`. Expected: an error, and the same argument.
- Fix: Convert src_path to the multibyte buffer first, and strip the prefix there, only if `"UNC\"` or a drive letter follows. The other function already returns EINVAL for the rest.
- Run: `./run mount/convconst.c`
- Printed:

		BUG constant UNC path: returned -1, errno 14 (Bad address); BUG volume path: returned 0, "/cygdrive/c/ume{12345678-...}/file", argument is now "\\?\VoCume{12345678-...}\file"

## With a cygdrive prefix like /mnt/drives, readdir("/") returns the name "mnt/drives"

- Line 836, medium, ran on Windows.
- Problem: get_mounts_here() always returns the whole cygdrive prefix without the first slash, without looking at the directory. readdir() of the root directory adds it as a missing name. So a file name contains a slash, and /mnt doesn't show "drives".
- Example: mount -c /mnt/drives; find / -maxdepth 1 prints /mnt/drives. Expected: no name with a slash.
- Fix: In get_mounts_here(), only return the last component of the prefix, and only if the rest of it is parent_dir; otherwise, return an empty string. To show it in other directories than the root, fhandler/disk_file.cc must also drop its checks for parent_dir_len == 1.
- Run: `./run mount/prefixdir.c`
- Printed:

		BUG names of / with a slash: 1, expected 0 (the list ends with: usr var proc mnt/drives)

## get_device_type() takes some subst drives for floppies and hides them

- Line 1899, medium, ran on Windows.
- Problem: is_dev() lacks a "!" before wcsncmp(), and compares bytes instead of characters, so it is true whenever the strings differ. So only the ninth character of the device path decides. For a subst drive, whose path is like `\??\C:\SFTP`, that is the second letter of the directory: 'F' means floppy, and 'L' an SMB share.
- Example: subst Q: C:\SFTP-mount; neither mount nor ls /cygdrive shows q, though /cygdrive/q works. With subst Q: C:\sftp-mount, the same directory, both show it.
- Fix: #define is_dev(d,s) (!wcsncmp ((d), (s), sizeof (s) / sizeof (WCHAR) - 1)). (Tried.)
- Run: `./run mount/subst.c`
- Printed:

		BUG subst Q: C:\SFTP-mount: in /etc/mtab: 0, in ls /cygdrive: 0, stat /cygdrive/q = 0, expected 1, 1, 0

## fixup_if_match() takes \Device\HarddiskVolume31 for \Device\HarddiskVolume3

- Line 2185, medium, ran on Windows.
- Problem: The function only compares the beginning of the path with the device name of each volume, and doesn't check that a backslash follows. Windows numbers volumes upwards, e.g. each time a USB disk is plugged in, so numbers of two digits are common. /proc/PID/maps and ps -W then show wrong paths.
- Example: C: is HarddiskVolume3, and a program runs from HarddiskVolume31. Its path \Device\HarddiskVolume31\dir\prog.exe becomes C:1\dir\prog.exe. Expected: the path on the right drive. The test passes such a path to cygwin_internal (CW_MAP_DRIVE_MAP), as ps does.
- Fix: Also require that path[m->ntlen] is a backslash or NUL. (Tried.)
- Run: `./run mount/drivemap.c`
- Printed:

		BUG \Device\HarddiskVolume31\dir\prog.exe -> C:1\dir\prog.exe, expected no change

## getmntent() overflows thread-local memory if a volume is mounted in a long folder

- Line 1657, medium, ran on Windows.
- Problem: fillout_mntent() copies the paths into mnt_dir and mnt_fsname, 260 bytes each, without a check. The folder that Windows has mounted a volume in can have almost 260 characters, each up to 3 bytes in UTF-8, and the cygdrive prefix is added. What follows gets overwritten: a handle and pointers of select(), and the counters of the path buffers.
- Example: A volume mounted in a folder whose path has 255 characters, or about 90 Chinese ones, and then mount, df or any other caller of getmntent(). To leave the shared VM alone, the program replaces GetVolumePathNamesForVolumeNameW() in its own memory, and returns such a folder. With 200 Chinese characters, the DLL aborts; expected is a normal list.
- Fix: Make the two buffers in cygtls.h pointers to malloced memory of the right size, or at least skip entries in cygdrive_getmntent() that don't fit.
- Run: `./run mount/volmnt.c 200 1`
- Printed:

		*** fatal error - Internal error: TP_NUM_W_BUFS too small: 50. With 255 letters: BUG strlen dir 264 fsname 255

## mount() with MOUNT_BIND returns 1 without errno if the source can't be converted

- Line 1842, low, ran on Windows.
- Problem: The error path says "return true", which is 1, and doesn't set errno. A program that checks for -1 believes that the mount worked. mount.exe prints "No error".
- Example: mount ("/proc/nosuchfile", "/mnt", MOUNT_BIND) returns 1 with errno 0. Expected: -1 with ENOENT. The same happens if the Windows path of the source has 260 bytes or more.
- Fix: Call set_errno (error ?: ENAMETOOLONG) and return -1.
- Run: `./run mount/bindret.c`
- Printed:

		BUG mount (/proc/nosuchfile, /mnt, MOUNT_BIND) = 1, errno 0 (No error), expected -1, ENOENT

## Processes change and read the shared mount table without a lock

- Line 1445, low, ran on Windows.
- Problem: add_item(), del_item() and sort() change the table in the shared memory in several steps. Meanwhile, other processes look up paths in the wrong mount, because sort() first resets the order. If two processes mount something at the same time, one entry can overwrite the other, and stays lost.
- Example: Two processes call mount() for /b0 and /b1 at the same moment: both return 0, but in 21 of 300 rounds, one of them was missing. While another process mounts and unmounts in a loop, stat ("/usr/bin/ls.exe") failed with ENOENT in 9692 of 137118 calls (mountrace.c). Expected: 0 in both cases.
- Fix: Take a lock in the user's shared memory in add_item(), del_item() and write_cygdrive_info(). For readers, sort into local arrays and use a sequence counter, so that they try again if the table has changed.
- Run: `T=60 ./run mount/mountlost.c`
- Printed:

		BUG 21 of 300 times, one of two mounts at the same time is missing, although both mount() succeeded; 0 times, one is there twice; expected 0

## With 62 or more mounts in /etc/fstab, /usr/lib and /usr/bin silently aren't mounted

- Line 590, low, ran on Windows.
- Problem: The table has 64 entries, and init() adds /usr/bin and /usr/lib after the lines of /etc/fstab. If the table is full by then, add_item() fails with EMFILE, and nobody looks at the result. With 63 lines, /usr/bin is missing, so hardly anything works, and there is no message.
- Example: /etc/fstab with 62 mounts: /usr/lib isn't mounted. With 63, /usr/bin isn't either. Expected: these two always exist, and there is a message about the lines that don't fit.
- Fix: Add the automatic /usr/bin and /usr/lib before reading /etc/fstab; lines for them replace these entries, as they have MOUNT_SYSTEM and aren't immutable. Print a message if the table is full.
- Run: `./run mount/full.sh`
- Printed:

		BUG: 63 lines: 63 of them, and 0 of /usr/bin and /usr/lib are mounted, expected 2; messages: (none)

## readdir() shows mount points of a directory whose name differs in case

- Line 832, low, ran on Windows.
- Problem: get_mounts_here() compares the directory with the mount points without regard to case, but path lookups do regard it, unless the mount has posix=0. So a directory lists names that can't be opened.
- Example: mount C:/foo /TEST/mnt; ls /test shows "mnt", but stat ("/test/mnt") fails with ENOENT. Expected: no such name in /test.
- Fix: Use strncmp(), and strncasematch() only if mi->flags has MOUNT_NOPOSIX.
- Run: `./run mount/casedir.c`
- Printed:

		BUG readdir (/test) returns "mnt", stat (/test/mnt) = -1 (No such file or directory)

## umount() and cygwin_conv_path() overflow path buffers with paths of about 32768 bytes

- Line 1585, low, ran on Windows.
- Problem: del_item() copies the path into a buffer of 32768 bytes without a check, and so damages the heap with the DLL's path buffers. cygdrive_posix_path() (line 890) also writes past its buffer, if a Windows path just fits, but the cygdrive prefix makes it longer.
- Example: umount() of a path of 33000 bytes returns -1 with EINVAL, and then the next calls that use paths end the process. Expected: ENAMETOOLONG. cygwin_conv_path() of a path of 32760 bytes needs 32770 bytes, and 33011 with a prefix of 250 bytes (convlong.c), but its buffer has 32768.
- Fix: Return ENAMETOOLONG in del_item() if strlen (path) >= NT_MAX_PATH, and in conv_to_posix_path() if the prefix plus the path doesn't fit, before calling cygdrive_posix_path().
- Run: `./run mount/umountlong.c 33000`
- Printed:

		umount (33000 bytes) = -1, errno 22 (Invalid argument); BUG wrong errno, exit status 127 (Windows ended the child during its next calls of symlink() and stat())

## What else was checked

I read all of mount.cc and its callers, and ran a program or script on Windows for every bug; the file is the same as upstream's, so all bugs are upstream's, too. These suspicions were wrong: random bytes in the hash of the fs_info cache (the struct is packed), an overflow of mnt_opts (the longest string just fits), and a wrong chroot_pathlen for the root mount. I could not find out since which version Windows 11 leaves out FILE_CASE_SENSITIVE_SEARCH for shares, only that build 26300 does. Samba, NFS, Netapp and drives without a medium could not be tested, and reading that code showed no sure bug.
