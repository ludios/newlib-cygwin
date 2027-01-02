# Bugs found in winsup/utils/mount.cc

[README.md](../README.md) explains this.

## mount without -f replaces an existing user mount instead of failing with EBUSY

- Line 485, medium, ran on Windows.
- Problem: mount_already_exists() looks for 'u' or 's' as the first letter of p->mnt_type, which used to be "user" or "system". getmntent() has long returned the file system there (ntfs, vfat, cifs), so the function practically never finds the old mount, and add_item() in the DLL overwrites it. It also prints the meaningless "couldn't determine mount type", or, for smbfs, the false "user mount point masks system mount".
- Example: mount C:/a /x; mount C:/b /x: the second command exits with 0, and /x is now C:/b. Expected, as utils.xml says: it fails with "Device or resource busy", and only -f replaces the mount.
- Fix: Return 1 for any entry with the same path that isn't a cygdrive automount (",noumount"), and drop the checks of mnt_type and MOUNT_SYSTEM, as mount(2) only makes user mounts. Ignore a trailing slash of posix_path in the comparison, because mount /x/ replaces /x, too.
- Run: `./run utils-mount/replace.sh`
- Printed:

		BUG: mount DIR/b /x after mount DIR/a /x: status 0, prints 'mount: warning: couldn't determine mount type.', /x is now 'C:/b/utils-mount/test/b on /x type ntfs (binary,user)', expected status 1, 'Device or resource busy' and DIR/a

## mount -m prints a wrong cygdrive prefix after a bind mount from /cygdrive

- Line 432, medium, ran on Windows. The list has it at winsup/cygwin/mount.cc:1247, because [that file](../mount/bugs.md) has the same bug.
- Problem: The second loop of mount_entries() takes the first entry with ",noumount" for a drive and strips the last part of its path to get the prefix. mount() and mount_info::from_fstab_line() in winsup/cygwin/mount.cc copy all flags of the source to a bind mount without other options, including MOUNT_CYGDRIVE. So such a bind mount has ",noumount", too, and comes first; the first loop also leaves it out of the output.
- Example: mount -o bind /cygdrive/c/Users /home2; mount -m prints "none / cygdrive binary,posix=0,user 0 0" and no line for /home2. Expected: "none /cygdrive cygdrive ..." and a line for /home2. With this output as /etc/fstab, as the manual suggests, all /cygdrive/c paths stop working.
- Fix: In winsup/cygwin/mount.cc, remove MOUNT_CYGDRIVE, too, where mount() and from_fstab_line() remove MOUNT_IMMUTABLE and MOUNT_AUTOMATIC from the copied flags.
- Also in: mount.cc
- Run: `./run utils-mount/bindprefix.sh`
- Printed:

		BUG: mount -m prints 'none / cygdrive binary,posix=0,user 0 0' with /home2, and 0 lines for /home2, expected 'none /cygdrive cygdrive binary,posix=0,user 0 0' and 1

## mount -m output, used as /etc/fstab, loses usertemp, a changed root and posix=1

- Line 421, medium, ran on Windows.
- Problem: mount_entries() copies mnt_type and mnt_opts as they are, but these aren't always what fstab needs. A usertemp mount gets the option "usertemp", which doesn't exist, so the DLL rejects the line. A root mount lacks "override", without which the DLL ignores the line, and posix=1 of the cygdrive prefix is missing, although posix=0 is the default there.
- Example: With "none /tmp usertemp binary,posix=0 0 0" in fstab, run mount -m > /etc/fstab and restart Cygwin: it prints "invalid fstab option - 'usertemp'", and /tmp isn't mounted. Expected: the old state, as utils.xml promises.
- Fix: In mount_entries(), print "none DIR usertemp OPTIONS" without ",usertemp" for such entries. Add ",override" for "/", and ",posix=1" to the cygdrive line if posix=0 is missing.
- Run: `./run utils-mount/{second,restore}.sh`
- Printed:

		BUG: usertemp: 'none /tmp usertemp binary,posix=0 0 0' gives 'C:/b/utils-mount/tmp on /tmp type ntfs (binary,posix=0,usertemp)'; mount -m prints 'C:/b/utils-mount/tmp /tmp ntfs binary,posix=0,usertemp 0 0'; with that, it is ''       0 [main] bash (22464) fstab_read_flags: invalid fstab option - 'usertemp'

## mount -a and mount /tmp fail for a usertemp line in fstab

- Line 179, medium, ran on Windows. The list has it at winsup/utils/path.cc:410, because [that file](../utils-path/bugs.md) has the same bug.
- Problem: from_fstab_line() in winsup/utils/path.cc doesn't know the file system type usertemp, unlike the DLL's own parser. So it returns an ordinary mount of the Windows path "none", and do_mount() gets EINVAL for it. mount -a then exits, so the lines after it aren't mounted either.
- Example: Add "none /tmp usertemp binary,posix=0 0 0" from the manual to /etc/fstab in a running session, then run mount -a: "mount: /tmp: Invalid argument", status 1. Expected: the user's Windows temp directory on /tmp, as after a restart.
- Fix: In from_fstab_line() of winsup/utils/path.cc, use the path from GetTempPathW(), converted to UTF-8, as the native path if fs_type is "usertemp", and add MOUNT_USER_TEMP to the flags.
- Also in: utils/path.cc
- Run: `./run utils-mount/{second,usertemp}.sh`
- Printed:

		BUG: mount -a with 'none /tmp usertemp binary,posix=0 0 0' prints 'mount: /tmp: Invalid argument', status 1, expected /tmp to be mounted

## mount -a fails if a path in fstab ends with a slash

- Line 176, medium, ran on Windows.
- Problem: do_mount_from_fstab() compares the path as written in fstab with mnt_dir, which the DLL has normalized. So it thinks that "/one2/" isn't mounted yet and mounts it again. The DLL refuses that with EPERM, as the mount from startup is a system mount, and mount exits before it reaches the other lines; a cygdrive prefix such as "/mnt/" fails in the same way in line 162.
- Example: /etc/fstab has "C:/one /one2/ ntfs binary 0 0", which works at startup. Add a line for /two2 and run mount -a: "mount: /one2/: Operation not permitted", status 1, and /two2 isn't mounted. Expected: /two2 is mounted, status 0.
- Fix: Remove trailing slashes (except from "/") from the POSIX path when reading a line of fstab, and from the argument of mount POSIXPATH, before comparing.
- Run: `./run utils-mount/{second,slash}.sh`
- Printed:

		BUG: mount -a with the mounted line 'DIR/one /one2/ ntfs binary 0 0' and a new one for /two2 prints 'mount: /one2/: Operation not permitted', status 1, expected /two2 to be mounted

## mount -a stops at the first line that fails

- Line 107, medium, ran on Windows.
- Problem: do_mount() calls error(), which exits, also when it is called for one of many lines of fstab. So the lines after a failing one are never mounted. Cygwin itself skips only the bad line at startup, and mount -a on Linux also goes on and then returns an error status.
- Example: /etc/fstab has "server:/x /nfs nfs binary 0 0" and then "C:/two /two2 ntfs binary 0 0". mount -a prints "mount: /nfs: Invalid argument" and exits with 1 without mounting /two2, although /two2 is mounted after a restart.
- Fix: For lines of fstab, only print the message, remember the failure, go on, and exit with 1 at the end. Lines 164 and 165 for the cygdrive prefix need the same.
- Run: `./run utils-mount/{second,firsterror}.sh`
- Printed:

		BUG: mount -a prints 'mount: /nfs: Invalid argument', status 1, and doesn't mount /two2 of the next line, expected it to go on

## mount POSIXPATH exits with 0 if fstab has no such line

- Line 186, medium, ran on Windows.
- Problem: do_mount_from_fstab() only prints "can't find ..." and returns, and then main() returns 0. So a script can't notice that nothing was mounted.
- Example: mount /nonexist; echo $? prints 0 after the error message. Linux prints 1.
- Fix: Call exit (1) after that message.
- Run: `./run utils-mount/status.sh`
- Printed:

		BUG: mount /nonexist prints 'mount: can't find /nonexist in /etc/fstab or in /etc/fstab.d/$USER', but its status is 0, expected 1 as on Linux

## mount -a replaces the user's cygdrive prefix with the system-wide one

- Line 164, medium, ran on Windows.
- Problem: At startup, the DLL lets a cygdrive line in /etc/fstab.d/USER win over the one in /etc/fstab. from_fstab_line() in winsup/utils/path.cc does the opposite: it ignores the user's line if /etc/fstab has one without the option "user". So mount -a sees a difference and changes the prefix of the running session.
- Example: /etc/fstab has "none /mnt cygdrive binary 0 0", and /etc/fstab.d/USER has "none /cyg cygdrive binary 0 0". The drives are in /cyg at startup, but after mount -a they are in /mnt, and all /cyg/c paths are broken. Expected: no change.
- Fix: In the cygdrive branch of from_fstab_line() in winsup/utils/path.cc, remove the condition on MOUNT_SYSTEM (line 397), so that the last line always wins, as in the DLL.
- Also in: utils/path.cc
- Run: `./run utils-mount/{second,userprefix}.sh`
- Printed:

		BUG: the prefix is /cyg at startup, but /mnt after mount -a (status 0), expected /cyg

## mount -c and mount -a switch off posix=0, the default of the cygdrive prefix

- Line 523, low, ran on Windows.
- Problem: pathnames.xml says that posix=0 is the default for the cygdrive prefix, and the DLL sets MOUNT_NOPOSIX before it reads the options of such a line. main() and from_fstab_line() in winsup/utils/path.cc start without that flag. So after mount -c or mount -a, the drives are case-sensitive if the administrator has set obcaseinsensitive to 0 in the registry; otherwise only the output of mount differs.
- Example: mount -c /mnt; mount shows "C: on /mnt/c type ntfs (binary,user,noumount,auto)". Expected: "(binary,posix=0,user,noumount,auto)", as with "none /mnt cygdrive binary,user 0 0" in fstab at startup.
- Fix: With -c, set flags to MOUNT_NOPOSIX before CW_CVT_MNT_OPTS reads the options, so that -o posix=1 can still clear it. Do the same for the type cygdrive in from_fstab_line() of winsup/utils/path.cc.
- Also in: utils/path.cc
- Run: `./run utils-mount/{second,posix0}.sh`
- Printed:

		BUG: mount -c /mnt: 'C: on /mnt/c type ntfs (binary,user,noumount,auto)', expected 'C: on /mnt/c type ntfs (binary,posix=0,user,noumount,auto)' as with 'none /mnt cygdrive binary,user 0 0' in fstab

## mount -o OPTION POSIXPATH and mount -o OPTION -a silently ignore the option

- Line 368, low, ran on Windows.
- Problem: do_mount_from_fstab() doesn't get the flags from -o, so they have no effect, and nothing says so. mount -a -o OPTION is a usage error, but the check in line 306 only works if -a comes first. On Linux, the options are added to those of fstab.
- Example: With "C:/one /one2 ntfs binary 0 0" in fstab, mount -o noacl /one2 exits with 0, but /one2 is mounted with (binary,user). Expected: noacl is set, or an error.
- Fix: After parsing all arguments, call usage() if `*options` is set and the command is -a or has only a POSIX path.
- Run: `./run utils-mount/{second,ignored}.sh`
- Printed:

		BUG: mount -o noacl /one2: status 0, and /one2 is mounted with (binary,user), expected noacl or an error

## do_mount() writes past devtmp if the Windows path has short components

- Line 86, low, ran on Windows.
- Problem: devtmp has 1 + 2 * strlen (dev) bytes, but the loop appends 3 bytes for each slash, and up to 2 more follow. So even "C:/" needs 9 bytes, but gets 7. With real paths, this only hits padding and the unused statbuf, but with more than about 100 consecutive slashes, it overwrites the return address and then the argument itself.
- Example: mount "C:<500 slashes>Windows" /w exits with 0, but mounts nothing; with 260 slashes, it crashes. Expected: C:/Windows on /w. The same lines in a Linux program with -fsanitize=address report a dynamic-stack-buffer-overflow already for "C:/".
- Fix: Make devtmp 3 + 4 * strlen (dev) bytes long.
- Run: `./run utils-mount/slashes.sh`
- Printed:

		BUG: mount C:, 260 slashes and Windows, /w: status 139, mounted: 'C:/Windows on /w type ntfs (binary,user)', expected 0 and 'C:/Windows on /w'

## mount -a and mount POSIXPATH crash if fstab has hundreds of lines

- Line 132, low, ran on Windows. The list has it at winsup/utils/path.cc:353, because [that file](../utils-path/bugs.md) has the same bug.
- Problem: from_fstab() never checks whether mount_table, which has 255 entries, is full. Further lines overwrite the variables behind it, and after some more of them, the program crashes. The DLL only takes 64 mounts, but it reports that properly.
- Example: /etc/fstab has 400 lines with different paths: mount /nonexist, and also mount -a, die from a segmentation fault. Expected: an error message ("can't find ..." or "Too many mount entries").
- Fix: End the loop in from_fstab() when m reaches the end of mount_table, and print a message.
- Also in: utils/path.cc
- Run: `./run utils-mount/{second,manylines}.sh`
- Printed:

		BUG: mount /nonexist with 400 lines in fstab: status 139, prints '', expected an error message

## What else was checked

I checked all of mount.cc, the part of utils/path.cc that is compiled into it, and the mount code of the DLL that it calls, and ran every bug on Windows, mostly in a second small Cygwin with its own fstab. These suspicions were wrong: the notexec default for remote shares works, spaces and non-ASCII paths survive mount -m, a prefix of "/" is handled, and fstab lines below the cygdrive prefix are documented as not working. Too small to report: mount -f or mount -o X without paths says "too many arguments", and `\\?\UNC\` paths don't get the notexec default. I could not test remote servers with non-ASCII names, where GetDriveTypeA() might not recognize a share.
