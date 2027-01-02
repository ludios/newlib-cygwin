# Bugs found in winsup/cygwin/uinfo.cc

[README.md](../README.md) explains this.

## getpwnam() and getgrnam() overflow the stack with long names if cygserver is running

- Line 2868, high, ran on Windows.
- Problem: The constructor of client_request_pwdgrp copies the name with stpcpy() and no length check into a request object on the stack, where it has 1024 bytes including a short header. Names of more than about 1016 bytes overwrite whatever follows on the stack. Names often come from outside, e.g. the user name that a client sends to a server.
- Example: Start cygserver, then a new process tree, and call getpwnam() with a name of 3000 letters: the process dies of SIGSEGV or SIGABRT. Expected: NULL, as without cygserver.
- Fix: In add_account_from_cygserver (const char `*)`, return NULL if strlen (name) is larger than UNLEN, which is the size of the request's name field.
- Run: `T=60 ./run uinfo/longname.c`
- Printed:

		BUG getpwnam (name of 3000 bytes) died of signal 11, expected NULL

## getgrgid() and getpwuid() crash for the ids 4097 and 4099

- Line 2207, high, ran on Windows.
- Problem: These ids stand for a special Azure AD group and a special IIS group, whose SID is looked up in the process token. If the token has no such group, which is normal, the SID is a NULL pointer, and the code reads through it. As cygserver answers such requests with the same code, any user can end it this way (killserver.sh in the same directory shows that).
- Example: getgrgid (4097), "getent group 4099", or any loop over all ids: SIGSEGV. Expected: NULL.
- Fix: Return NULL if azure_grp_sid or iis_apppool_grp_sid is NO_SID. Do the same with logon_sid for the ids 0xffe and 0xfff a few lines above.
- Run: `./run uinfo/badid.c`
- Printed:

		BUG getgrgid (4097) died of signal 11, expected NULL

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

## getpwnam("WORKGROUP+User(5)") and getgrnam("AzureAD+Group") use uninitialized stack memory as a SID

- Line 2084, medium, ran on Windows.
- Problem: construct_sid_from_name() says that it has found a SID although there is none, and its caller then goes on with an uninitialized buffer. This happens with the name of the workgroup, because a computer without a domain has no primary SID. It also happens with "AzureAD+Group" and "IIS APPPOOL+Group", because the code checks logon_sid instead of azure_grp_sid and iis_apppool_grp_sid, so that these names aren't found either if logon_sid isn't known yet.
- Example: On a computer in WORKGROUP, getpwnam ("WORKGROUP+User(5)") returns "Unknown+User", uid -1, with a random SID, or crashes, depending on the stack. Expected: NULL.
- Fix: Check azure_grp_sid and iis_apppool_grp_sid in lines 1839 and 1849, and return false if the SID of the domain that matched is NO_SID.
- Run: `./run uinfo/nosid.c`
- Printed:

		BUG getpwnam ("WORKGROUP+User(5)") with 0xff on the stack died of signal 11, expected NULL

## A group without a SID in /etc/group gets the SID of another group

- Line 582, medium, ran on Windows.
- Problem: When /etc/passwd or /etc/group changes, the cached entries are dropped, but their memory is used again without clearing it. If a new line has no SID, parse_group() and parse_passwd() leave the old SID of that place in the entry. From then on, files of the other group or user show the wrong gid or uid, and chgrp to the new group sets the other one.
- Example: /etc/group has "guests:S-1-5-32-546:7000:" and a process looks it up. Then a line "posix::5000:" is added above, and looked up: files of S-1-5-32-546 now have the gid 5000. Expected: 7000.
- Fix: In add_line(), clear the element of pwdgrp_buf with memset() before calling the parse function.
- Also in: grp.cc, passwd.cc
- Run: `CC_ARGS=-ladvapi32 ./run uinfo/stalesid.c`
- Printed:

		BUG files of the group "guests", S-1-5-32-546, have the gid 5000 of the group "posix", expected 7000

## Commented-out lines of /etc/passwd and /etc/group are still used

- Line 1735, medium, ran on Windows.
- Problem: fetch_account_from_line() searches the raw line for the SID or the id, and never checks whether it begins with "#". So an entry that somebody has commented out still applies, with a name that begins with "#". For the same reason, getpwnam (`"one:*"`) finds the user "one", as the text is compared, not the fields.
- Example: /etc/passwd has `"#old:*:5001:..."` with the SID of the current user: the user is called "#old", with uid 5001 and the old home directory. Expected: the line is ignored, as by glibc.
- Fix: Return NULL in fetch_account_from_line() if the line begins with "#", and skip such lines in pg_ent::enumerate_file() in passwd.cc, too.
- Also in: passwd.cc
- Run: `./run uinfo/comment.c`
- Printed:

		BUG the user of this process is "#old", uid 5001, home /home/old, from a commented line of /etc/passwd

## With cygserver running, "db_home: env" and the group CurrentSession describe cygserver, not the caller

- Line 2909, medium, ran on Windows.
- Problem: All accounts are first requested from cygserver, also those whose answer depends on the process that asks. For "db_home: env" in /etc/nsswitch.conf, cygserver uses its own environment, or the default /home/USER if it runs as another user such as SYSTEM. It also compares logon SIDs with its own session, so "id" shows 4094(OtherSession) instead of 4095(CurrentSession).
- Example: "db_home: env", cygserver running, and a new process tree with HOME=/myhome: getpwuid (getuid ())->pw_dir is /servershome, the HOME of cygserver. Expected: /myhome, as without cygserver.
- Fix: Don't ask cygserver for what depends on the caller: logon SIDs, the ids 0xffe to 0x1003 and their names, and the process's own user if home_scheme contains NSS_SCHEME_ENV.
- Run: `T=60 ./run uinfo/envhome.sh`
- Printed:

		BUG with HOME=/myhome and "db_home: env", the home directory is /servershome, expected /myhome

## getpwent() and getgrent() stop at the first empty or invalid line of the file

- Line 1574, medium, ran on Windows.
- Problem: add_account_post_fetch() returns NULL both at the end of the file and for a line that can't be parsed. pg_ent::enumerate_file() in passwd.cc takes both for the end of the file. So everything after an empty line, a comment or a broken line is missing.
- Example: "db_enum: files" in /etc/nsswitch.conf, and an /etc/passwd with the line of "one", an empty line, and the line of "two": getpwent() only returns "one". Expected: "one" and "two", as with glibc.
- Fix: In enumerate_file() in passwd.cc, read lines in a loop until one gives an entry or rl.gets() returns NULL.
- Also in: passwd.cc
- Run: `./run uinfo/blankline.c`
- Printed:

		BUG getpwent() returned: one, expected: one two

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

## getpwnam("W+User(5)") matches any domain that begins with the given letters

- Line 1911, low, ran on Windows.
- Problem: For names of the form DOMAIN+User(RID), wcsncasecmp() only compares as many characters as the name has before the "+", so a prefix or an empty domain matches. The result is an "Unknown+User" with uid -1 for a user who doesn't exist. On a computer ACME-PC1 in the domain ACME, "ACME+User(1234)" gets the SID of the computer instead of the domain's, because the computer is checked first.
- Example: On the computer WINVM, getpwnam ("W+User(5)") or getpwnam ("+User(5)") returns "Unknown+User", uid 4294967295. Expected: NULL.
- Fix: In the three comparisons of construct_sid_from_name(), also require that the domain's name has exactly sep - name characters.
- Run: `./run uinfo/domprefix.c`
- Printed:

		BUG getpwnam ("W+User(5)") returned "Unknown+User", uid 4294967295, U-Unknown\User,S-1-5-21-2116567508-2454610580-2694450607-5, expected NULL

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

## "db_home: /%H/cygwin" makes //cygwin, a network server, the home of some users

- Line 909, low, ran on Windows.
- Problem: If a user has no home directory in Windows, e.g. because he has never logged on, %H is replaced with nothing. The example of the manual then gives "//cygwin", which Cygwin takes for a server in the network, and "/%H" gives "/". The manual says that the next schema or the default is used if one gives nothing.
- Example: "db_home: /%H/cygwin", then "getent passwd Guest": the home is //cygwin. Expected: /home/Guest.
- Fix: Return NULL from fetch_from_path() if fetch_windows_home() returns NULL for %H, so that get_home() tries the next schema.
- Run: `./run uinfo/nohome.sh`
- Printed:

		BUG the home of Guest is //cygwin, expected /home/Guest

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
