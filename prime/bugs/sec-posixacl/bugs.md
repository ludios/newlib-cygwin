# Bugs found in winsup/cygwin/sec/posixacl.cc

[README.md](../README.md) explains this.

## acl_extended_file() and acl_extended_fd() return 0 for files with an extended ACL

- Line 1048, high, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1240, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: `__acl_extended_fh()` calls facl (GETACLCNT, 0, NULL) and compares the result with 3. Without a buffer, get_posix_access() in sec/acl.cc (line 1257) returns whatever its variable pos held last, not the number of entries. For a file that is the slot of the entry for other::, which is 2, so the ACL never looks extended.
- Example: acl_set_file (f, ACL_TYPE_ACCESS, acl_from_text ("u::rw-,g::r--,g:545:rw-,m::rw-,o::r--")), then acl_extended_file (f): returns 0, expected 1. acl (f, GETACLCNT, 0, NULL) returns 2, although GETACL returns more entries.
- Fix: In get_posix_access() in sec/acl.cc, count the used entries of lacl (searchace for type 0) before "if (aclbufp)", so that the function returns the count without a buffer, too.
- Run: `./run sec-posixacl/extended.c`
- Printed:

		BUG: ACL of 5 entries (u::rw-,g::r--,g:545:rw-,m::rw-,o::r--): acl_extended_file() 0, acl_extended_fd() 0, expected 1

## acl_delete_entry() doesn't count deleted entries, so most later calls give wrong results

- Line 189, high, ran on Windows.
- Problem: acl_delete_entry() marks the entry with ACL_DELETED_TAG, but never increments acl->deleted. So acl_entries(), acl_size(), acl_cmp(), acl_equiv_mode() and acl_is_trivial_np() still count it, and acl_create_entry() never reuses it. acl_copy_ext() stores a count that is too large, and leaves the last entries of the caller's buffer uninitialized.
- Example: Delete the ACL_USER and ACL_MASK entries of u::rwx,u:1000:rwx,g::r-x,m::rwx,o::r-x. Then acl_entries() is 5 (expected 3), acl_cmp() with u::rwx,g::r-x,o::r-x is 1 (expected 0), and acl_copy_int() of what acl_copy_ext() wrote is an invalid ACL of 5 entries.
- Fix: Add ++acl_p->deleted in acl_delete_entry(). acl_equiv_mode() also has to skip deleted entries instead of testing acl->count != 3.
- Run: `./run sec-posixacl/delentry.c`
- Printed:

		BUG: acl_copy_ext() and acl_copy_int() give 5 entries, valid: no, expected 3, yes

## acl_from_text() with more than 2730 entries overflows a heap buffer

- Line 537, medium, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1925, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: `__aclfromtext()` in sec/acl.cc (lines 1892 to 1999) stores the entries in a buffer of 32 KB, which holds 2730 of them, and never checks pos. A text may have almost 64 KB, and an entry needs only 7 characters, so up to about 9300 entries fit into it. This overwrites the heap of the thread, and the text that is still being parsed if that lies behind the buffer. The text can come from elsewhere, such as an archive.
- Example: acl_from_text() with "u::rwx" 2800 times, separated by commas, in a thread that has called acl_to_text() before. It returns an ACL, and the next acl_cmp() ends the process with status 127. Expected: an ACL as on Linux, or an error.
- Fix: In the loop of `__aclfromtext()` in sec/acl.cc, fail with EINVAL if pos >= MAX_ACL_ENTRIES before writing to lacl[pos].
- Run: `./run sec-posixacl/overflow.c`
- Printed:

		BUG: after acl_from_text() with 2800 entries, the process ended with status 0x7f00, expected 0

## acl_get_fd() returns the ACL of another file if the permissions can't be read

- Line 598, medium, ran on Windows.
- Problem: The result of facl() goes into cnt, a uint16_t, so the check cnt < 0 is never true, and an error becomes 65535 entries. The function then reads its 32 KB buffer, and memory far behind it, as if it were an ACL. The buffer still holds the ACL that was read before. acl_set() has the same mistake with cnt_from_file (line 748).
- Example: opendir() a directory that the user may list, but whose permissions he may not read. facl (GETACL) fails with EACCES, but acl_get_fd (dirfd (d)) returns the ACL of the file that was queried before. Expected: NULL with EACCES.
- Fix: Make cnt, cnt_from_file and access_cnt int in fhandler_disk_file::acl_get() and acl_set().
- Run: `./run sec-posixacl/getfail.c`
- Printed:

		BUG: acl_get_fd_np (access): an ACL of 5 entries, u::rwx,g::---,g:545:rwx,m::rwx,o::---, expected NULL, Permission denied

## acl_get_file() returns an invalid ACL after a Windows program added an entry

- Line 598, medium, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1134, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: Files that are setuid, setgid or sticky, or have a mode such as 0475, have a special NULL SID entry, which makes get_posix_access() in sec/acl.cc treat the ACL as Cygwin's own. If icacls or the Explorer then adds a user or a group, the ACL has no mask, and line 1134 there only makes one up for other ACLs. So acl_valid() fails for what acl_get_file() returned, acl_to_text() fails with EINVAL, and getfacl and setfacl don't work with the file.
- Example: chmod 4755 f; icacls f /grant `'*S-1-5-32-545:(W)'`; getfacl f prints "getfacl: f: Invalid argument". Expected: a valid ACL with a mask, as for a file with mode 0755.
- Fix: In get_posix_access() in sec/acl.cc, also add a CLASS_OBJ (and DEF_CLASS_OBJ) entry for new-style ACLs that have USER or GROUP entries but no mask.
- Run: `./run sec-posixacl/nomask.c`
- Printed:

		BUG: mode 4755: acl_get_file() gives an ACL of 4 entries, invalid (Missing or wrong entry), text: Invalid argument, expected a valid one

## acl_equiv_mode() fails with EINVAL for every extended ACL instead of returning 1

- Line 988, medium, ran on Windows.
- Problem: acl_equiv_mode() treats every ACL that doesn't have exactly 3 entries as an error. According to its manual page and libacl, it returns 1 for a valid ACL that the mode can't express, and still stores the mode, with the mask as the bits of the group. Programs that check for -1 see an error for a normal ACL.
- Example: acl_equiv_mode (acl_from_text ("u::rwx,u:1000:rwx,g::r-x,m::rwx,o::r-x"), &m): returns -1 with EINVAL and leaves m alone. Expected: 1, and m is 0775.
- Fix: Loop over all entries as libacl does: collect the bits, remember the mask, set the result to 1 for ACL_USER, ACL_GROUP and ACL_MASK, skip deleted entries, and fail with EINVAL only for an unknown tag.
- Run: `./run sec-posixacl/equiv.c`
- Printed:

		BUG: acl_equiv_mode() -1, mode 0, Invalid argument, expected 1, 775, no error

## acl_to_text() reorders the program's ACL and refuses incomplete ones

- Line 549, medium, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1702, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: acl_to_text() and acl_to_any_text() pass acl->entry to `__acltotext()` in sec/acl.cc, whose line 1702 calls aclsort() on it. That sorts the entries in place. An acl_entry_t contains the index of its entry, so entries that the program holds become other ones. aclsort() also runs the Solaris check, which fails with EINVAL if an entry is missing or has been deleted.
- Example: Create the entries ACL_OTHER, ACL_GROUP_OBJ and ACL_USER_OBJ in this order, call acl_to_text(), then add rw to the entry of the owner: others get rw instead. acl_to_text() of an ACL with only user::--- fails with EINVAL; Linux prints it.
- Fix: With TEXT_IS_POSIX, let `__acltotext()` copy the entries that aren't deleted into a temporary buffer, and sort that with `__aclsort()`, which checks nothing.
- Run: `./run sec-posixacl/totext.c`
- Printed:

		BUG: after acl_to_text(), adding rw to the entry of the owner gives u::---,g::---,o::rw-, expected u::rw-,g::---,o::---

## acl_from_text() refuses common texts such as "u::rwx,g::rx,o::r" and "user::rwx,group::r-x,other::r--"

- Line 537, medium, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1905, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: `__aclfromtext()` in sec/acl.cc only accepts long tags if the text has a newline, only short ones if it has none, and always exactly three characters of permissions. acl(5) allows long or short tags in both forms, permissions such as rx, r or -, blanks between the fields, and comments after #. So valid texts that work on Linux fail with EINVAL.
- Example: acl_from_text ("u::rwx,g::rx,o::r"), acl_from_text ("user::rwx") or acl_from_text ("u::rwx, g::r-x, o::r--"): NULL with EINVAL. Linux returns an ACL.
- Fix: For POSIX ACLs in `__aclfromtext()`, split at newlines and commas, try both tables of tags for each entry, skip blanks and comments, and let permfromstr() accept one or more of r, w, x and - in any order.
- Run: `./run sec-posixacl/fromtext.c`
- Printed:

		BUG: acl_from_text ("user::rwx,group::r-x,other::r--"): Invalid argument, expected an ACL

## acl_get_file() and acl_set_file() fail with ENOTSUP for FIFOs, and so does getfacl

- Line 563, medium, ran on Windows.
- Problem: Only fhandler_disk_file and fhandler_socket_local have their own acl_get() and acl_set(). A FIFO uses those of fhandler_base, which always fail with ENOTSUP. On Linux, FIFOs have ACLs like other files, and here acl() with GETACL does work for them.
- Example: mkfifo p; getfacl p prints "getfacl: p: Not supported". acl_get_file ("p", ACL_TYPE_ACCESS) returns NULL with ENOTSUP. Expected: an ACL.
- Fix: Give fhandler_fifo acl_get() and acl_set() methods that use a fhandler_disk_file made from pc, as fhandler_socket_local does.
- Run: `./run sec-posixacl/fifo.c`
- Printed:

		BUG: acl_get_file() of a FIFO: Not supported, expected an ACL

## acl_is_trivial_np() reports success without storing a result for empty or invalid ACLs

- Line 1178, medium, ran on Windows.
- Problem: The function only sets `*trivialp` if `__aclcheck()` finds no error, but returns 0 in any case. So the caller reads an uninitialized variable. FreeBSD, where the function is from, always sets it: 1 if the ACL has exactly 3 entries, otherwise 0.
- Example: int t; acl_is_trivial_np (acl_init (0), &t), or the same with the empty default ACL of a directory: returns 0, t is unchanged. Expected: t is 0.
- Fix: Drop the call of `__aclcheck()`, and always set `*trivialp` to acl->count - acl->deleted == MIN_ACL_ENTRIES.
- Run: `./run sec-posixacl/trivial.c`
- Printed:

		BUG: acl_is_trivial_np() of an empty ACL returns 0, *trivialp is unchanged, expected 0 or -1 with errno

## acl_get_file() and acl_set_file() leak an fhandler for each invalid path

- Line 691, low, ran on Windows.
- Problem: If the path can't be resolved, e.g. with ENOTDIR, build_fh_name() returns an fhandler that only contains the error. `__acl_get_file()` and `__acl_set_file()` (line 865) then return without deleting it. The memory is in the cygheap, which child processes get a copy of.
- Example: acl_get_file ("file/x", ACL_TYPE_ACCESS) in a loop, where file is a regular file: the process grows by about 400 to 500 bytes per call. stat() and acl() with the same path don't leak.
- Fix: Call delete fh after set_errno (fh->error ()) in both functions.
- Run: `./run sec-posixacl/leakfh.c`
- Printed:

		BUG: acl_get_file() of a path in a file (Not a directory) leaks 384 bytes per call, expected 0

## acl_delete_def_file() and ACL_TYPE_DEFAULT calls set wrong errnos for missing and regular files

- Line 589, low, ran on Windows.
- Problem: acl_get() and acl_set() fail with ENOTDIR if the path is no directory, before they notice that it doesn't exist. So a missing file gives ENOTDIR instead of ENOENT. For an existing file that isn't a directory, Linux and the manual page say EACCES, and acl_delete_def_file() succeeds there.
- Example: acl_delete_def_file ("missing"): ENOTDIR, expected ENOENT. acl_get_file ("regular-file", ACL_TYPE_DEFAULT): ENOTDIR, expected EACCES.
- Fix: In fhandler_disk_file::acl_get() and acl_set(), fail with ENOENT if !pc.exists () first, then with EACCES for what isn't a directory. Let acl_set() succeed there if the default ACL is empty.
- Run: `./run sec-posixacl/noent.c`
- Printed:

		BUG: acl_delete_def_file (missing file): Not a directory, expected No such file or directory

## acl_from_text() accepts an entry without permissions, and takes those of an earlier text

- Line 537, low, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1944, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: If the last entry has a qualifier but no second colon, `__aclfromtext()` in sec/acl.cc (line 1943) steps over the end of the string. It then reads the permissions from what an earlier call left in the same buffer. So a malformed text can give an ACL with permissions that nobody wrote.
- Example: acl_from_text ("u::rwx,g::r-x,m::rwx,o::r-x,u:1000:rwx"), then the same text without the last ":rwx": returns an ACL where user 1000 has rwx. Expected: NULL with EINVAL.
- Fix: After strchrnul() in `__aclfromtext()` in sec/acl.cc, fail with EINVAL if `*bufp` isn't a colon.
- Run: `./run sec-posixacl/stale.c`
- Printed:

		BUG: acl_from_text ("...,u:1000"): u::rwx,u:Other Organization:rwx,g::r-x,m::rwx,o::r-x, expected Invalid argument

## acl_set_fd(), acl_get_fd() and acl_extended_fd() work with O_PATH descriptors instead of failing with EBADF

- Line 1204, low, ran on Windows.
- Problem: None of the three functions checks for O_PATH, except for sockets. So acl_set_fd() changes the permissions of a file through a descriptor that must not allow that. Linux returns EBADF, and so does Cygwin's own facl().
- Example: fd = open (f, O_PATH); acl_set_fd (fd, acl_from_mode (0600)): returns 0 and changes the file. Expected: -1 with EBADF.
- Fix: Check cfd->get_flags () & O_PATH in acl_get_fd_np(), acl_set_fd_np() and acl_extended_fd(), as facl() does. The checks in the socket classes can go then.
- Run: `./run sec-posixacl/opath.c`
- Printed:

		BUG: acl_set_fd() with an O_PATH descriptor: success, expected Bad file descriptor

## acl_check() stores the wrong index for a duplicate entry

- Line 903, low, ran on Windows. The list has it at winsup/cygwin/sec/acl.cc:1387, because [that file](../sec-acl/bugs.md) has the same bug.
- Problem: For a duplicate ACL_USER or ACL_GROUP entry, `__aclcheck()` in sec/acl.cc (lines 1387 and 1434) searches the rest of the array, and stores the position relative to that rest. acl_check() passes it on in `*last`. aclcheck() has the same fault.
- Example: acl_check() of u::rwx,u:1000:r-x,u:1001:r-x,u:1001:r--,g::r-x,m::rwx,o::r-x: last is 0. Expected: 3 (as on Linux), the index of the second entry for user 1001.
- Fix: Store pos + 1 + pos2 in both places in `__aclcheck()` in sec/acl.cc.
- Run: `./run sec-posixacl/checkdup.c`
- Printed:

		BUG: acl_check() 5 (Duplicate entries), last 0, expected 5, 2 or 3

## acl_check() says that an empty ACL is valid

- Line 901, low, ran on Windows.
- Problem: acl_check() skips the check if the ACL has no entries, and returns 0. libacl returns ACL_MISS_ERROR, because the three required entries are missing. Cygwin's acl_valid() fails for the same ACL, and acl_set_file() refuses it as an access ACL.
- Example: acl_check (acl_init (0), &last): returns 0. Expected: ACL_MISS_ERROR.
- Fix: Remove the test acl->count != 0 in acl_check().
- Run: `./run sec-posixacl/checkdup.c`
- Printed:

		BUG: acl_check() of an empty ACL: 0, acl_valid() -1, expected 7, -1

## acl_to_text() of an empty ACL returns a newline instead of an empty string

- Line 552, low, ran on Windows.
- Problem: acl_to_text() asks `__acltotext()` for a newline at the end (TEXT_END_SEPARATOR), which that also adds if there are no entries. So the text of a directory without a default ACL isn't empty, and its length is 1. Linux and FreeBSD return an empty string.
- Example: acl_to_text (acl_get_file (dir, ACL_TYPE_DEFAULT), &len) for a directory without a default ACL: "\n" and 1. Expected: "" and 0.
- Fix: In `__acltotext()` in sec/acl.cc, only add the last separator if something has been written, i.e. if first is false.
- Run: `./run sec-posixacl/totext.c`
- Printed:

		BUG: acl_to_text() of an empty ACL gives 1 bytes, expected 0

## acl_get_fd_np() accepts any ACL type instead of failing with EINVAL

- Line 1165, low, ran on Windows.
- Problem: acl_get_file() and acl_set_fd_np() check the type, but acl_get_fd_np() doesn't. fhandler_disk_file::acl_get() then treats every unknown type like ACL_TYPE_DEFAULT. So the caller gets an ACL, usually an empty one, instead of an error.
- Example: acl_get_fd_np (open (".", O_RDONLY), 99): returns an ACL. Expected: NULL with EINVAL.
- Fix: Copy the check of the type from acl_set_fd_np() to acl_get_fd_np().
- Run: `./run sec-posixacl/trivial.c`
- Printed:

		BUG: acl_get_fd_np (fd, 99): an ACL, expected Invalid argument

## acl_strip_np() leaks its copy of the ACL on success

- Line 1295, low, ran on Windows.
- Problem: acl_strip_np() makes a copy with acl_dup(), and only frees it if something fails. Each successful call leaks that copy. FreeBSD's version, where the code is from, still has the same leak.
- Example: acl_free (acl_strip_np (a, 1)) in a loop with an ACL of 5 entries: 112 bytes are lost per call. Expected: 0.
- Fix: Call acl_free (acl_old) before return (acl_new).
- Run: `./run sec-posixacl/stripleak.c`
- Printed:

		BUG: acl_strip_np() leaks 112 bytes per call, expected 0

## acl_free() leaks the entries of an ACL in programs with their own malloc()

- Line 83, low, ran on Windows.
- Problem: acl_free() recognizes an ACL by malloc_usable_size() and a magic number. If the program brings its own malloc(), Cygwin's malloc_usable_size() always returns 0. So acl_free() frees the block as if it were a text, and the array of entries is lost.
- Example: In a program that defines malloc(), free(), calloc() and realloc(), call acl_free (acl_from_mode (0755)) 100 times: 100 blocks remain. Expected: 0.
- Fix: Don't rely on malloc_usable_size(): let acl_to_text(), acl_to_any_text() and acl_get_qualifier() always allocate at least sizeof (`__acl_t`) zeroed bytes. Then acl_free() can read the magic number of any block that it may get.
- Run: `./run sec-posixacl/ownmalloc.c`
- Printed:

		BUG: 100 times acl_from_mode() and acl_free() leave 100 blocks, expected 0

## What else was checked

I read all of posixacl.cc and the parts of sec/acl.cc, fhandler/disk_file.cc and dtable.cc that it uses, and ran the same programs on Windows and, except for the FreeBSD functions and the Windows-only cases, with libacl 2.4.0 on Linux. Five of the bugs need their fix in sec/acl.cc, and the two about acl_to_text() belong mostly there; upstream's posixacl.cc is identical to this one. These suspicions were wrong or are intended: handle leaks, ACLs of socket files, default ACLs, and mode bits after acl_set_file() (a comment explains why setgid goes away with the default ACL), and acl_calc_mask() adds no mask to a minimal ACL, unlike Linux, which a comment states. I left out that acl_create_entry() loses the whole ACL at the 65536th entry, because no real program gets there, and that acl_get_perm() with several bits wants all of them, because the manual page doesn't define that.
