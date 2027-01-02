# Bugs found in winsup/utils/umount.cc

[README.md](../README.md) explains this.

## umount -U removes no user mounts at all, but exits with status 0

- Line 130, high, ran on Windows.
- Problem: remove_all_user_mounts() looks for user mounts by comparing the start of mnt_type with "user". Since commit 90c2ba780613 of 2007, getmntent() puts the filesystem there ("ntfs", "vfat", ...), and "user" is one of the options in mnt_opts. So the condition is never true, and the only option of umount that does any work silently does nothing.
- Example: mount C:/x /u1; mount C:/x /u2; umount -U. Actual: no output, status 0, and both mounts are still there. Expected, and documented in winsup/doc/utils.xml: all user mount points are gone.
- Fix: Look for the whole option "user" in p->mnt_opts instead of p->mnt_type. A plain strstr() for ",user" is wrong: it also matches ",usertemp" of a system mount from /etc/fstab, where cygwin_umount() fails with EPERM and ends the loop. A copy with this fix (umountfix.cc in the same directory) removed all user mounts, also with such a usertemp line.
- Also in: utils/mount.cc
- Run: `./run utils-umount/removeuser.sh`
- Printed:

		BUG: after umount -U (status 0, output ''), 2 of 2 user mounts are still there, expected 0

## umount fails with "Invalid argument" for path spellings that mount accepts, e.g. /q//n

- Line 113, medium, ran on Windows.
- Problem: The path goes unchanged to cygwin_umount(), and mount_info::del_item() in winsup/cygwin/mount.cc only converts backslashes and removes trailing slashes before it compares the path with the mount table. But add_item() stores the path normalized, without double slashes, "." and "..". So a mount can't be removed with the same path that it was made with; umount() in the DLL has the same problem.
- Example: mount C:/x /q//n; umount /q//n (e.g. from a script that uses "$dir/n" with dir=/q/). Actual: "umount: /q//n: Invalid argument", status 1, and /q/n stays mounted. Expected: status 0. The same happens with /q/./n, /q/../n and /q/n/. ; on Linux, umount(8) accepted all these forms, and umount(2) those that I tried (q//n and q/./n).
- Fix: In mount_info::del_item() (winsup/cygwin/mount.cc), call normalize_posix_path() instead of slashify() for POSIX paths, as add_item() does, and return its error. With a DLL changed like that, all four forms work, and a path of 1,000,000 bytes fails with ENAMETOOLONG instead of overflowing the buffer.
- Run: `./run utils-umount/normpath.sh`
- Printed:

		BUG: mount DIR /q//n works (it is on /q/n ), but umount /q//n fails: 'umount: /q//n: Invalid argument', status 1, expected 0

## What else was checked

I read all of umount.cc and the mount table code in mount.cc that it uses, and ran every option, missing, extra and empty arguments, Windows paths, system mounts and cygdrive paths on Windows; apart from the two bugs, all of that worked. With a path of 800,000 bytes or more, umount prints nothing and exits with 0: del_item() in mount.cc copies the path into a buffer of 32768 bytes without a check, which the notes of the agent for mount.cc already list, so I didn't report it here. A suspected hang with long paths was only the time limit of my script. Relative paths and paths through symlinks also fail, unlike on Linux, but I left them out, because del_item() and add_item() both refuse relative paths on purpose, and umount documents only mount points from the table.
