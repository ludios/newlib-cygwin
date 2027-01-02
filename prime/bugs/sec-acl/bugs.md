# Bugs found in winsup/cygwin/sec/acl.cc

[README.md](../README.md) explains this.

## acl(GETACL) returns invalid ACLs without a mask after Windows programs added entries

- Line 1134, high, ran on Windows.
- Problem: Once get_posix_access() has seen Cygwin's NULL SID ACE, it never makes a CLASS_OBJ entry itself, even if that ACE contains no mask and the ACL has USER or GROUP entries. The result has no mask, and aclsort() fails on it unnoticed, so it also stays unsorted. Then getfacl fails, chmod() returns 0 without changing the group's permissions, and set_posix_access() silently drops entries.
- Example: (1) chmod 2775 dir, where dir belongs to the group Users, then let cmd.exe create a file in it: getfacl and cp -p of that file fail with "Invalid argument", and chmod 664 makes its mode 0604. (2) chmod 2775 dir; icacls dir /grant Guest:(OI)(CI)(M): getfacl dir fails, chmod g-w dir returns 0 but the group can still write and Guest loses his access, and files that Cygwin creates there don't inherit Guest's entry. With mode 775 instead of 2775, inheriting works.
- Fix: Remember for the access and the default entries whether the NULL SID ACE had CYG_ACE_MASK_VALID. Collect class_perm and def_class_perm and make the CLASS_OBJ entries if it had not, instead of if !new_style. (Tried.)
- Run: `./run sec-acl/nomask.c`
- Printed:

		BUG: aclcheck() of what acl(GETACL) returned: 7 (expected: 0); BUG: chmod(0664) returned 0, then the mode is 0604 (expected: 0664)

## acl(GETACLCNT) returns a wrong count, and acl_extended_file() says 0 for extended ACLs

- Line 1240, high, ran on Windows.
- Problem: get_posix_access() only counts the entries if the caller passes a buffer. For GETACLCNT there is none, so it returns whatever index the variable pos had last. Commit 25e5824fb1c3 (January 2025) moved the count into the if block.
- Example: A file with 5 entries: acl(f, GETACLCNT, 0, NULL) returns 2, and acl(f, GETACL, ...) returns 5. The usual sequence of GETACLCNT, malloc() and GETACL with that count then fails. acl_extended_file() and acl_extended_fd() return 0 instead of 1.
- Fix: Move the searchace() that sets pos to the number of used entries out of the "if (aclbufp)" block.
- Run: `./run sec-acl/aclcount.c`
- Printed:

		BUG: GETACLCNT returns 2 (expected: 5, as GETACL does); BUG: acl_extended_file() returns 0 (expected: 1)

## If owner and group have the same SID, chmod 604 makes an invalid ACL

- Line 914, medium, ran on Windows.
- Problem: With Microsoft accounts, a file's owner and group are the same SID. If the group has fewer permissions than others, set_posix_access() adds a deny ACE after the group's allow ACE, which get_posix_access() takes for an additional USER entry. The ACL is then invalid, and the next chmod() doesn't change the group's permissions.
- Example: touch f; chmod 604 f (or 701); getfacl f fails with "Invalid argument". Then chmod 640 f succeeds, but the mode is 600. A second chmod 640 works. I simulated such an account with a line in /etc/group.
- Fix: Also treat the ACE as GROUP_OBJ if owner_eq_group is set, saw_group_obj is already true, and the ACE is an ACCESS_DENIED_ACE.
- Run: `./run sec-acl/ownergroup.sh`
- Printed:

		BUG: getfacl fails (expected: it prints the ACL); BUG: after chmod 640, the mode is 600 (expected: 640)

## acl_to_text() fails after acl_delete_entry(), and for ACLs that aren't complete

- Line 1702, medium, ran on Windows.
- Problem: `__acltotext()` calls aclsort(), which only accepts a complete Solaris ACL. So acl_to_text() and acl_to_any_text() return NULL with EINVAL if an entry was deleted, or one is still missing. aclsort() also reorders the caller's ACL, so acl_entry_t descriptors then refer to other entries. For an empty ACL, e.g. a missing default ACL, the result is "\n" instead of "".
- Example: acl_from_text("u::rwx,u:12345678:rwx,g::r-x,m::rwx,o::r--"), delete the user and the mask, then acl_valid() returns 0, but acl_to_text() returns NULL with EINVAL. Linux returns the three remaining lines, and also prints an ACL that only has one user entry.
- Fix: With TEXT_IS_POSIX, don't check the ACL: copy the entries that aren't deleted, sort the copy with `__aclsort()`, and print that. Add the last separator only if there are entries.
- Run: `./run sec-acl/totext.c`
- Printed:

		BUG: entries deleted: acl_to_text() returned NULL, errno 22 (expected: user::rwx\ngroup::r-x\nother::r--\n)

## acl_from_text() refuses valid texts such as user::rwx,group::r-x,other::r--

- Line 1905, medium, ran on Windows.
- Problem: `__aclfromtext()` only accepts long tags in texts with newlines, and only one-letter tags in texts with commas. It also needs exactly three permission characters, and allows no spaces and hardly any comments. acl(5) on Linux and the POSIX.1e draft allow both forms of the tags, permissions like rx, blanks, and comments in the long form. aclfromtext() refuses mask:rwx and other:r--, which is how Solaris writes them.
- Example: acl_from_text() returns NULL with EINVAL for "user::rwx,group::r-x,other::r--", "u::rwx\ng::r-x\no::r--\n", "u::rwx,g::rx,o::r" and "u::rwx, g::r-x, o::r--". Linux accepts all of them.
- Fix: Try the long and the short tag for each entry, make the second colon after mask and other optional, skip blanks and comments, and let permfromstr() accept each of r, w, x and - in any order until the end of the entry.
- Run: `./run sec-acl/fromtext.c`
- Printed:

		BUG: text 0: NULL, errno 22 (expected: mode 0754), and the same for texts 1 to 4; on Linux all five are ok

## acltomode() ignores the mask, and aclfrommode() changes GROUP_OBJ although there is a mask

- Line 1571, medium, ran on Windows.
- Problem: acltomode() first ORs the permissions of GROUP_OBJ into the mode, and then those that the mask leaves, which changes nothing. The manual page of Solaris says that with a mask, the mask's permissions are the group bits, as in st_mode. It also says that aclfrommode() doesn't modify GROUP_OBJ then. acltopbits() and aclfrompbits() have the same bug.
- Example: acltomode() for user::rwx,user:1:rwx,group::rwx,mask::r--,other::--- gives 0770 instead of 0740. With group::r--,mask::rwx it gives 0740 instead of 0770.
- Fix: In both functions, look for CLASS_OBJ first, and use it instead of GROUP_OBJ for the group bits if it exists.
- Run: `./run sec-acl/aclmode.c`
- Printed:

		BUG: group::rwx, mask::r--: acltomode() says 0770 (expected: 0740)

## Files that Windows programs create in a setgid directory have the setgid bit

- Line 819, medium, ran on Windows.
- Problem: The NULL SID ACE of a setgid directory contains the S_ISGID bit and is inherited by files, too. get_posix_access() takes the bit from it also for files. Files that Cygwin creates get a new ACL without it, but files of Windows programs keep the inherited one. On Linux, files never inherit this bit, and programs such as cp -p and tar copy it.
- Example: chmod 2755 dir; cmd /c "echo x > dir\f"; stat -c %a dir/f prints 2770. Expected: no 2000. tar shows -rwx--Sr-x for such a file.
- Fix: If the object isn't a directory and not just_created, ignore S_ISGID from a NULL SID ACE that has the INHERITED_ACE flag.
- Run: `./run sec-acl/setgidfile.c`
- Printed:

		BUG: directory 2755, file 2770 (expected: a file without 02000)

## acl() fails with ENOENT instead of ENOTDIR, ELOOP, ENAMETOOLONG or EFAULT

- Line 1280, low, ran on Windows.
- Problem: acl() checks fh->exists() before fh->error(). If the path couldn't be resolved, exists() is false, so the real error is never reported.
- Example: acl("file/x", GETACLCNT, 0, NULL) sets errno to ENOENT (expected: ENOTDIR), for a symlink to itself also ENOENT (ELOOP), for a name of 4999 characters (ENAMETOOLONG), and for NULL (EFAULT). stat() and acl_get_file() report the right ones.
- Fix: Check fh->error() first, and only then fh->exists().
- Run: `./run sec-acl/aclerrno.c`
- Printed:

		BUG: acl("aclerrno.f/x"): errno 2 (expected: 20, as stat())

## aclcheck() and acl_check() return a wrong index for a duplicate entry

- Line 1387, low, ran on Windows.
- Problem: `__aclcheck()` stores pos2 in `*which`, but pos2 counts from the entry after pos, not from the start of the ACL. Besides, searchace() also stops at an entry of type 0, which is then reported as a duplicate instead of an invalid entry. Lines 1383 and 1430 have this, for access and default entries.
- Example: aclcheck() with two entries for user 1 at the indexes 2 and 4 sets which to 1 (expected: 4). With an entry of type 0 after a USER entry, it returns DUPLICATE_ERROR (expected: ENTRY_ERROR).
- Fix: Store pos + 1 + pos2, and only report a duplicate if the type of the entry that was found is the same.
- Run: `./run sec-acl/aclwhich.c`
- Printed:

		BUG: entry 4 is a duplicate of entry 2: aclcheck() returned 5, which 1 (expected: 5, 4)

## acl(SETACL) with an unknown user or group says "Permission denied"

- Line 297, low, ran on Windows.
- Problem: If Windows has no SID for the id of a USER or GROUP entry, set_posix_access() goes on with a NULL SID. Adding the ACE then fails with an NT status that becomes EACCES. So programs report missing permissions, although the id is the problem.
- Example: acl(f, SETACL, ...) with an entry for uid 99999999 fails with EACCES. Expected: EINVAL, which chown() to that uid returns, from the same function.
- Fix: After the switch that collects the SIDs, set EINVAL and return NULL if aclsid[idx] is NO_SID.
- Run: `./run sec-acl/badid.c`
- Printed:

		BUG: acl(SETACL) for uid 99999999 returned -1, errno 13 (expected: -1, errno 22, as chown(): -1, errno 22)

## set_posix_access() uses freed memory after it looked up more than ten new accounts

- Line 298, low, ran on Windows with a changed DLL.
- Problem: owner, group and aclsid[] point into the cache of accounts. With every ten new accounts, pwdgrp::add_line() in uinfo.cc moves that cache and frees the old one, so the earlier pointers refer to freed memory. Usually the old SIDs are still there, but if another thread allocates a block of that size meanwhile, wrong SIDs end up in the file's ACL, or the call fails.
- Example: The first acl(SETACL) of a process with 20 group entries, with a DLL whose `_cfree()` overwrites the memory: it fails with EACCES. Expected: 0. With the unchanged DLL, 150 runs with other threads that open files didn't show it.
- Fix: Copy each SID into memory of its own, e.g. cygsid objects for owner and group and a tmp_pathbuf for the others, as soon as it was looked up.
- Printed:

		SETACL returned -1, errno 13; BUG: set 24 entries, got 8, 7 differ (expected: 0). The unchanged DLL prints ok.

## What else was checked

I read all of sec/acl.cc with its callers and helpers, and compared it with libacl on Linux and the libsec of illumos. Random ACLs, all modes, and random Windows ACLs without a NULL SID ACE otherwise survive a round trip, and with tentative fixes for the two bugs about rights, 2000 random ACLs gave exactly the POSIX rights. Wrong or harmless suspicions: the dead check for owner_eq_group at line 899, the misplaced parenthesis in `_CHK` (strlen (pw->pw_name + 1)), and the overflow in acecmp(). Not reported as bugs here: acl_calc_mask() adds no mask to a minimal ACL, unlike Linux, but a comment says so, and acl_delete_entry() in posixacl.cc never counts the deleted entry, so acl_entries() is too high; Samba and domains couldn't be tested.
