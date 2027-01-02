# Bugs found in winsup/utils/newgrp.c

[README.md](../README.md) explains this.

## newgrp without a group crashes if the user's passwd group has no group entry

- Line 216, medium, ran on Windows.
- Problem: Without a group argument, gr = getgrgid (pw->pw_gid) can be NULL, and nothing checks that. The gid is then not in getgroups() either, so the error message at line 207 (or the one at line 216) reads gr->gr_name and the program dies with SIGSEGV.
- Example: With the default nsswitch.conf and a line in /etc/passwd whose gid doesn't exist, e.g. 513, which old versions of mkpasswd wrote for "None": `newgrp` or `newgrp -l` ends with status 139. It also happens with "group: files" and an /etc/group that lacks the primary group. Expected: an error message that names the gid, as on Linux.
- Fix: After getgrgid (gid) at line 166, if gr is NULL, print that group `<gid>` does not exist and return 2.
- Run: `./run utils-newgrp/nogroup.sh`
- Printed:

		BUG: newgrp, with a primary group 513 in /etc/passwd that doesn't exist: status 139 (139 is SIGSEGV), expected an error message or a shell

## newgrp refuses the user's own primary group (SYSTEM, AzureAD users)

- Line 203, medium, ran on Windows.
- Problem: The check only accepts a gid that getgroups() lists, but getgroups() on Cygwin only lists the groups of the token, not the primary group. For SYSTEM and for AzureAD (Entra ID) users the primary group is the user's own SID, which is never in that list. So newgrp and newgrp -l without a group always fail for them, although the manual page says that the old primary group is allowed.
- Example: As SYSTEM (uid 18, gid 18, also 18 in passwd): `newgrp 18 true` prints "can't switch primary group to 'SYSTEM'" and returns 2, while setgid (18) returns 0. Expected: it runs the command. An AzureAD user gets uid = gid = 4096 from uinfo.cc, so plain `newgrp` must fail the same way (only read, not run).
- Fix: Skip the check of the group list if gid == getgid () or gid == pw->pw_gid.
- Run: `ADMIN=1 CC_ARGS=-ladvapi32 ./run utils-newgrp/primary.c`
- Printed:

		BUG: "newgrp 18 true", with the current and default primary group 18: status 0x200, expected 0

## newgrp -l loses LANG, because TERM overwrites it

- Line 123, medium, ran on Windows.
- Problem: posix_env[idx] = create_env_var ("LANG", cp) doesn't increment idx, so the next assignment, for TERM, goes into the same slot. If both are set, which is usual, LANG is missing in the new environment. A command then runs in the default C.UTF-8 locale, and a login shell gets whatever /etc/profile.d/lang.sh picks instead of the user's LANG.
- Example: `LANG=de_DE.ISO-8859-1 TERM=xterm newgrp -l Users env` prints TERM=xterm, but no LANG. Expected: both, as the comment "Add USER, LOGNAME, HOME, LANG" says. Without TERM, LANG is there.
- Fix: Write posix_env[idx++] in line 123. The array already has room for it.
- Run: `./run utils-newgrp/lang.sh`
- Printed:

		BUG: with LANG=de_DE.ISO-8859-1 TERM=xterm, "newgrp -l Users env" passes on only: TERM=xterm (expected both)

## newgrp -l doesn't convert Windows variables like the DLL: SYSTEMROOT is missing, PATH gets broken

- Line 97, medium, ran on Windows.
- Problem: When Cygwin starts from Windows, the DLL turns some names into upper case (SYSTEMROOT, COMSPEC, WINDIR, PROGRAMFILES ...), converts TMP and TEMP to POSIX paths, and removes quotes around elements of PATH. create_child_env() does none of this. So scripts find $SYSTEMROOT etc. empty after newgrp -l, and a quoted element of PATH becomes a nonsense path below the current directory.
- Example: `newgrp -l Users bash -c 'echo $SYSTEMROOT'` prints an empty line, as only SystemRoot is set; expected C:\WINDOWS, as in any other Cygwin shell. With Path=C:\Windows;"C:\Program Files\Internet Explorer" in Windows, PATH gets the element /test/"C:/Program Files/Internet Explorer" (/test is the current directory) instead of /cygdrive/c/Program Files/Internet Explorer.
- Fix: Do in create_child_env() what win32env_to_cygenv() in environ.cc does: turn the nine names in renv_arr into upper case, convert TMP, TEMP and TMPDIR with cygwin_conv_path(), and remove quotes from the elements of PATH. Or let the DLL export that function and call it.
- Run: `./run utils-newgrp/names.sh`
- Printed:

		BUG: $SYSTEMROOT,$COMSPEC,$WINDIR,$PROGRAMFILES after "newgrp -l": ",,,", expected "C:\WINDOWS,C:\WINDOWS\system32\cmd.exe,C:\WINDOWS,C:\Program Files". The PATH part was shown with winenv.c (argument "path"), which is the real newgrp.c with only CreateEnvironmentBlock() replaced.

## newgrp -l: a HOME defined in Windows wins over the user's home directory

- Line 120, medium, ran on Windows.
- Problem: HOME, USER, LOGNAME, LANG and TERM are appended after all Windows variables, without removing one of the same name. If the user has defined HOME in Windows, as is common for Git or Emacs, the environment contains HOME twice. getenv() returns the first one, which is also an unconverted Windows path; bash and dash take the last one.
- Example: With HOME=C:\Users in the Windows environment, `newgrp -l Users python3.12 -c 'import os; print(os.getenv("HOME"))'` prints C:\Users, and `newgrp -l Users env` prints two lines with HOME. Expected: only HOME=/home/at, as the code intends.
- Fix: Skip HOME, USER and LOGNAME while copying the Windows variables, and also LANG and TERM if getenv() has a value that gets added later.
- Run: `CC_ARGS=-luserenv ./run utils-newgrp/winenv.c home`
- Printed:

		BUG: home: got "C:\Users" with status 10, expected "/home/at" (the real newgrp.c, with only CreateEnvironmentBlock() replaced, because the real Windows settings couldn't be changed in the shared VM)

## newgrp -l fails if a Windows variable has a character that the locale's charset lacks

- Line 97, medium, ran on Windows.
- Problem: The values are converted with wcstombs(), which fails for characters outside the charset of LC_ALL or LANG, and newgrp then gives up. The DLL itself never fails on such values. The error message prints the same string with %ls, which fails for the same reason, so the user only sees the name of the program.
- Example: With `USERPROFILE=C:\Users\Łukasz`, `LC_ALL=C newgrp -l Users echo started` prints only "newgrp" and returns 3. Expected: it prints "started". The same with en_US.ISO-8859-1; with C.UTF-8 it works.
- Fix: Don't give up: convert a value that wcstombs() refuses with WideCharToMultiByte (CP_UTF8, ...), or at least leave out only that variable.
- Run: `CC_ARGS=-luserenv ./run utils-newgrp/winenv.c charset C`
- Printed:

		BUG: charset: got "winenv" with status 3, expected "started" (winenv is the real newgrp.c under another name, with only CreateEnvironmentBlock() replaced, because the real Windows settings couldn't be changed in the shared VM)

## newgrp cuts off numeric group IDs beyond 32 bits and switches to another group

- Line 175, low, ran on Windows.
- Problem: The result of strtoul() is assigned to gid, which has 32 bits, before the comparison with ULONG_MAX. So the comparison is always true, and a number that is too large is silently cut off.
- Example: `newgrp 4294967841 id -g` (2^32 + 545) prints 545, i.e. it switches to Users. Expected: "group '4294967841' does not exist" and status 2.
- Fix: Store the result of strtoul() in an unsigned long, and reject it if it is larger than UINT32_MAX - 1 before assigning it to gid.
- Run: `./run utils-newgrp/gid.sh`
- Printed:

		BUG: "newgrp 4294967841 id -g" prints "545", expected "group '4294967841' does not exist"

## newgrp can't start a shell if the shell field in /etc/passwd is empty

- Line 240, low, ran on Windows.
- Problem: An empty shell in passwd means /bin/sh, and newgrp on Linux treats it that way. This newgrp passes the empty string to execvpe(), which fails.
- Example: With `"at:*:197608:197121:,S-1-5-...:/home/at:"` in /etc/passwd, `newgrp Users` prints "failed to start '': No such file or directory" and returns 4. Expected: it starts /bin/sh.
- Fix: Use "/bin/sh" if pw->pw_shell is empty.
- Run: `./run utils-newgrp/shell.sh`
- Printed:

		BUG: newgrp with an empty shell in /etc/passwd prints "newgrp: failed to start '': No such file or directory", expected that it starts /bin/sh

## What else was checked

I read all of newgrp.c, its manual page, and the DLL code it depends on (environment conversion, group lookup, getgroups(), setegid(), path lists), and ran every reported bug on Windows; the file is identical to upstream's. These suspicions were wrong: getpwuid (getuid ()) doesn't return NULL even without a passwd entry, gr isn't freed by getgroups(), the buffers and the array of variables are large enough, and after newgrp the new group and the argv[0] of "-" work in child processes. Three things were only shown with the real newgrp.c compiled with a replaced CreateEnvironmentBlock(), because the Windows settings of the shared VM couldn't be changed: a HOME defined in Windows, quotes in PATH, and characters that the locale lacks. I couldn't run it as an AzureAD user; that part of the second bug comes from reading uinfo.cc, but SYSTEM shows the same failure.
