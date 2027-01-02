# Permissions and users

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/sec/acl.cc

[Programs and details](../../prime/bugs/sec-acl/bugs.md)

- 1134 (high): acl(GETACL) returns invalid ACLs without a mask after Windows programs added entries. Fix: Remember for the access and the default entries whether the NULL SID ACE had CYG_ACE_MASK_VALID. Collect class_perm and def_class_perm and make the CLASS_OBJ entries if it had not, instead of if !new_style. (Tried.) Also reported for sec/posixacl.cc:598. [nomask.c]
- 1240 (high): acl(GETACLCNT) returns a wrong count, and acl_extended_file() says 0 for extended ACLs. Fix: Move the searchace() that sets pos to the number of used entries out of the "if (aclbufp)" block. Also reported for fhandler/disk_file.cc:1060, sec/posixacl.cc:1048. [aclcount.c]
- 417 (medium): After chmod 444, the owner can still write if the ACL also has user:OWNER:rwx. Fix: Let the deny ACE of USER_OBJ also contain what a USER entry with the owner's SID allows and USER_OBJ doesn't. In the first deny loop, don't skip a GROUP entry with the owning group's SID. Tried: the rights of 2000 random ACLs were then the same as with POSIX. [ownerentry.c]
- 914 (medium): If owner and group have the same SID, chmod 604 makes an invalid ACL. Fix: Also treat the ACE as GROUP_OBJ if owner_eq_group is set, saw_group_obj is already true, and the ACE is an ACCESS_DENIED_ACE. [ownergroup.sh]
- 1702 (medium): acl_to_text() fails after acl_delete_entry(), and for ACLs that aren't complete. Fix: With TEXT_IS_POSIX, don't check the ACL: copy the entries that aren't deleted, sort the copy with `__aclsort()`, and print that. Add the last separator only if there are entries. Also reported for sec/posixacl.cc:549. [totext.c]
- 1905 (medium): acl_from_text() refuses valid texts such as user::rwx,group::r-x,other::r--. Fix: Try the long and the short tag for each entry, make the second colon after mask and other optional, skip blanks and comments, and let permfromstr() accept each of r, w, x and - in any order until the end of the entry. Also reported for sec/posixacl.cc:537. [fromtext.c]
- 1571 (medium): acltomode() ignores the mask, and aclfrommode() changes GROUP_OBJ although there is a mask. Fix: In both functions, look for CLASS_OBJ first, and use it instead of GROUP_OBJ for the group bits if it exists. [aclmode.c]
- 784 (medium): stat() reports mode 0000 for a file without a DACL, which everybody can access. Fix: Add S_IRWXU | S_IRWXG | S_IRWXO to attr before the goto. [nulldacl.c]
- 819 (medium): Files that Windows programs create in a setgid directory have the setgid bit. Fix: If the object isn't a directory and not just_created, ignore S_ISGID from a NULL SID ACE that has the INHERITED_ACE flag. [setgidfile.c]
- 1280 (low): acl() fails with ENOENT instead of ENOTDIR, ELOOP, ENAMETOOLONG or EFAULT. Fix: Check fh->error() first, and only then fh->exists(). [aclerrno.c]
- 1944 (low): acl_from_text() accepts an entry without permissions, and takes them from old memory. Fix: After strchrnul(), if `*bufp` is '\0', set EINVAL and return NULL. Also reported for sec/posixacl.cc:537. [garbage.c]
- 1387 (low): aclcheck() and acl_check() return a wrong index for a duplicate entry. Fix: Store pos + 1 + pos2, and only report a duplicate if the type of the entry that was found is the same. Also reported for sec/posixacl.cc:903. [aclwhich.c]
- 297 (low): acl(SETACL) with an unknown user or group says "Permission denied". Fix: After the switch that collects the SIDs, set EINVAL and return NULL if aclsid[idx] is NO_SID. [badid.c]
- 298 (low): set_posix_access() uses freed memory after it looked up more than ten new accounts. Fix: Copy each SID into memory of its own, e.g. cygsid objects for owner and group and a tmp_pathbuf for the others, as soon as it was looked up. Only shown with a changed DLL. [sids.c]

## winsup/cygwin/sec/posixacl.cc

[Programs and details](../../prime/bugs/sec-posixacl/bugs.md)

- 189 (high): acl_delete_entry() doesn't count deleted entries, so most later calls give wrong results. Fix: Add ++acl_p->deleted in acl_delete_entry(). acl_equiv_mode() also has to skip deleted entries instead of testing acl->count != 3. [delentry.c]
- 598 (medium): acl_get_fd() returns the ACL of another file if the permissions can't be read. Fix: Make cnt, cnt_from_file and access_cnt int in fhandler_disk_file::acl_get() and acl_set(). [getfail.c]
- 988 (medium): acl_equiv_mode() fails with EINVAL for every extended ACL instead of returning 1. Fix: Loop over all entries as libacl does: collect the bits, remember the mask, set the result to 1 for ACL_USER, ACL_GROUP and ACL_MASK, skip deleted entries, and fail with EINVAL only for an unknown tag. [equiv.c]
- 563 (medium): acl_get_file() and acl_set_file() fail with ENOTSUP for FIFOs, and so does getfacl. Fix: Give fhandler_fifo acl_get() and acl_set() methods that use a fhandler_disk_file made from pc, as fhandler_socket_local does. [fifo.c]
- 1178 (medium): acl_is_trivial_np() reports success without storing a result for empty or invalid ACLs. Fix: Drop the call of `__aclcheck()`, and always set `*trivialp` to acl->count - acl->deleted == MIN_ACL_ENTRIES. [trivial.c]
- 691 (low): acl_get_file() and acl_set_file() leak an fhandler for each invalid path. Fix: Call delete fh after set_errno (fh->error ()) in both functions. [leakfh.c]
- 589 (low): acl_delete_def_file() and ACL_TYPE_DEFAULT calls set wrong errnos for missing and regular files. Fix: In fhandler_disk_file::acl_get() and acl_set(), fail with ENOENT if !pc.exists () first, then with EACCES for what isn't a directory. Let acl_set() succeed there if the default ACL is empty. [noent.c]
- 1204 (low): acl_set_fd(), acl_get_fd() and acl_extended_fd() work with O_PATH descriptors instead of failing with EBADF. Fix: Check cfd->get_flags () & O_PATH in acl_get_fd_np(), acl_set_fd_np() and acl_extended_fd(), as facl() does. The checks in the socket classes can go then. [opath.c]
- 901 (low): acl_check() says that an empty ACL is valid. Fix: Remove the test acl->count != 0 in acl_check(). [checkdup.c]
- 552 (low): acl_to_text() of an empty ACL returns a newline instead of an empty string. Fix: In `__acltotext()` in sec/acl.cc, only add the last separator if something has been written, i.e. if first is false. [totext.c]
- 1165 (low): acl_get_fd_np() accepts any ACL type instead of failing with EINVAL. Fix: Copy the check of the type from acl_set_fd_np() to acl_get_fd_np(). [trivial.c]
- 1295 (low): acl_strip_np() leaks its copy of the ACL on success. Fix: Call acl_free (acl_old) before return (acl_new). [stripleak.c]
- 83 (low): acl_free() leaks the entries of an ACL in programs with their own malloc(). Fix: Don't rely on malloc_usable_size(): let acl_to_text(), acl_to_any_text() and acl_get_qualifier() always allocate at least sizeof (`__acl_t`) zeroed bytes. Then acl_free() can read the magic number of any block that it may get. [ownmalloc.c]
- Listed elsewhere: 1048 (sec/acl.cc:1240, aclcount.c), 598 (sec/acl.cc:1134, nomask.c), 549 (sec/acl.cc:1702, totext.c), 537 (sec/acl.cc:1905, fromtext.c), 537 (sec/acl.cc:1944, garbage.c), 903 (sec/acl.cc:1387, aclwhich.c).

## winsup/cygwin/sec/base.cc

[Programs and details](../../prime/bugs/sec-base/bugs.md)

- 487 (high): New files in Windows-made directories get mode 0604 instead of 0644 (set_created_file_access). Fix: In get_posix_access() in sec/acl.cc, move the "if (just_created)" block to right after the loops that merge permissions, before the CLASS_OBJ entry is made. With a changed DLL, this gave 0644 and 0755. [umaskmask.c]
- 649 (medium): rm on a terminal can't remove a running program, because access(W_OK) fails with EBUSY. Fix: Return 0 if the status is STATUS_SHARING_VIOLATION, because NTFS checks the permissions first. With a changed DLL, this worked, and a running program with mode 0555 still gave EACCES. [busyexe.c]
- 643 (medium): execvp() doesn't find app execution aliases such as winget; access() of symlinks fails. Fix: If NtOpenFile() returns STATUS_IO_REPARSE_TAG_NOT_HANDLED, call it again with FILE_OPEN_REPARSE_POINT added. With a changed DLL, this fixed both cases, and native symlinks in the PATH still worked. [alias.sh]
- 237 (medium): cp -p and sed -i fail as administrator, because fchmod() gets EACCES. Fix: Put parentheses around "pc.is_known_reparse_point () ? FILE_OPEN_REPARSE_POINT : 0" in both functions, as syscalls.cc and disk_file.cc do. With a changed DLL, fchmod() and fchown() then worked. [fdchmod.c]
- 251 (medium): chown() and chmod() fail with EACCES instead of EPERM, so cp -p returns 1. Fix: Map ERROR_INVALID_OWNER to EPERM in errmap.h; with a changed DLL, this fixed chown() and cp -p. For chmod(), also return EPERM if opening the file with WRITE_DAC or WRITE_OWNER fails with STATUS_ACCESS_DENIED. [eperm.c]
- 633 (low): access(W_OK | X_OK) fails for administrators, although each alone succeeds. Fix: If W_OK and X_OK are both asked for a regular file, check W_OK in an open of its own with FILE_OPEN_FOR_BACKUP_INTENT, and X_OK in another one without it. (Tried.) [accesswx.c]
- 673 (low): /proc/registry: wrong execute permissions in access() and stat(). Fix: Return EACCES for X_OK if the path is a value, and in fhandler_registry::fstat() derive the x bits of keys from the r bits, as fhandler_procsys::fstat() does. [regexec.c]

## winsup/cygwin/uinfo.cc

[Programs and details](../../prime/bugs/uinfo/bugs.md)

- 332 (high): cuserid() writes names of more than 8 bytes beyond a buffer of L_cuserid bytes. Fix: Copy with strlcpy (src, login, L_cuserid), and store an empty string if getlogin() returns NULL. [cuserid.c]
- 578 (medium): A process dies with a fatal error after looking up about 11560 users or 14028 groups. Fix: Let the Cygwin heap allocate larger blocks (NBUCKETS and bucket_val in mm/cygheap.cc), or empty this cache instead of aborting when crealloc() fails. [bigcache.c]
- 2008 (medium): The user of an IIS application pool has no passwd entry when looked up by SID. Fix: Remove the early break for SECURITY_APPPOOL_ID_BASE_RID, or only take it if is_group () is true. [iis.c]
- 2909 (medium): With cygserver running, "db_home: env" and the group CurrentSession describe cygserver, not the caller. Fix: Don't ask cygserver for what depends on the caller: logon SIDs, the ids 0xffe to 0x1003 and their names, and the process's own user if home_scheme contains NSS_SCHEME_ENV. [envhome.sh]
- 1574 (medium): getpwent() and getgrent() stop at the first empty or invalid line of the file. Fix: In enumerate_file() in passwd.cc, read lines in a loop until one gives an entry or rl.gets() returns NULL. Also in passwd.cc. [blankline.c]
- 712 (medium): Only the first domain of "db_enum: domain1 domain2" is enumerated. Fix: In nss_db_enum_tdom() in local_includes/pwdgrp.h, continue with td = wcschr (td, L'\0') + 1. Also in local_includes/pwdgrp.h. Shown with a copy of the code on Linux. [tdom.c]
- 2197 (medium): getpwuid(4096) returns the current user, whose uid is another one. Fix: For ID_arg, remember the requested id, and return NULL at the end of fetch_account_from_windows() if the computed uid differs from it. [otherid.c]
- 1706 (low): A new /etc/passwd is never read after two lookups while the file was missing. Fix: Set last_modified to 1 instead of 0 when the file disappears: a new file is still newer than that, and the next failure doesn't look like the first one. [recreate.c]
- 2262 (low): getgrgid() doesn't find groups such as "Window Manager Group" by their own gid. Fix: Use arg.id & 0xfff as the RID for ids from 0x40000 to 0x5ffff. The special case for 0x53000 isn't needed then. [winmgr.c]
- 2339 (low): db_home in /etc/nsswitch.conf has no effect on SYSTEM for other users' processes. Fix: Also call get_home() if acc_type is SidTypeWellKnownGroup and the SID is well_known_system_sid. [syshome.sh]
- 2058 (low): getpwnam("sysTEM") caches the account under the name as the caller wrote it. Fix: After LookupAccountNameW() succeeded, call LookupAccountSidW() with the SID that it found, and use the name from there. [case.c]
- 1466 (low): add_domain() leaves the flags of a new trusted domain uninitialized. Fix: Clear the new entry with memset() before setting its fields, or set new_tdom->Flags to 0. Only read.
