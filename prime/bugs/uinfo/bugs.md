# Bugs found in winsup/cygwin/uinfo.cc

[README.md](../README.md) explains this.

## cuserid() writes names of more than 8 bytes beyond a buffer of L_cuserid bytes

- Line 332, high, ran on Windows.
- Problem: cuserid() copies the login name with strcpy(), but `<stdio.h>` says with L_cuserid that a buffer of 9 bytes is enough. Every longer name, such as "Administrator", overwrites the memory behind the buffer. It also crashes if getlogin() returns NULL.
- Example: char buf[L_cuserid]; cuserid (buf); as the user "administrator": 14 bytes are written. Expected: at most 9; glibc cuts the name to 8 characters.
- Fix: Copy with strlcpy (src, login, L_cuserid), and store an empty string if getlogin() returns NULL.
- Run: `./run uinfo/cuserid.c`
- Printed:

		BUG cuserid (char[L_cuserid = 9]) wrote 14 bytes, "administrator", expected at most 9, "administ"

## A process dies with a fatal error after looking up about 11560 users or 14028 groups

- Line 578, medium, ran on Windows.
- Problem: add_line() keeps all cached accounts in one block, which it enlarges with crealloc_abort(). The Cygwin heap can't allocate blocks of more than 1.5 MB, so the process ends with "fatal error - crealloc would have returned NULL". Entries are never removed from the cache, and child processes inherit it.
- Example: getpwuid() for 11560 different users, e.g. by "ls -l" or a backup program on a file server with that many owners: the process ends. Expected: it goes on. Calling getpwuid (4096) 11560 times does it, too, because each call adds an entry.
- Fix: Let the Cygwin heap allocate larger blocks (NBUCKETS and bucket_val in mm/cygheap.cc), or empty this cache instead of aborting when crealloc() fails.
- Run: `T=100 ./run uinfo/bigcache.c`
- Printed:

		BUG getpwuid() of 20000 users ended with status 0x1 at number 11560

## The user of an IIS application pool has no passwd entry when looked up by SID

- Line 2008, medium, ran on Windows.
- Problem: For SIDs that begin with S-1-5-82, the code skips LookupAccountSidW(), because Windows can't name one special group of that kind. But it can name the pool users themselves, and the code further down for an unnamed SID returns NULL for passwd entries. Commit e04891d67ac7 broke this; e9dd5d8f2585 had made getpwuid (getuid ()) work for such processes, which otherwise have the uid -1.
- Example: Look up the SID of `"IIS APPPOOL\\uinfotest"`, as each process of that user does when it starts: LookupAccountSid() knows the name, but Cygwin returns no entry. Expected: an entry with uid 0x1002 or one computed from the SID.
- Fix: Remove the early break for SECURITY_APPPOOL_ID_BASE_RID, or only take it if is_group () is true.
- Run: `CC_ARGS=-ladvapi32 ./run uinfo/iis.c; ADMIN=1 T=60 ./run uinfo/iis.sh`
- Printed:

		BUG Windows knows S-1-5-82-11-22-33-44-55 as IIS APPPOOL\uinfotest, but Cygwin finds no passwd entry for it, expected one

## With cygserver running, "db_home: env" and the group CurrentSession describe cygserver, not the caller

- Line 2909, medium, ran on Windows.
- Problem: All accounts are first requested from cygserver, also those whose answer depends on the process that asks. For "db_home: env" in /etc/nsswitch.conf, cygserver uses its own environment, or the default /home/USER if it runs as another user such as SYSTEM. It also compares logon SIDs with its own session, so "id" shows 4094(OtherSession) instead of 4095(CurrentSession).
- Example: "db_home: env", cygserver running, and a new process tree with HOME=/myhome: getpwuid (getuid ())->pw_dir is /servershome, the HOME of cygserver. Expected: /myhome, as without cygserver.
- Fix: Don't ask cygserver for what depends on the caller: logon SIDs, the ids 0xffe to 0x1003 and their names, and the process's own user if home_scheme contains NSS_SCHEME_ENV.
- Run: `T=60 ./run uinfo/envhome.sh`
- Printed:

		BUG with HOME=/myhome and "db_home: env", the home directory is /servershome, expected /myhome

## Only the first domain of "db_enum: domain1 domain2" is enumerated

- Line 712, medium, ran on Linux.
- Problem: nss_init_line() turns the domains into strings that follow each other, each with its own terminating null character. nss_db_enum_tdom() in local_includes/pwdgrp.h steps to that null character, but not past it, so its loop ends after the first domain. "mkpasswd -d A -d B" and mkgroup pass the same kind of list and are affected, too.
- Example: On a domain member, "db_enum: domain1.corp domain2.net" (as in the manual) and getpwent(): only the accounts of domain1.corp are returned. Expected: those of both domains.
- Fix: In nss_db_enum_tdom() in local_includes/pwdgrp.h, continue with td = wcschr (td, L'\0') + 1.
- Also in: local_includes/pwdgrp.h
- Run: `gcc -o /tmp/tdom uinfo/tdom.c && /tmp/tdom`
- Printed:

		BUG accounts of domain2 are not enumerated

## getpwuid(4096) returns the current user, whose uid is another one

- Line 2197, medium, ran on Windows.
- Problem: The ids 4096 and 4098 stand for Azure AD and IIS users, but the code takes the SID of the current user without checking that it is one. Some other ids, such as 66834 and 131616, are also converted to SIDs whose real id is different. Nothing compares the id of the result with the requested one, so unused ids seem to be taken, "chown 4096" means the current user, and each call adds another entry to the cache.
- Example: getpwuid (4096) as the local user "at" returns an entry with pw_uid 197608. Expected: NULL.
- Fix: For ID_arg, remember the requested id, and return NULL at the end of fetch_account_from_windows() if the computed uid differs from it.
- Run: `./run uinfo/otherid.c`
- Printed:

		BUG getpwuid (4096) returned "at" with pw_uid 197608, expected NULL

## A new /etc/passwd is never read after two lookups while the file was missing

- Line 1706, low, ran on Windows.
- Problem: When the file is missing, check_file() first sets last_modified to 0, and the second time takes this as "the file never existed" and ignores the file for good, also in child processes. The manual says that the old records only persist until a new file is created. Two failing attempts to read its attributes, e.g. on a network drive, have the same effect.
- Example: Remove /etc/passwd, call getpwnam() for two unknown users, create a new /etc/passwd with "new2", then getpwnam ("new2"): NULL. Expected: the entry, as after only one lookup.
- Fix: Set last_modified to 1 instead of 0 when the file disappears: a new file is still newer than that, and the next failure doesn't look like the first one.
- Run: `./run uinfo/recreate.c`
- Printed:

		BUG getpwnam() of a user in the new /etc/passwd, after 2 lookups without the file: NULL, expected an entry

## getgrgid() doesn't find groups such as "Window Manager Group" by their own gid

- Line 2262, low, ran on Windows.
- Problem: The manual says that S-1-5-X-RID and the id 0x1000 * X + RID are converted both ways. But the way back takes the lower 16 bits of the id as the RID, instead of the lower 12, so for an odd X or one that isn't a multiple of 16 a part of X gets into the RID. For one such group, 0x53000, there is already a special case.
- Example: The group S-1-5-90-0 has the gid 368640 (0x5a000), but getgrgid (368640) returns NULL in a process that hasn't cached it. S-1-5-65-1 is the same. Expected: "Window Manager Group".
- Fix: Use arg.id & 0xfff as the RID for ids from 0x40000 to 0x5ffff. The special case for 0x53000 isn't needed then.
- Run: `CC_ARGS=-ladvapi32 ./run uinfo/winmgr.c`
- Printed:

		BUG S-1-5-90-0 has the gid 368640, but getgrgid (368640) returned NULL, expected a group

## db_home in /etc/nsswitch.conf has no effect on SYSTEM for other users' processes

- Line 2339, low, ran on Windows.
- Problem: The home directory of SYSTEM only follows db_home if Windows reports the account as a user. Windows does that only for processes that run as SYSTEM themselves, and reports a well-known group to all others. So these get /home/SYSTEM, and the two kinds of processes disagree.
- Example: "db_home: /h/%U", then "getent passwd SYSTEM" as an ordinary user: /home/SYSTEM. Expected: /h/SYSTEM.
- Fix: Also call get_home() if acc_type is SidTypeWellKnownGroup and the SID is well_known_system_sid.
- Run: `./run uinfo/syshome.sh`
- Printed:

		BUG with "db_home: /h/%U", the home of SYSTEM is /home/SYSTEM, expected /h/SYSTEM

## getpwnam("sysTEM") caches the account under the name as the caller wrote it

- Line 2058, low, ran on Windows.
- Problem: LookupAccountNameW() ignores case and doesn't return the real name. For accounts of the local user database, the code fetches the right spelling, but for well-known ones, such as SYSTEM, it keeps the caller's. The entry stays in the cache of the process and its later children, so getpwuid() returns the wrong name, too.
- Example: getpwnam ("sysTEM"), then getpwuid (18): pw_name is "sysTEM" and pw_dir is /home/sysTEM. Expected: "SYSTEM" and /home/SYSTEM.
- Fix: After LookupAccountNameW() succeeded, call LookupAccountSidW() with the SID that it found, and use the name from there.
- Run: `./run uinfo/case.c`
- Printed:

		BUG after getpwnam ("sysTEM"), getpwuid (18) returned "sysTEM", home /home/sysTEM, expected "SYSTEM", /home/SYSTEM

## add_domain() leaves the flags of a new trusted domain uninitialized

- Line 1466, low, only read the code.
- Problem: On a domain member, add_domain() adds a domain that Windows hasn't listed as trusted, but never sets its Flags. fetch_posix_offset() reads them right afterwards. If the old content of the memory happens to contain DS_DOMAIN_PRIMARY, the offset stays 0, and users of that domain get their bare RID as uid, which can be that of another account.
- Example: A domain member where a user's domain isn't in the list of trusted domains, which a comment in the code says does happen: the uid can be e.g. 1234 instead of 0xfe500000 + 1234.
- Fix: Clear the new entry with memset() before setting its fields, or set new_tdom->Flags to 0.
- Printed:

		crealloc() doesn't clear memory, add_domain() sets all fields that are used later except Flags, and fetch_posix_offset() tests td->Flags & DS_DOMAIN_PRIMARY next.

## What else was checked

I read all of uinfo.cc and its callers in passwd.cc, grp.cc, environ.cc and cygserver, and tried ids, names, SIDs, nsswitch.conf and the passwd and group files on Windows, also as SYSTEM and with cygserver. These suspicions were wrong: too small domain name buffers (DNLEN is redefined as 31), empty values in the description field, a USERNAME of more than 256 characters, and threads that read the cache while it grows (no error in 12 short runs of a stress test). The VM has no domain, LDAP, Azure AD or IIS, so I only read the code for those, except that I had Windows name an IIS pool user temporarily, and ran the list of domains on Linux. I didn't test a local user with the same name as the computer, because that needs a new account in the shared VM; nothing in this code retries such a name on computers without a domain.
