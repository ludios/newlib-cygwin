# Bugs found in winsup/utils/setfacl.c

[README.md](../README.md) explains this.

## setfacl -x with -m gives rwx to the user it should remove

- Line 281, high, ran on Windows.
- Problem: With -x and -m together, modacl() marks an entry to delete with the permission ILLEGAL_MODE (0xffffffff). If the file's ACL has no such entry, the else branch adds the marked entry instead of ignoring it. So the user or group gets rwx, and the recomputed mask becomes rwx, too.
- Example: On a file with mode 640 and no entry for Guest: setfacl -x u:Guest -m u:Administrator:r-- a. Actual: exit status 0, and the ACL has user:Guest:rwx and mask::rwx. Expected, as on Linux: no entry for Guest, and mask::r--.
- Fix: In modacl(), if a_perm is ILLEGAL_MODE, call delace() if t < tcnt, and do nothing otherwise.
- Run: `./run utils-setfacl/absent-grant.sh`
- Printed:

		BUG: setfacl -x u:Guest -m u:Administrator:r-- exits with 0 and adds user:Guest:rwx and mask::rwx, expected no entry for Guest and mask::r--

## setfacl -b gives the group permissions that the mask had withheld

- Line 459, high, ran on Windows.
- Problem: delallacl() removes the mask entry, but leaves the entry of the owning group as it is. Permissions of the group that the mask had turned off become effective. Linux's setfacl first removes from the group's entry what the mask doesn't allow. Cygwin's FAQ recommends setfacl -b to protect SSH keys.
- Example: A directory has the default entries g::rwx, u:Guest:rwx and m::rwx, and mktemp creates a file in it with mode 0600 (group::rwx, mask::---). Then setfacl -b FILE changes the mode from -rw------- to -rw-rwx---. On Linux, it stays -rw-------.
- Fix: In delallacl(), if action has DeleteExt, AND a_perm of GROUP_OBJ with that of CLASS_OBJ before deleting entries. Do the same for DEF_GROUP_OBJ and DEF_CLASS_OBJ.
- Run: `./run utils-setfacl/remove-all-mask.sh`
- Printed:

		BUG: setfacl -b changes the mode from -rw------- to -rw-rwx---, expected -rw-------

## setfacl recomputes the access mask when only default entries change, and vice versa

- Line 347, high, ran on Windows.
- Problem: recompute_mask() recomputes both masks whenever they exist, without looking at which kind of entry the command changes. So adding or deleting a default entry resets the mask of the directory itself, which can undo an earlier chmod g-w or m::r-x. Changing an access entry resets the default mask in the same way. Linux only recomputes the mask of the ACL that was changed.
- Example: A directory has u:Guest:rwx and mask::r-x, e.g. after chmod g-w. Then setfacl -m d:u:Administrator:r-- DIR changes the directory's own mask to rwx, so that Guest may write. Expected: mask::r-x stays.
- Fix: Let check_got_mask() also note whether the input has access entries and default entries. Recompute each mask only if the input has an entry of its kind.
- Run: `./run utils-setfacl/other-mask.sh`
- Printed:

		BUG: setfacl -m d:u:Administrator:r-- changes mask::r-x of the directory itself to mask::rwx, so Guest may write, expected mask::r-x

## setfacl -m with a directory's first default entry sets a too small default mask

- Line 516, high, ran on Windows.
- Problem: setfacl() calls recompute_mask() before addmissing(). When a directory gets its first default entry for a user or group, the default mask is computed before the default entry of the owning group has been copied from the access ACL. So the mask lacks the group's permissions, although the documentation says that it is the union of them all.
- Example: On a directory with mode 770 and no default ACL: setfacl -m d:u:Guest:r-- DIR. Actual: default:group::rwx, but default:mask::r--, and a new file has mode -rw-r-----. Expected, as on Linux: default:mask::rwx, and a new file has -rw-rw----.
- Fix: Call addmissing() before recompute_mask(), in the default case and in the Set case.
- Run: `./run utils-setfacl/default-mask.sh`
- Printed:

		BUG: setfacl -m d:u:Guest:r-- sets default:mask::r--, so a new file has -rw-r-----, expected default:mask::rwx (the group has rwx) and -rw-rw----

## setfacl -x OLD -m NEW fails with "Invalid argument" and changes nothing

- Line 247, medium, ran on Windows.
- Problem: delace() moves the entries down, but leaves a copy of the last one behind the end of the list. searchace() expects unused entries to be zero, so it skips the copy, and modacl() puts the new entry one place too far. The copy then counts as a second "other" entry, and acl() refuses the list. The documentation explicitly allows -x and -m in one command.
- Example: On a file with an entry for Guest and none for Administrator: setfacl -x u:Guest -m u:Administrator:r-- a. Actual: "setfacl: Invalid argument", exit status 2, and the ACL is unchanged. Expected, as on Linux: Guest's entry is replaced by Administrator's.
- Fix: In delace(), clear the freed entry after decrementing tcnt: memset (&tgt[tcnt], 0, sizeof `*tgt)`.
- Run: `./run utils-setfacl/x-and-m.sh`
- Printed:

		BUG: setfacl -x u:Guest -m u:Administrator:r-- exits with 2 (setfacl: Invalid argument), ACL has user:Guest:r--, expected 0 and user:Administrator:r--

## setfacl -m and -x change another user's entry if the uid is 2^31 or more

- Line 234, medium, ran on Windows.
- Problem: searchace() takes the id as an int, and any negative id means "any". Ids from 2^31 on become negative, so the first entry of a user (or of a group) matches, whoever it belongs to. Cygwin gives such ids to the users and groups of Samba servers: 0xff000000 plus the Unix id.
- Example: On a file with u:Guest:r--: setfacl -m u:4278191080:rw- a (this is Unix User 1000 of a Samba server) replaces Guest's entry instead of adding one. setfacl -x u:4278191080 a deletes Guest's entry instead of doing nothing. Both exit with 0.
- Fix: Make the parameter id of searchace() a uid_t, and compare it with (uid_t) -1 instead of id < 0, as searchace() in winsup/cygwin/sec/acl.cc does.
- Run: `./run utils-setfacl/high-uid.sh`
- Printed:

		BUG: setfacl -x u:4278191080 exits with 0 and removes the entry of Guest, expected to keep it

## setfacl -f refuses octal permissions such as u::7

- Line 57, medium, ran on Windows.
- Problem: getperm() only accepts a digit if the string ends right after it. Lines read by -f still have their newline, or a blank or comment, which is only cut off for the "rwx" form. The documentation allows the octal form for -f as well.
- Example: printf 'u::7\ng::5\no::0\n' | setfacl -f - a. Actual: "setfacl: illegal acl entries", exit status 2. Expected, as with setfacl --set-file on Linux: the mode becomes -rwxr-x---.
- Fix: At the start of getperm(), cut the string at the first blank, tab, newline, carriage return or #: in[strcspn (in, " \t\n\r#")] = '\0'.
- Run: `./run utils-setfacl/file-digits.sh`
- Printed:

		BUG: setfacl -f - with u::7 etc. exits with 2 (setfacl: illegal acl entries), mode -rw-------, expected 0 and -rwxr-x---

## setfacl refuses names of users and groups that begin with a digit

- Line 147, medium, ran on Windows.
- Problem: If a name begins with a digit, getaclentry() only tries to read it as a number, and gives up if anything follows the digits. It never looks the name up. So getfacl FILE | setfacl -f - FILE, which the documentation recommends, fails for such users, too.
- Example: With a user called 3dprinter: setfacl -m u:3dprinter:r-- a. Actual: "setfacl: illegal acl entries", exit status 2. Expected, as on Linux: it adds the entry. The script gives Guest this name in the /etc/passwd of the private Cygwin.
- Fix: If something follows the digits, go on with getpwnam() or getgrnam() instead of returning FALSE, as `__aclfromtext()` in winsup/cygwin/sec/acl.cc does.
- Run: `./run utils-setfacl/digit-name.sh`
- Printed:

		BUG: setfacl -m u:3dprinter:r-- exits with 2, getfacl FILE | setfacl -f - FILE with 2, expected 0 and 0

## setfacl -x d:u fails with "Invalid argument", although it is documented

- Line 494, low, ran on Windows.
- Problem: The documentation lists d:u, d:g and d:o as entries that -x can delete. But the Delete case doesn't call addmissing(), and acl() refuses an ACL that has some default entries but not all three of these. Linux fills in the missing entry from the access ACL. Here it only works if one command deletes all default entries.
- Example: On a directory with default entries, among them d:u::r-x and d:u:Guest:rwx: setfacl -x d:u DIR. Actual: "setfacl: Invalid argument", exit status 2. Expected, as on Linux with -x d:u: : default:user:: becomes a copy of user::, i.e. rwx.
- Fix: Call addmissing() after delacl() in the Delete case. It adds nothing if no default entries are left.
- Run: `./run utils-setfacl/delete-default-owner.sh`
- Printed:

		BUG: setfacl -x d:u exits with 2 (setfacl: Invalid argument), default:user::r-x, expected 0 and default:user::rwx, copied from user::rwx

## setfacl -f reads old buffer contents if the file ends with blanks without newline

- Line 208, low, ran on Windows.
- Problem: The loop that skips blanks uses strchr (" \t", `*fb)`, which also finds the terminating NUL. So it runs past the end of a line that only has blanks and no newline, and parses what an earlier line left in the buffer, or uninitialized memory. Usually that is an error, but it can also set an entry that was in a comment.
- Example: printf 'u::rwx\ng::r-x\no::---\n ' | setfacl -f - a fails with "illegal acl entries". If the line before the blanks is "# u:Guest:rwx", setfacl exits with 0 and Guest gets rwx. Linux ignores the blanks in both cases.
- Fix: Replace the loop with fb += strspn (fb, " \t").
- Run: `./run utils-setfacl/blank-end.sh`
- Printed:

		BUG: setfacl -f - exits with 0 and sets user:Guest:rwx, which is from a comment, expected no entry for Guest

## setfacl -f parses the rest of a line longer than 255 characters as an entry

- Line 206, low, ran on Windows.
- Problem: getaclentries() reads lines with fgets() into a buffer of 256 bytes, and treats each piece as a line of its own. So the rest of a long comment is parsed as an ACL entry.
- Example: A file for -f begins with a comment of 300 characters, followed by valid entries. Actual: "setfacl: illegal acl entries", exit status 2. Expected, as on Linux: the comment is ignored.
- Fix: Read the lines with getline() instead of fgets().
- Run: `./run utils-setfacl/long-line.sh`
- Printed:

		BUG: setfacl -f - with a comment of 300 characters exits with 2 (setfacl: illegal acl entries), expected 0

## setfacl overflows the stack and crashes with more than 2730 entries

- Line 212, low, ran on Windows.
- Problem: getaclentries() never checks the index into acls[MAX_ACL_ENTRIES], which is on the stack of main(). Entries after the 2730th, from -f, -m, -s or -x, overwrite the stack behind it. The program crashes without a message, and bash even shows exit status 0 with many entries.
- Example: setfacl -f FILE a, with 3000 lines of the form u:100000:r-- in FILE. Actual: the process ends with STATUS_ACCESS_VIOLATION. Expected: an error message.
- Fix: Return FALSE in both loops of getaclentries() if `*idx` >= MAX_ACL_ENTRIES.
- Run: `T=60 ./run utils-setfacl/too-many.sh`
- Printed:

		BUG: setfacl -f with 3000 entries crashes with status -1073741819 (STATUS_ACCESS_VIOLATION), expected an error message

## setfacl -f with a file it can't open prints "illegal acl entries"

- Line 204, low, ran on Windows.
- Problem: If fopen() fails, getaclentries() returns FALSE, just as for a syntax error. So main() blames the entries, and never says that the file doesn't exist or can't be read.
- Example: setfacl -f nonexistent a. Actual: "setfacl: illegal acl entries". Expected, as on Linux: "setfacl: nonexistent: No such file or directory".
- Fix: If fopen() fails, print the file name and strerror (errno), and exit with status 2.
- Run: `./run utils-setfacl/no-file.sh`
- Printed:

		BUG: setfacl -f nonexistent prints "setfacl: illegal acl entries", expected "No such file or directory"

## What else was checked

I read all of setfacl.c, which is the same as upstream's of today, and compared it with its documentation, the DLL's acl() and acl 2.4.0 on Linux; each bug showed on Windows, while Linux did the right thing (the 3000 entries were only tried on Windows). The fixes for all but the message about a missing file also worked in a changed copy, utils-setfacl/fix/setfacl-fixed.c. I left out what the documentation says: -s and -f need a mask entry if there are named users or groups, -b keeps the default entries of owner, group and others, and -x and -m can each be given only once. The documentation isn't clear about -b together with -m: the synopsis in utils.xml allows it, but setfacl and its --help don't.
