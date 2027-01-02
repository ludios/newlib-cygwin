# Bugs found in winsup/cygwin/sec/base.cc

[README.md](../README.md) explains this.

## New files in Windows-made directories get mode 0604 instead of 0644 (set_created_file_access)

- Line 487, high, ran on Windows.
- Problem: In a directory whose inheritable entries are only SYSTEM, Administrators and the user, as in C:\Users\NAME, get_posix_access() computes the ACL mask (CLASS_OBJ) from the group permissions before it replaces these with what the umask allows. So the mask is empty, set_created_file_access() stores it, and the group gets nothing, although others get access. The cause is the order in sec/acl.cc (lines 1134-1142 and 1217-1226): commit a8716448cecc fixed it, and commit 0e6d36766c83 (2025-01-15) undid that.
- Example: umask 022; touch a; mkdir d, directly below C:\Users\NAME. Actual modes: 0604 and 0705. Expected: 0644 and 0755.
- Fix: In get_posix_access() in sec/acl.cc, move the "if (just_created)" block to right after the loops that merge permissions, before the CLASS_OBJ entry is made. With a changed DLL, this gave 0644 and 0755.
- Run: `./run sec-base/umaskmask.c`
- Printed:

		BUG: open (, O_CREAT, 0666) with umask 022: mode is 0604, expected 0644

## mkdir() as SYSTEM ignores the mode, and chmod() of the directory always fails

- Line 523, high, ran on Windows.
- Problem: If the owner of a directory is SYSTEM or Administrators and has a second entry in the ACL, get_posix_access() returns that entry as type USER. set_posix_access() refuses such accounts as USER since commit 98112b9f6f90, so add_access_denied_ace() or add_access_allowed_ace() gets a NULL SID and fails. set_created_file_access() then leaves the inherited permissions in place, which nobody notices, and each later chmod() or chown() fails with EACCES (the cause is in sec/acl.cc, lines 927, 996 and 263-272).
- Example: A service that runs as SYSTEM calls mkdir ("dir", 0700) where SYSTEM, CREATOR OWNER and Users have inheritable entries, as in C:\ProgramData. Actual: mode 0750, Users can read it, and chmod 700 says "Permission denied". Expected: mode 0700. Also, as administrator in a directory that inherits `C:\'s` entries: chown SYSTEM:SYSTEM x; chmod 640 x fails.
- Fix: In get_posix_access() in sec/acl.cc, replace both "type = USER;" for the owner's second entry with "id = ace_sid.get_id (TRUE, &type, &cldap);", so that these accounts become GROUP entries, as they are everywhere else. With a changed DLL, mkdir() and chmod() then worked.
- Run: `T=60 ADMIN=1 ./run sec-base/systemdir.sh`
- Printed:

		BUG: mkdir() of SYSTEM with umask 077: mode 750, expected 700; dir BUILTIN\Users:(I)(OI)(CI)(RX)

## rm on a terminal can't remove a running program, because access(W_OK) fails with EBUSY

- Line 649, medium, ran on Windows.
- Problem: check_file_access() really opens the file with the wanted access. If the file is a running program or a loaded DLL, or another program has opened it without sharing, Windows returns STATUS_SHARING_VIOLATION, and access() fails with EBUSY although the permissions allow it. On a terminal, rm asks access() first and gives up, and mv asks whether to override the mode, though unlink() and rename() would work (since commit a0933cd17d19, December 2024).
- Example: ./prog.exe & rm prog.exe, on a terminal. Actual: "rm: cannot remove 'prog.exe': Device or resource busy". Expected: it gets removed, as on Linux and as without a terminal.
- Fix: Return 0 if the status is STATUS_SHARING_VIOLATION, because NTFS checks the permissions first. With a changed DLL, this worked, and a running program with mode 0555 still gave EACCES.
- Run: `./run sec-base/busyexe.c`
- Printed:

		BUG: "rm busycopy.exe" on a terminal: exit status 1, expected 0

## execvp() doesn't find app execution aliases such as winget; access() of symlinks fails

- Line 643, medium, ran on Windows.
- Problem: check_file_access() opens the file without FILE_OPEN_REPARSE_POINT. If the path is itself a reparse point that Windows can't follow, such as an app execution alias or a WSL symlink, NtOpenFile() returns STATUS_IO_REPARSE_TAG_NOT_HANDLED, which becomes EACCES. So find_exec() skips aliases in the PATH, and faccessat() with AT_SYMLINK_NOFOLLOW fails for Cygwin's normal symlinks (since commit a0933cd17d19, December 2024).
- Example: env winget --version, or xargs winget, with WindowsApps in the PATH. Actual: "env: 'winget': No such file or directory". Expected: the version, as with the full path or directly from bash. Also, faccessat (AT_FDCWD, symlink, R_OK, AT_SYMLINK_NOFOLLOW) returns -1 (EACCES) instead of 0 (symaccess.c in the same directory).
- Fix: If NtOpenFile() returns STATUS_IO_REPARSE_TAG_NOT_HANDLED, call it again with FILE_OPEN_REPARSE_POINT added. With a changed DLL, this fixed both cases, and native symlinks in the PATH still worked.
- Run: `./run sec-base/alias.sh`
- Printed:

		BUG: env winget --version: "env: 'winget': No such file or directory", expected "v1.30.320", as /cygdrive/c/Users/at/AppData/Local/Microsoft/WindowsApps/winget.exe prints

## cp -p and sed -i fail as administrator, because fchmod() gets EACCES

- Line 237, medium, ran on Windows.
- Problem: The options for NtOpenFile() in set_file_sd() and get_file_sd() (line 68) lack parentheses: "A | B | x ? C : 0" means "(A | B | x) ? C : 0". So FILE_OPEN_FOR_BACKUP_INTENT and FILE_OPEN_NO_RECALL are never used, and FILE_OPEN_REPARSE_POINT always is. Without the first, an administrator's privileges don't count, so fchmod(), fchown() and facl() of an open file that belongs to another user fail, while chmod() with its path works.
- Example: As administrator: cp -p a b, where a belongs to another user and has mode 0640. Actual: "cp: preserving permissions for 'b': Permission denied", exit status 1, and b keeps mode 0600. Expected: b has mode 0640. sed -i fails the same way.
- Fix: Put parentheses around "pc.is_known_reparse_point () ? FILE_OPEN_REPARSE_POINT : 0" in both functions, as syscalls.cc and disk_file.cc do. With a changed DLL, fchmod() and fchown() then worked.
- Run: `ADMIN=1 ./run sec-base/fdchmod.c`
- Printed:

		BUG: fchmod (fd, 0640) returned -1 (Permission denied), mode is 100600; expected 0 and 100640

## chown() and chmod() fail with EACCES instead of EPERM, so cp -p returns 1

- Line 251, medium, ran on Windows.
- Problem: If a normal user gives a file away, NtSetSecurityObject() in set_file_sd() fails with STATUS_INVALID_OWNER. local_includes/errmap.h (line 1316) has no errno for ERROR_INVALID_OWNER, so it becomes EACCES, while POSIX and Linux say EPERM. cp, mv and others ignore EPERM from chown(), but not EACCES. chmod() of another user's file also fails with EACCES instead of EPERM, because reopening it with WRITE_DAC is denied.
- Example: As a normal user: cp -p /cygdrive/c/Windows/win.ini x. Actual: "cp: failed to preserve ownership for 'x': Permission denied", exit status 1. Expected: no message and exit status 0, as on Linux for a file that belongs to root.
- Fix: Map ERROR_INVALID_OWNER to EPERM in errmap.h; with a changed DLL, this fixed chown() and cp -p. For chmod(), also return EPERM if opening the file with WRITE_DAC or WRITE_OWNER fails with STATUS_ACCESS_DENIED.
- Run: `./run sec-base/eperm.c`
- Printed:

		BUG: cp -p /cygdrive/c/Windows/win.ini eperm.f: exit status 1, expected 0

## access(W_OK | X_OK) fails for administrators, although each alone succeeds

- Line 633, low, ran on Windows.
- Problem: For a regular file, check_file_access() leaves out FILE_OPEN_FOR_BACKUP_INTENT as soon as X_OK is among the flags, so that the backup privilege doesn't make each file executable. But then the restore privilege doesn't count for W_OK in the same call either.
- Example: As administrator, for a file of another user with mode 0555: access (f, W_OK) and access (f, X_OK) return 0, but access (f, W_OK | X_OK) returns -1 (EACCES). Expected: 0, as for root on Linux.
- Fix: If W_OK and X_OK are both asked for a regular file, check W_OK in an open of its own with FILE_OPEN_FOR_BACKUP_INTENT, and X_OK in another one without it. (Tried.)
- Run: `ADMIN=1 ./run sec-base/accesswx.c`
- Printed:

		BUG: file of another user with mode 0555: access() with R_OK: 0, W_OK: 0, X_OK: 0, but W_OK | X_OK: -1 (errno 13), expected 0

## /proc/registry: wrong execute permissions in access() and stat()

- Line 673, low, ran on Windows.
- Problem: check_registry_access() checks X_OK as KEY_QUERY_VALUE on the key, also if the path is a value, so each readable value counts as executable although its mode has no x bit. The other way round, get_reg_attribute() (line 287) lets get_posix_access() read the rights of a key as those of a file, where x is 0x20, which is KEY_CREATE_LINK for a key. So stat() shows no x for users who may open and list the key.
- Example: access ("/proc/registry/HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows NT/CurrentVersion/ProductName", X_OK) returns 0, though the mode is 0440; expected -1 (EACCES). stat() of /proc/registry/HKEY_LOCAL_MACHINE gives mode 0544, expected 0555.
- Fix: Return EACCES for X_OK if the path is a value, and in fhandler_registry::fstat() derive the x bits of keys from the r bits, as fhandler_procsys::fstat() does.
- Run: `./run sec-base/regexec.c`
- Printed:

		BUG: a value has mode 100440, access (, X_OK) returned 0, expected -1

## What else was checked

I read all of sec/base.cc, its callers and the parts of sec/acl.cc that it uses, and tried each suspicion on Windows; the fixes for all bugs except the chmod() errno and the registry one also worked in a changed DLL. These turned out fine: fchmod() and fchown() after unlink() and with O_TMPFILE, setgid and sticky directories, umask in directories without extra entries, and the uninitialised mode in mqueue.cc, which nobody uses. get_reg_sd() and check_access() use `__seterrno()` after functions that don't set the last error, but I found no way to make them fail. Not settled: if owner and group are the same account, such as SYSTEM, a file with mode 0644 can show as 0744, which seems to come from sec/acl.cc line 1210 ignoring the mask.
