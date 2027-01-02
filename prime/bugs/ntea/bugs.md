# Bugs found in winsup/cygwin/ntea.cc

[README.md](../README.md) explains this.

## On Samba shares, getxattr() returns the first attribute's value for every name

- Line 117, high, ran on Windows.
- Problem: read_ea() asks NtQueryEaFile() for one named attribute, or for the next one, and trusts that the answer fits. Samba ignores the name, the "single entry" flag and the position, and always sends all attributes (its source says "TODO: add filtering and index handling"), so read_ea() always takes the first one. A file without attributes gives STATUS_NO_EAS_ON_FILE, which read_ea() turns into success with 0 bytes, even if a name was asked for.
- Example: On a Samba share with user.one=1 and user.two=22: getxattr(f, "user.two") returns 1 byte "1" instead of "22", getxattr() of a missing name succeeds instead of failing with ENODATA, and listxattr() lists only user.one. setxattr(XATTR_CREATE) of a new name fails with EEXIST, and XATTR_REPLACE or removexattr() of a missing name succeeds.
- Fix: Walk the returned chain with the unused macro NEXT_FEA: for a name, look for the entry with that name; for a list, ask for all entries at once (ReturnSingleEntry FALSE) and walk them. If a name was given, turn STATUS_NO_EAS_ON_FILE into ENOATTR. A changed DLL that does this gave the right results on Samba 4.25 and on NTFS.
- Run: `ntea/samba.sh`
- Printed:

		BUG: user.one=1 user.two=22: getxattr("user.two") = 1 "1", expected 2 "22"; listxattr() = 9, expected 18; of a missing one: 1 (success), without any attributes: 0 (success), expected -1 (No data available); XATTR_CREATE of a new one: File exists, expected success

## listxattr() overflows the caller's buffer if an attribute name has 256 to 259 bytes

- Line 191, high, ran on Windows.
- Problem: "fea->EaNameLength += 5" adds the length of "user." to an 8-bit field, which wraps around for stored names of 251 to 254 bytes. The size that listxattr() reports is then 256 too small, the check against the buffer size passes, and stpcpy() writes up to 256 bytes behind the caller's buffer. setxattr() accepts such names (Linux allows at most 255 bytes including "user."), and a file from somebody else can have one.
- Example: Set an attribute whose name has 256 bytes. listxattr(f, NULL, 0) returns 1 instead of 257, and a second call with a buffer of 1 byte writes 257 bytes. "cp -a" of such a file aborts with "stack smashing detected".
- Fix: Compute the length in a size_t variable (fea->EaNameLength + 5) instead of changing the 8-bit field. Optionally also lower XATTR_NAME_MAX to 255, as on Linux.
- Run: `./run ntea/longname.c`
- Printed:

		BUG: listxattr() needs 1 bytes, expected 257; with a buffer of that size it returned 257 and changed 256 bytes behind it, expected 0

## setxattr() with more than 65535 bytes deletes or truncates the attribute and reports success

- Line 307, high, ran on Windows.
- Problem: write_ea() never checks the size, but stores it in the 16-bit field EaValueLength, so 65536 becomes 0, which deletes the attribute, and 100000 becomes 34464. The size of the buffer is computed in a 32-bit variable, so for sizes near 2^32 or (size_t) -1 alloca() gets a small number and memcpy() overwrites the stack. Linux fails with E2BIG above 64 KB.
- Example: setxattr(f, "user.a", v, 65536, 0) returns 0, and the old value is gone. With 100000 bytes it returns 0, and getxattr() then returns 34464 bytes. With the size (size_t) -1 the program crashes. Expected is -1 each time, with the old value kept.
- Fix: At the start of write_ea(), fail with E2BIG if size > XATTR_SIZE_MAX, and with ENOSPC if it is exactly 65536, because EaValueLength can't hold that.
- Run: `./run ntea/bigvalue.c`
- Printed:

		BUG: 65536 bytes: success, then getxattr() = -1 (No data available); 100000 bytes: success, then getxattr() = 34464; (size_t) -1 bytes: Segmentation fault; expected an error, and the old value (3 bytes)

## listxattr() returns 0 or a partial length instead of ERANGE if the buffer is too small

- Line 196, high, ran on Windows.
- Problem: When the next name doesn't fit, read_ea() sets errno to ERANGE, but leaves with ret as it is, which is the length of the names copied so far, not -1. So the caller sees success with an incomplete or empty list. Programs that try a small buffer first and retry on ERANGE silently lose attributes.
- Example: With user.one and user.two (18 bytes), listxattr(f, buf, 5) returns 0 and listxattr(f, buf, 12) returns 9. Expected is -1 with ERANGE both times.
- Fix: Set ret = -1 before `__leave` in that branch.
- Run: `./run ntea/erange.c`
- Printed:

		BUG: 2 attributes, 18 bytes: listxattr() with 5 bytes = 0, with 12 bytes = 9 (errno: Numerical result out of range), expected -1 (Numerical result out of range)

## listxattr() silently leaves out attributes when the file's attributes change or two threads list them

- Line 222, medium, ran on Windows.
- Problem: read_ea() fetches the list one entry per NtQueryEaFile() call and takes any error as the end of the list. If another process changes an attribute in between, the next call fails with STATUS_EA_CORRUPT_ERROR, and the partial list is returned as success. The position in the list belongs to the file handle, so two threads, or processes that share the descriptor, also take entries away from each other in flistxattr().
- Example: Process A repeats listxattr(f) while process B repeats setxattr() and removexattr() of user.tmp: many lists lack user.one, user.two or user.three, which never change. Two threads that call flistxattr() on the same descriptor get incomplete lists, too. Linux always returns complete lists.
- Fix: Get the whole list with one NtQueryEaFile() call (ReturnSingleEntry FALSE) and walk it with NEXT_FEA; a changed DLL that did this had 0 incomplete lists. Thousands of tiny attributes need about 96 KB, so use a larger buffer on STATUS_BUFFER_OVERFLOW.
- Run: `T=60 ./run ntea/listrace.c`
- Printed:

		BUG: incomplete lists without an error: 103 of 4000 from flistxattr() in 2 threads, 270 of 2000 from listxattr() while a process sets and removes another attribute, expected 0

## setxattr() doesn't follow symlinks

- Line 508, medium, ran on Windows.
- Problem: setxattr() resolves the path with PC_SYM_NOFOLLOW, like lsetxattr(), while getxattr(), listxattr() and removexattr() use PC_SYM_FOLLOW. With Cygwin's default symlinks, it fails with EACCES. With symlinks that are ordinary files (CYGWIN=winsymlinks:sys), it succeeds, but stores the attribute on the link, where getxattr() doesn't find it.
- Example: symlink("f", "l"); setxattr("l", "user.a", "1", 1, 0) fails with EACCES, or reports success without changing f. Expected is that f gets the attribute. "setfattr -n user.b -v 2 l" prints "Permission denied".
- Fix: Use PC_SYM_FOLLOW in setxattr(). (Tried.)
- Run: `./run ntea/follow.c`
- Printed:

		BUG: CYGWIN=winsymlinks:sys: setxattr() on a symlink: success, then getxattr() on its target: No data available, expected success

## llistxattr(), lgetxattr(), lsetxattr() and lremovexattr() fail on symlinks or act on their target

- Line 74, medium, ran on Windows.
- Problem: read_ea() and write_ea() open the path without FILE_OPEN_REPARSE_POINT, although symlinks are usually reparse points. Windows can't open Cygwin's default symlinks that way, so all four functions fail with EACCES. Native symlinks get followed by Windows, so the functions read and change the attributes of the target.
- Example: llistxattr() on a symlink returns -1 with EACCES, expected 0; "cp --preserve=all -P l l3" prints "listing attributes of 'l': Permission denied" for each symlink. With a native symlink n -> f, "setfattr -h -n user.onlink -v x n" puts the attribute on f.
- Fix: When opening by path, add FILE_OPEN_REPARSE_POINT if pc.is_known_reparse_point (), as sec/base.cc and syscalls.cc do. Tested with a changed DLL; NTFS can store attributes on such symlinks.
- Run: `./run ntea/lsymlink.c`
- Printed:

		BUG: llistxattr() on a symlink: -1 (Permission denied), expected 0; lgetxattr(): -1 (Permission denied), expected -1 (No data available)

## setxattr(XATTR_CREATE) overwrites an existing attribute if the file can't be read

- Line 290, low, ran on Windows.
- Problem: write_ea() checks whether the attribute exists with read_ea(), which needs the right to read the file's attributes. With XATTR_CREATE, every error of read_ea() counts as "doesn't exist", so with mode 0200 the old value is replaced. With XATTR_REPLACE and removexattr(), the same error makes the call fail with EACCES, although Linux only requires write permission.
- Example: chmod(f, 0200), then setxattr(f, "user.a", "new", 3, XATTR_CREATE) with an existing user.a returns 0 and changes it, expected EEXIST. removexattr(f, "user.b") fails with EACCES, expected success.
- Fix: With XATTR_CREATE, only go on if read_ea() failed with ENOATTR, and otherwise return its error. With removexattr(), go on if it failed with EACCES, and let NtSetEaFile() decide.
- Run: `./run ntea/unreadable.c`
- Printed:

		BUG: mode 0200: XATTR_CREATE of an existing attribute: success, its value is now "new", expected File exists and "old"; removexattr(): Permission denied, expected success

## setxattr() with a NULL value and a nonzero size stores bytes from the stack

- Line 279, low, ran on Windows.
- Problem: write_ea() takes a NULL value as the sign for removexattr(), but still uses the size. So if the attribute exists, it gets that many uninitialized bytes of the stack as its new value, and the call succeeds. Linux fails with EFAULT and changes nothing.
- Example: setxattr(f, "user.a", NULL, 8, 0) with an existing user.a returns 0, and the attribute then contains 8 old bytes of the stack. Expected is -1 with EFAULT.
- Fix: In write_ea(), fail with EFAULT if value is NULL and size isn't 0.
- Run: `./run ntea/nullvalue.c`
- Printed:

		BUG: setxattr() with the value NULL and the size 8: success, expected Bad address; the attribute is now 53 53 53 53 53 53 53 53, expected 31 32 33 34 35 36 37 38

## setxattr(XATTR_CREATE) succeeds in two processes at once

- Line 289, low, ran on Windows.
- Problem: write_ea() first looks whether the attribute exists, and then sets it in a separate call, without any lock. So two processes can both create the same attribute, and one of them loses its value. On Linux, the check and the change are one atomic step.
- Example: Two processes call setxattr(f, "user.a", "x", 1, XATTR_CREATE) at the same moment: both return 0 in about half of the tries. Expected is that one of them fails with EEXIST.
- Fix: Windows has no atomic call for this, so it takes a named mutex per file (volume and inode number) around the check and NtSetEaFile() in write_ea(). It may not be worth it.
- Run: `T=60 ./run ntea/createrace.c`
- Printed:

		BUG: 2 processes call setxattr (XATTR_CREATE) at once: both succeed in 15 of 30 tries, expected 0

## What else was checked

I checked every function of ntea.cc on NTFS, FAT32, a Windows share and a temporary Samba 4.25 server on aclank (removed again), and compared with Linux; the file is the same as upstream's, and the original DLL is back in place. Not bugs: handles don't leak after EFAULT, UTF-8 names survive on NTFS, Windows shares list everything, and refusing empty values (EINVAL) is unavoidable, because Windows can't store them. Small differences that I left out: getxattr() of a name with a character that NTFS forbids, such as `\"user.a:b\"`, fails with EINVAL instead of ENODATA; too long names give EINVAL instead of ERANGE; and the xattr calls on /cygdrive fail with ENOENT. Seen here, but not specific to this file: getxattr() and also stat() fail if the buffer is untouched MAP_NORESERVE memory, probably because exception::myfault() in exceptions.cc doesn't commit such pages.
