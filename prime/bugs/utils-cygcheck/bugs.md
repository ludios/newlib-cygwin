# Bugs found in winsup/utils/mingw/cygcheck.cc

[README.md](../README.md) explains this.

## cygcheck -i --inst prints the newest available version instead of the installed one

- Line 2744, high, ran on Windows.
- Problem: If the installed version is no longer in setup.ini, package_info() fills inst_pi.curr with the installed version and its date, but then passes &pi->curr to package_info_print(). So the section "Installed package" shows the version, size and source of the newest available release. An outdated package looks up to date.
- Example: installed.db contains grep-2.0-9, which setup.ini doesn't have: `cygcheck -cd grep` prints 2.0-9, but `cygcheck -i --inst grep` prints Version 3.12, Release 1.
- Fix: Pass &inst_pi.curr to package_info_print() in that branch.
- Run: `T=60 ./run utils-cygcheck/inst-old.sh`
- Printed:

		BUG: cygcheck -i --inst prints 3.12-1 as the installed version, expected 2.0-9

## cygcheck -i leaves out many installed packages if any package name has capital letters

- Line 2640, high, ran on Windows.
- Problem: get_installed_packages() in dump_setup.cc sorts the packages with strcasecmp(), but package_info() searches them with bsearch() and pkg_comp(), which uses strcmp(). Once a package like libX11_6 or ImageMagick is installed, the search goes the wrong way. It then misses those packages, and also ones in lower case such as libgcc1 and hostname, and prints no error.
- Example: With libX11_6, ImageMagick, libGL1 etc. added to installed.db, `cygcheck -i --inst '*'` prints 115 of 130 installed packages. Without them, it prints all 123.
- Fix: Use strcasecmp() in pkg_comp(). With that change, cygcheck printed all 130.
- Run: `T=60 ./run utils-cygcheck/inst-case.sh`
- Printed:

		BUG: cygcheck -i --inst '*' doesn't print 15 of 130 installed packages: hostname libgcc1 libgdbm6 libgdbm_compat4 libgmp10 libgssapi_krb5_2 libguile3.0_1 libwrap0 ImageMagick libGL1 libICE6 libSM6 libX11_6 libXext6 libXpm4

## cygcheck PROGRAM doesn't look for DLLs in the directory of the program

- Line 988, high, ran on Windows.
- Problem: cygcheck() wants to put the program's directory first in the search path, but it cuts the path at the first ':' or `'\\'` instead of the last one, so C:\dir\x.exe gives `"C\"`. DLLs next to the program are reported as missing, or the one from the current directory or PATH is shown instead. init_paths() also puts the current directory before the system directories, while Windows searches it after them, so in C:\Windows\SysWOW64 cygcheck lists the KERNEL32.dll from there.
- Example: app/ contains ls.exe, cygwin1.dll and its other DLLs, and app/ls.exe runs. `cd /; PATH=/nonexistent /bin/cygcheck /test/app/ls.exe` prints "could not find cygwin1.dll" instead of ...\app\cygwin1.dll.
- Fix: Use strrchr (papp, `'\\'`) instead of strpbrk(), as tried with a changed cygcheck. In init_paths(), add the current directory after the Windows directories.
- Run: `T=60 ./run utils-cygcheck/appdir.sh`
- Printed:

		BUG: cygcheck: track_down: could not find cygwin1.dll, but it is next to the program

## cygcheck prints wrong local times whenever TZ is set, as in every login shell

- Line 1416, medium, ran on Windows.
- Problem: cygcheck uses msvcrt's ctime() and localtime(), which don't understand names like America/New_York and take them as an offset of 0. /etc/profile.d/tzset.sh sets TZ to such a name in login shells. So "Current System Time" of -s is UTC; the DLL timestamps of -v and "Install Date" of -i use the same functions.
- Example: `TZ=America/New_York cygcheck -s` prints 12:05:07 when `date` prints 07:05:08.
- Fix: At the start of main(), remove TZ with putenv ("TZ=") and call `_tzset()`, so that msvcrt uses the time zone of Windows. Put TZ back afterwards, so that -s -v still lists it.
- Run: `T=60 ./run utils-cygcheck/tz.sh`
- Printed:

		BUG: TZ=America/New_York: cygcheck -s prints 'Fri Jan 01 12:05:07 2027', date prints 'Fri Jan 01 07:05:08 2027'

## cygcheck can't follow the symlinks that Cygwin creates by default

- Line 944, medium, ran on Windows.
- Problem: By default, symlink() creates WSL symlinks, which are reparse points. CreateFileW() without FILE_FLAG_OPEN_REPARSE_POINT can't open them, and is_symlink() and readlink() in utils/path.cc only know the two old formats. So find_app_on_path() returns NULL, and cygcheck says that it can't find a program that exists; this affects python3, whose link in /etc/alternatives is such a symlink.
- Example: `ln -s /bin/ls.exe links/mylink; cygcheck links/mylink` and `cygcheck python3` print "could not find", status 1. Expected: the target and its DLLs.
- Fix: Open files with FILE_FLAG_OPEN_REPARSE_POINT if they are reparse points, and let is_symlink() and readlink() in utils/path.cc read IO_REPARSE_TAG_LX_SYMLINK with FSCTL_GET_REPARSE_POINT.
- Run: `T=60 ./run utils-cygcheck/wsl-symlink.sh`
- Printed:

		BUG: cygcheck links/mylink: status 1: cygcheck: could not find 'links/mylink'

## After a failed or interrupted download, cygcheck -i and -e find nothing for 3 hours

- Line 2238, medium, ran on Windows.
- Problem: maybe_download_setup_ini() truncates the real setup.ini with fopen (path, "w+") before it downloads the new one. If the download fails (fetch_url() returns an error and the file stays as it is) or is interrupted, an empty or partial file with a new timestamp remains. For the next 3 hours, cygcheck takes it as current, prints no packages or only some, and returns 0; the old good copy is gone.
- Example: Kill `cygcheck -i zsh` during "Fetching setup.ini", then run it again: it prints nothing, status 0. Expected: download again and print zsh.
- Fix: Download into a temporary file in the same directory, and rename it over setup.ini only after fetch_url() has succeeded. Otherwise delete it.
- Run: `T=60 ./run utils-cygcheck/stale-ini.sh`
- Printed:

		BUG: after an interrupted download, cygcheck -i zsh prints nothing, and its status is 0

## cygcheck -s -r prints the first value of each registry key as "(default)"

- Line 1080, medium, ran on Windows.
- Problem: scan_registry() prints "(default)" for the value with index 0. But RegEnumValue() returns values in any order, and the default value is the one with an empty name, which most keys don't have. So the real name of the first value is lost.
- Example: A key with the value first = "C:\cygwin64" is printed as "(default) = 'C:\cygwin64'". The same happens to HKLM\SOFTWARE\Cygwin\setup, whose rootdir appears as (default).
- Fix: Print `*value_name` ? value_name : "(default)".
- Run: `T=150 ./run utils-cygcheck/registry.c`
- Printed:

		BUG: cygcheck -s -r prints "  (default) = 'C:\cygwin64'", expected "  first = 'C:\cygwin64'"

## cygcheck treats installations in non-ANSI directories as orphaned, and would delete their keys

- Line 1343, medium, ran on Windows.
- Problem: handle_reg_installation() reads the path with the ANSI function RegEnumValue() and checks it with access(). Letters outside the ANSI code page become '?', so the check fails for an installation that exists. -s then shows it as ORPHANED, and --delete-orphaned-installation-keys, which uses the same check, deletes the key. I didn't run the deletion, because it would also have removed other agents' keys.
- Example: A Cygwin in `C:\b\utils-cygcheck\test\дом` (code page 1252): `cygcheck -s` prints `"Path: C:\b\utils-cygcheck\test\??? (ORPHANED)"`. Expected: no ORPHANED.
- Fix: Use RegEnumValueW(), WCHAR buffers, `_waccess()` and RegDeleteValueW().
- Run: `T=60 ./run utils-cygcheck/orphaned.sh`
- Printed:

		BUG: the directory exists, but cygcheck -s prints '  User:   Key: f65ea499b7a9527d Path: C:\b\utils-cygcheck\test\??? (ORPHANED)'

## cygcheck can't find programs whose path has letters outside of Latin-1

- Line 3085, medium, ran on Windows.
- Problem: cygcheck gets its arguments and PATH in the ANSI code page, but never calls setlocale(). So mbstowcs() in wide_path works in the "C" locale and turns each byte into the character of the same number, which is only right for Latin-1. Letters such as š in code page 1252, or all Cyrillic ones in 1251, give a wrong file name, and letters outside the ANSI code page become '?'.
- Example: `cygcheck š/ls.exe` and `cygcheck д/ls.exe` print "could not find", status 1, although both programs run. Expected: the list of their DLLs.
- Fix: Call setlocale (LC_CTYPE, "") in main(), which should fix letters of the ANSI code page. For all others, convert with MultiByteToWideChar (CP_ACP) and WideCharToMultiByte(), and give cygcheck a manifest that sets the code page to UTF-8.
- Run: `T=60 ./run utils-cygcheck/nonascii.sh`
- Printed:

		BUG: cygcheck š/ls.exe: status 1: cygcheck: could not find 'š/ls.exe'

## cygcheck python3.12 can't find python3.12.exe

- Line 448, medium, ran on Windows.
- Problem: find_on_path() takes everything after the last dot of the name as an extension, and then doesn't try ".exe" at all. So programs with a version in their name are never found, although shells find and run them.
- Example: `python3.12` runs, but `cygcheck python3.12` prints "could not find 'python3.12'", status 1. Expected: the same as with python3.12.exe.
- Fix: If the default extension is ".exe", drop it only if the name already ends in a known extension of programs (.exe, .com, .dll ...). Otherwise try the name both with and without it, as the loop already does.
- Run: `T=60 ./run utils-cygcheck/dotname.sh`
- Printed:

		BUG: cygcheck python3.12: status 1: cygcheck: could not find 'python3.12'

## cygcheck -v crashes on an incomplete program or DLL

- Line 738, medium, ran on Windows.
- Problem: dll_info() only checks the result of ReadFile(), not how many bytes were read. Beyond the end of the file, ReadFile() succeeds with 0 bytes, so the malloc()ed export directory stays uninitialized, and its random name_rva is used as an offset for printf(). The import directory has the same problem. `cygcheck -s -v` reads each `cyg*.dll` in PATH with the same code.
- Example: `head -c 100000 /bin/ls.exe > t.exe; cygcheck -v ./t.exe` crashes with SIGSEGV (status 139). Expected: an error message.
- Fix: After each ReadFile() in dll_info(), compare the number of bytes read (junk) with the size that was asked for, and return with an error message if it is too small. Also check that the name offsets are inside the buffer.
- Run: `T=60 ./run utils-cygcheck/truncated.sh`
- Printed:

		BUG: cygcheck -v with the first 100000 bytes of ls.exe crashes, status 139

## A directory in PATH hides a program of the same name from cygcheck

- Line 367, low, ran on Windows.
- Problem: pathlike::check_existence() accepts anything for which GetFileAttributesW() succeeds, including directories. find_on_path() returns the first match, so find_app_on_path() tries to open the directory as a file and fails. With -s, the directory is printed as "Found:", followed by "Not Found:".
- Example: `mkdir -p d/ls; PATH=/test/d:$PATH cygcheck ls` prints "could not find 'ls'", status 1, although bash finds /bin/ls.
- Fix: Ignore files with FILE_ATTRIBUTE_DIRECTORY in check_existence().
- Run: `T=60 ./run utils-cygcheck/dir-hides.sh`
- Printed:

		BUG: cygcheck ls: status 1: cygcheck: could not find 'ls'

## cygcheck -s run in /bin falsely warns of multiple cygwin1.dlls

- Line 1996, low, ran on Windows.
- Problem: init_paths() adds both "." and the full path of the current directory. dump_sysinfo() only compares the strings of the directories, so `".\" and "``C:\...\bin\"` count as two different ones. It also lists every `cyg*.dll` there several times.
- Example: `cd /bin; cygcheck -s` prints "Warning: There are multiple cygwin1.dlls on your path", although there is only one.
- Fix: Skip paths[0] (the placeholder ".") in the loop over the DLLs in dump_sysinfo().
- Run: `T=60 ./run utils-cygcheck/multiple.sh`
- Printed:

		BUG: cygcheck -s prints 'Warning: There are multiple cygwin1.dlls on your path'

## cygcheck -k prints only the low byte of each character

- Line 2074, low, ran on Windows.
- Problem: Commit f818494c6372 changed check_keys() to ReadConsoleInputW() and a 4-digit format, but left the cast to unsigned char in front of uChar.UnicodeChar. So every character above U+00FF is printed wrongly.
- Example: Press the key for U+0436 (Cyrillic zhe) during `cygcheck -k`: it prints "C: 0x0036", expected "C: 0x0436".
- Fix: Remove the cast to unsigned char.
- Run: `T=40 ./run utils-cygcheck/keys.c`
- Printed:

		BUG: cygcheck -k must print C: 0x0436 for U+0436

## cygcheck -k leaves Ctrl+C disabled in the console

- Line 2041, low, ran on Windows.
- Problem: check_keys() turns off ENABLE_PROCESSED_INPUT for the whole console, and never restores the old mode. Programs that run in the same console afterwards, such as the next commands of a batch file, can't be stopped with Ctrl+C. cmd.exe doesn't restore the mode between two commands of one line, as I checked.
- Example: `mode.exe & cygcheck -k & mode.exe` in cmd.exe, where mode.exe prints the console mode: 0x2e9 before, 0x2e8 after. Expected: 0x2e9 both times.
- Fix: Remember the mode of GetConsoleMode(), and set it again before CloseHandle(). ReadConsoleInputW() also overwrites the variable "mode", so it needs one of its own.
- Run: `T=40 ./run utils-cygcheck/keys.c`
- Printed:

		BUG: console mode 0x2e9 before cygcheck -k, 0x2e8 after it

## cygcheck follows a loop of symlinks until its stack overflows

- Line 968, low, ran on Windows.
- Problem: find_app_on_path() calls itself for the target of each symlink, without a limit. With symlinks of the old format that point to each other, it prints thousands of " -> " lines and then crashes.
- Example: `export CYGWIN=winsymlinks:sys; ln -s loop2 loop1; ln -s loop1 loop2; cygcheck ./loop1` prints 18374 lines and crashes. Expected: an error, like ELOOP.
- Fix: Count the links in find_app_on_path(), and give up with an error message after e.g. 10, which is SYMLOOP_MAX.
- Run: `T=60 ./run utils-cygcheck/loop.sh`
- Printed:

		BUG: cygcheck ./loop1 follows 18374 links, then ends with status 127

## cygcheck -s calls the client Windows Enterprise Evaluation a server

- Line 1556, low, ran on Windows.
- Problem: The entry 0x48 of products[] is " Server Enterprise (Evaluation inst.)". But 0x48 is PRODUCT_ENTERPRISE_EVALUATION, the client edition; the servers have 0x4f and 0x50. So the report names a Windows version that doesn't exist.
- Example: `cygcheck -s` on Windows 11 Enterprise Evaluation prints "Windows 11 Server Enterprise (Evaluation inst.)". Expected: "Windows 11 Enterprise (Evaluation inst.)".
- Fix: Change the string to " Enterprise (Evaluation inst.)".
- Run: `T=60 ./run utils-cygcheck/edition.sh`
- Printed:

		BUG: cygcheck -s prints 'Windows 11 Server Enterprise (Evaluation inst.) Ver 10.0 Build 26300 ', the registry says: EnterpriseEval, Client

## cygcheck -s leaves out Cygwin services whose names contain a space

- Line 1280, low, ran on Windows.
- Problem: Without -v, dump_sysinfo_services() runs `cygrunsrv --query NAME` for each service, without quotes around the name. For a name with a space, cygrunsrv fails with "Trailing commandline arguments not allowed", and the service is missing in the report.
- Example: `cygrunsrv -I "cygcheck test" ...; cygcheck -s` shows nothing about that service, while `cygrunsrv --query "cygcheck test"` does.
- Fix: Quote the name, and add another pair of quotes around the whole command, because cmd /c removes the outer ones: `"\"\"%s\" --query \"%s\"\""`.
- Run: `ADMIN=1 T=60 ./run utils-cygcheck/service.sh`
- Printed:

		BUG: cygcheck -s doesn't print the service 'cygcheck test', only:    65/usr/bin/cygrunsrv: Trailing commandline arguments not allowed

## cygcheck -s -r prints the previous value's text for an empty registry string

- Line 1087, low, ran on Windows.
- Problem: scan_registry() ignores the length and the result of RegEnumValue(), and prints value_data up to its first null byte. A REG_SZ value of 0 bytes doesn't change the buffer, so the data of the previous value is printed again. If it is the first value, or a string without a null byte at its end, uninitialized heap memory is printed.
- Example: A key with first = "C:\cygwin64" and then empty, a REG_SZ of 0 bytes: cygcheck prints "empty = 'C:\cygwin64'", expected "empty = ''".
- Fix: Skip the value if RegEnumValue() fails, and set value_data[dlen] = '\0' afterwards. The buffer already has one byte more than needed.
- Run: `T=150 ./run utils-cygcheck/registry.c`
- Printed:

		BUG: cygcheck -s -r prints "  empty = 'C:\cygwin64'", expected "  empty = ''"

## cygcheck -s lists a DLL again for each file with a non-Latin-1 name

- Line 1984, low, ran on Windows.
- Problem: dump_sysinfo() ignores that wcstombs() fails for names with characters above U+00FF. The buffer then still has the name of the previous file, or a mixture of both. If that was a `cyg*.dll`, it is listed once more.
- Example: A directory in PATH with cygfoo.dll, 日.txt and 日本.txt: `cygcheck -s` lists cygfoo.dll 3 times, expected once.
- Fix: Skip the file if wcstombs() returns (size_t) -1, or compare the wide name directly.
- Run: `T=60 ./run utils-cygcheck/stale-name.sh`
- Printed:

		BUG: cygcheck -s prints cygfoo.dll 3 times, expected 1

## cygcheck -i and -e fail without any message if setup.ini can't be written

- Line 2225, low, ran on Windows.
- Problem: If /etc/setup/setup.ini is too old and not writable for the user, maybe_download_setup_ini() tries LOCALAPPDATA. If that isn't set, as in the VM's ssh session, it returns NULL, and package_info() and package_search() return 1 without printing anything. The same happens if neither file can be opened.
- Example: `env -u LOCALAPPDATA cygcheck -i zsh` with a setup.ini that can't be written: no output at all, status 1. Expected: an error message.
- Fix: Print an error before both places that return NULL, e.g. "can't write setup.ini".
- Run: `T=60 ./run utils-cygcheck/localappdata.sh`
- Printed:

		BUG: cygcheck -i zsh prints nothing, not even an error message, status 1

## cygcheck complains about missing `ext-ms-*.dll`, which are never files

- Line 816, low, ran on Windows.
- Problem: track_down() hides the error only for "api-ms-win-", but Windows has a second group of API sets, "ext-ms-", which don't exist as files either. So cygcheck reports DLLs as missing for some Windows programs that are fine.
- Example: `cygcheck /cygdrive/c/Windows/System32/InfDefaultInstall.exe` prints "could not find ext-ms-win-shell-shell32-l1-2-1.dll". Expected: no error, as for `api-ms-win-*`.
- Fix: Also skip the message for names that begin with "ext-ms-".
- Run: `T=60 ./run utils-cygcheck/ext-ms.sh`
- Printed:

		BUG: cygcheck InfDefaultInstall.exe: cygcheck: track_down: could not find ext-ms-win-shell-shell32-l1-2-1.dll

## cygcheck -s -p without a REGEXP crashes

- Line 3204, low, ran on Windows.
- Problem: main() only prints the usage for missing arguments if -s isn't given. With -s -p and no argument, it calls package_grep (NULL), and strlen() crashes.
- Example: `cygcheck -s -p`: SIGSEGV, status 139. Expected: the usage, as for `cygcheck -p`.
- Fix: Call usage (stderr, 1) if grep_packages is set and argc is 0.
- Run: `T=60 ./run utils-cygcheck/no-regexp.sh`
- Printed:

		BUG: cygcheck -s -p crashes, status 139

## cygcheck -s prints a random date and size for a DLL that it can't open

- Line 894, low, ran on Windows.
- Problem: ls() doesn't check whether CreateFileW() failed. It goes on with the invalid handle, prints four error messages, and then the uninitialized contents of info and systime as size and date. A `cyg*.dll` in PATH that is a symlink of Cygwin's default kind is enough.
- Example: `ln -s /bin/cygintl-8.dll q2/cygbar.dll; PATH=/test/q2:$PATH cygcheck -s` prints "60k 29184/36221/00 ...\cygbar.dll". Expected: one error message, and no such line.
- Fix: In ls(), print "cannot open" and return if h is INVALID_HANDLE_VALUE, as track_down() does.
- Run: `T=60 ./run utils-cygcheck/ls-garbage.sh`
- Printed:

		BUG: cygcheck -s prints '   60k 29184/36221/00 C:\b\utils-cygcheck\test\q2\cygbar.dll'

## cygcheck PROGRAM never prints the version info of cygwin1.dll

- Line 789, low, ran on Windows.
- Problem: dll_info() compares path with `"\\cygwin1.dll"` after it has handled the imported DLLs. But path is the static buffer of find_on_path(), which each imported DLL overwrites. So cygwin_info() isn't called for cygwin1.dll, and only -s prints the version.
- Example: `cygcheck /bin/ls.exe` prints no "Cygwin DLL version info". With a cygcheck that copies path first, it does.
- Fix: Evaluate strstr (path, `"\\cygwin1.dll")` at the start of dll_info(), before track_down() is called for the imports. If nobody wants the 12 extra lines there, remove the call for programs instead.
- Run: `T=60 ./run utils-cygcheck/version-info.sh`
- Printed:

		BUG: cygcheck ls.exe prints 'Cygwin DLL version info' 0 times, expected 1 (cygcheck -s: 1)

## What else was checked

I read all of cygcheck.cc, which is identical to upstream's, and the parts of path.cc and dump_setup.cc that it uses, and ran every reported bug on Windows with the unchanged cygcheck. These suspicions were wrong: the data that -i --curr/--prev/--test, --requires and --build-reqs print matches an independent parser for all 38923 versions in today's setup.ini, PathMatchSpecA() handles long strings, and cygcheck -v didn't crash on the DLLs and programs in System32 that it got through before the time limit. The uninitialized size for the obcaseinsensitive registry value (line 1807) is wrong too, but always had a harmless large value, so I left it out. I didn't settle whether the exit status should be 1 when a DLL is missing (it is 0 now), nor whether -i should show installed packages that setup.ini doesn't know at all.
