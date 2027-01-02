# Utilities

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/utils/mingw/cygcheck.cc

[Programs and details](../../prime/bugs/utils-cygcheck/bugs.md)

- 2744 (high): cygcheck -i --inst prints the newest available version instead of the installed one. Fix: Pass &inst_pi.curr to package_info_print() in that branch. [inst-old.sh]
- 2640 (high): cygcheck -i leaves out many installed packages if any package name has capital letters. Fix: Use strcasecmp() in pkg_comp(). With that change, cygcheck printed all 130. [inst-case.sh]
- 988 (high): cygcheck PROGRAM doesn't look for DLLs in the directory of the program. Fix: Use strrchr (papp, `'\\'`) instead of strpbrk(), as tried with a changed cygcheck. In init_paths(), add the current directory after the Windows directories. [appdir.sh]
- 1416 (medium): cygcheck prints wrong local times whenever TZ is set, as in every login shell. Fix: At the start of main(), remove TZ with putenv ("TZ=") and call `_tzset()`, so that msvcrt uses the time zone of Windows. Put TZ back afterwards, so that -s -v still lists it. [tz.sh]
- 944 (medium): cygcheck can't follow the symlinks that Cygwin creates by default. Fix: Open files with FILE_FLAG_OPEN_REPARSE_POINT if they are reparse points, and let is_symlink() and readlink() in utils/path.cc read IO_REPARSE_TAG_LX_SYMLINK with FSCTL_GET_REPARSE_POINT. [wsl-symlink.sh]
- 2238 (medium): After a failed or interrupted download, cygcheck -i and -e find nothing for 3 hours. Fix: Download into a temporary file in the same directory, and rename it over setup.ini only after fetch_url() has succeeded. Otherwise delete it. [stale-ini.sh]
- 1080 (medium): cygcheck -s -r prints the first value of each registry key as "(default)". Fix: Print `*value_name` ? value_name : "(default)". [registry.c]
- 1343 (medium): cygcheck treats installations in non-ANSI directories as orphaned, and would delete their keys. Fix: Use RegEnumValueW(), WCHAR buffers, `_waccess()` and RegDeleteValueW(). [orphaned.sh]
- 3085 (medium): cygcheck can't find programs whose path has letters outside of Latin-1. Fix: Call setlocale (LC_CTYPE, "") in main(), which should fix letters of the ANSI code page. For all others, convert with MultiByteToWideChar (CP_ACP) and WideCharToMultiByte(), and give cygcheck a manifest that sets the code page to UTF-8. [nonascii.sh]
- 448 (medium): cygcheck python3.12 can't find python3.12.exe. Fix: If the default extension is ".exe", drop it only if the name already ends in a known extension of programs (.exe, .com, .dll ...). Otherwise try the name both with and without it, as the loop already does. [dotname.sh]
- 738 (medium): cygcheck -v crashes on an incomplete program or DLL. Fix: After each ReadFile() in dll_info(), compare the number of bytes read (junk) with the size that was asked for, and return with an error message if it is too small. Also check that the name offsets are inside the buffer. [truncated.sh]
- 367 (low): A directory in PATH hides a program of the same name from cygcheck. Fix: Ignore files with FILE_ATTRIBUTE_DIRECTORY in check_existence(). [dir-hides.sh]
- 1996 (low): cygcheck -s run in /bin falsely warns of multiple cygwin1.dlls. Fix: Skip paths[0] (the placeholder ".") in the loop over the DLLs in dump_sysinfo(). [multiple.sh]
- 2074 (low): cygcheck -k prints only the low byte of each character. Fix: Remove the cast to unsigned char. [keys.c]
- 2041 (low): cygcheck -k leaves Ctrl+C disabled in the console. Fix: Remember the mode of GetConsoleMode(), and set it again before CloseHandle(). ReadConsoleInputW() also overwrites the variable "mode", so it needs one of its own. [keys.c]
- 968 (low): cygcheck follows a loop of symlinks until its stack overflows. Fix: Count the links in find_app_on_path(), and give up with an error message after e.g. 10, which is SYMLOOP_MAX. [loop.sh]
- 1556 (low): cygcheck -s calls the client Windows Enterprise Evaluation a server. Fix: Change the string to " Enterprise (Evaluation inst.)". [edition.sh]
- 1280 (low): cygcheck -s leaves out Cygwin services whose names contain a space. Fix: Quote the name, and add another pair of quotes around the whole command, because cmd /c removes the outer ones: `"\"\"%s\" --query \"%s\"\""`. [service.sh]
- 1087 (low): cygcheck -s -r prints the previous value's text for an empty registry string. Fix: Skip the value if RegEnumValue() fails, and set value_data[dlen] = '\0' afterwards. The buffer already has one byte more than needed. [registry.c]
- 1984 (low): cygcheck -s lists a DLL again for each file with a non-Latin-1 name. Fix: Skip the file if wcstombs() returns (size_t) -1, or compare the wide name directly. [stale-name.sh]
- 2225 (low): cygcheck -i and -e fail without any message if setup.ini can't be written. Fix: Print an error before both places that return NULL, e.g. "can't write setup.ini". [localappdata.sh]
- 816 (low): cygcheck complains about missing `ext-ms-*.dll`, which are never files. Fix: Also skip the message for names that begin with "ext-ms-". [ext-ms.sh]
- 3204 (low): cygcheck -s -p without a REGEXP crashes. Fix: Call usage (stderr, 1) if grep_packages is set and argc is 0. [no-regexp.sh]
- 894 (low): cygcheck -s prints a random date and size for a DLL that it can't open. Fix: In ls(), print "cannot open" and return if h is INVALID_HANDLE_VALUE, as track_down() does. [ls-garbage.sh]
- 789 (low): cygcheck PROGRAM never prints the version info of cygwin1.dll. Fix: Evaluate strstr (path, `"\\cygwin1.dll")` at the start of dll_info(), before track_down() is called for the imports. If nobody wants the 12 extra lines there, remove the call for programs instead. [version-info.sh]

## winsup/utils/mingw/strace.cc

[Programs and details](../../prime/bugs/utils-strace/bugs.md)

- 243 (high): strace removes all double quotes from the arguments of the program it starts. Fix: In winsup/cygwin/dcrt0.cc, let the !winshell branch of quoted() keep one quote when the closing quote is followed by another one, and go on looking for the closing quote. Tried with a changed DLL: all the tested arguments then arrived unchanged. [quotes.sh]
- 311 (high): strace -p can't be interrupted with Ctrl+C, and killing it kills the traced process. Fix: In attach_process(), after DebugActiveProcess() has succeeded (before it, the call has no effect), call DebugSetProcessKillOnExit (FALSE) and SetConsoleCtrlHandler (NULL, FALSE). Tried with a changed strace.exe (strace-fix.patch): Ctrl+C then ends strace, and the process survives. Also in utils/profiler.cc. [detach.sh]
- 262 (medium): Ctrl+C has no effect on a Cygwin program that strace runs in a terminal. Fix: In winsup/cygwin/pinfo.cc:114, only set PID_DEBUGGED if `being_debugged () && !strace.active ()`. With a DLL changed like that, Ctrl+C ended the sleep, and a shell's trap for INT ran. [ctrlc.sh]
- 768 (medium): strace returns the raw exit code of whichever process ended last. Fix: Set res only if ev.dwProcessId == child_pid. Before ExitProcess(), turn a code below 0x10000 whose low byte is 0 and whose high byte is N into 128 + N. Also in utils/profiler.cc. [status.sh]
- 821 (medium): strace -T always fails with "failed to toggle tracing". Fix: Pass pid instead of child_pid. In the DLL, let `__SIGSTRACE` (sigproc.cc:1548) clear `strace._active` if it is set, and otherwise call strace.activate(). [toggle.sh]
- 616 (medium): strace -t prints the time since the program's start, not the time of day. Fix: At the first message of a child, set child->start_time to the local time as a FILETIME, minus usecs * 10. [timestamp.sh]
- 235 (medium): strace replaces an argument @FILE with the contents of the file. Fix: Also quote arguments that begin with '@'. build_argv() doesn't expand those. Also in utils/profiler.cc. [atfile.sh]
- 369 (medium): strace replaces characters outside of the ANSI codepage with ? in arguments and file names. Fix: Take the arguments from CommandLineToArgvW (GetCommandLineW ()), keep them as UTF-8, and use CreateProcessW() and `_wfopen()`. A manifest that sets activeCodePage to UTF-8 would also do on current Windows. Also in utils/profiler.cc. [ansi.sh]
- 369 (medium): strace doesn't find programs like python3.12, and runs others than PATH says. Fix: If the name has no slash, look for NAME and NAME.exe in the directories of PATH first, and pass the full path to CreateProcess() as the name of the program. Also in utils/profiler.cc. [path.sh]
- 242 (medium): strace merges or changes arguments of native programs that have backslashes before quotes. Fix: Double the backslashes before a quote and at the end of a quoted argument, but only if the program is a native one, because Cygwin's build_argv() takes backslashes literally under CYGWIN=noglob. Also in utils/profiler.cc. [native.sh]
- 1188 (medium): strace -b with about 2 MB or more crashes with a stack overflow. Fix: Use malloc(), or pass NULL as the buffer, so that setvbuf() allocates it. [bufsize.sh]
- 1038 (low): strace --crack-error-numbers doesn't exist, though --help and the manual document it. Fix: Add {"crack-error-numbers", no_argument, NULL, 'n'} to longopts, and keep the old name for compatibility. [crack.sh]
- 390 (low): strace -n leaves nearly all Windows error numbers untranslated. Fix: Also look for "windows error ", and print what follows the number after the text of the error. [crack.sh]
- 721 (low): strace doesn't flush lines about Windows events, so they come late or get lost. Fix: In proc_child(), call fflush (ofile) after each event if bufsize is 0, e.g. just before ContinueDebugEvent(). [flush.sh]
- 783 (low): strace swallows breakpoint exceptions, so a program goes on where it should die. Fix: Remember in child_list whether the first breakpoint of the process has come. Continue only that one with DBG_CONTINUE, and treat later ones like other exceptions. Also in utils/profiler.cc. [int3.c]
- 743 (low): strace cuts off names of DLLs at the first character above U+00FF. Fix: Convert dllname with WideCharToMultiByte (CP_UTF8, ...) and print it with %s. [dllname.sh]
- 503 (low): strace -f -p still attaches to the children of the traced process. Fix: Only call DebugActiveProcess (n) if forkdebug is set. [childopt.sh]
- 1175 (low): strace -q PROGRAM turns the messages on that it should suppress. Fix: Set quiet = sawquiet > 0 for both cases, or quiet = !pid || sawquiet > 0 to keep the default of today, and correct winsup/doc/utils.xml. [quiet.sh]
- 633 (low): strace -H overwrites part of the time in each line. Fix: Print the mask directly with fprintf (ofile, "%08llx ", n) before the line, instead of writing it into the buffer. [hex.sh]
- 933 (low): strace -m adds overlapping masks instead of combining them. Fix: Use retval |= thisval. [mask.sh]
- 104 (low): strace's error() overflows a 4 KB stack buffer with long arguments. Fix: Print directly to stderr with fprintf() and vfprintf(), and append strerror (errno) if geterrno is set. [longarg.sh]
- 624 (low): strace prints negative times after tracing a process for 36 minutes. Fix: Let strace::microseconds() return a long long, print it with %7D in vsprntf(), and read it with strtoull() in handle_output_debug_string(). Only shown with a changed DLL.

## winsup/utils/ssp.c

[Programs and details](../../prime/bugs/utils-ssp/bugs.md)

- 643 (high): ssp ends every Cygwin program while it starts, and any program at its first exception. Fix: Do on x86_64 what the code for AArch64 already does: set running = 0 only if event.u.Exception.dwFirstChance is 0. With that change, a Cygwin program with a thread, a signal and a fork() ran to its end under ssp. [exception.sh]
- 534 (high): ssp -s makes each new thread start one byte too late, which crashes the program. Fix: Test if (rv) instead of if (!rv) before SetThreadContext(); with that, the thread returned 5. Read the return address into a variable of its own. The block "if (!rv)" after the inner switch has the same wrong test and never runs. [thread.sh]
- 626 (high): ssp's counters have 16 bits and wrap around, so hot loops seem to cost nothing. Fix: The format of gmon.out only has 16 bits per counter. So count in 32 or 64 bits, and when writing the file, scale all counters down if one doesn't fit, and say so. At the very least, stop at 65535 and print a warning. [loop.sh]
- 625 (medium): ssp counts nothing in cygwin1.dll or other DLLs with the addresses that objdump prints. Fix: On LOAD_DLL_DEBUG_EVENT, read the preferred ImageBase from the DLL's file (hFile of the event) and remember its difference to lpBaseOfDll. Subtract it from addresses in that DLL before comparing them with low_pc and high_pc and storing call edges. [aslr.sh]
- 1048 (medium): ssp ignores the arguments of the command, and can't run a POSIX path. Fix: Build the command line from all of argv + optind, with quoting, and convert the program's name if it contains a slash, as create_child() in profiler.cc does with make_command_line() and cygpath(). Keep a single argument with spaces working as a whole command line, because that is the only way to pass arguments today. [args.sh]
- 402 (medium): Programs run by ssp don't get the environment variables. Fix: Call cygwin_internal (CW_SYNC_WINENV) before CreateProcess(), as winsup/doc/setup-env.xml describes. Also in utils/profiler.cc. [env.sh]
- 754 (medium): ssp crashes when a program loads DLLs more than about 99 times. Fix: Let dll_info[] grow with realloc(). On UNLOAD_DLL_DEBUG_EVENT, mark the entry as unloaded, so that it no longer gets new steps, and use it again if the same DLL comes back at the same address. [dlls.sh]
- 492 (medium): ssp crashes when a program has more than 100 threads at once. Fix: Put the four values into one struct per thread, and let the table grow with realloc(). That also makes the next bug easy to fix. [threads.sh]
- 512 (medium): After a thread ends, ssp stops profiling later threads, or profiles wrong ones. Fix: Move thread_step_flags[] and thread_return_address[] in the same loop, and always set thread_step_flags[] for a new thread, to 0 if it isn't traced. [late.sh]
- 583 (medium): ssp loses most function calls when it steps several threads at once. Fix: Keep last_pc and last_sp for each thread, next to thread_step_flags[]. [calls.sh]
- 1058 (medium): If high_pc - low_pc is odd, gprof can't read the calls in ssp's gmon.out. Fix: Round the range up to an even number before the malloc(), e.g. high_pc += (high_pc - low_pc) & 1. [odd.sh]
- 1056 (low): ssp crashes at the end if it can't create gmon.out. Fix: Open gmon.out before running the program, and exit with perror() if that fails. [readonly.sh]
- 735 (low): ssp -l and -v show some DLLs without a name. Fix: If the read fails, read again only up to the end of the page. Treat dll_name as an array of WCHAR when looking for the last backslash and the end. [names.sh]
- 1087 (low): ssp -l prints wrong percentages after more than 42949672 steps. Fix: Multiply with 100LL in both places, and cast the result to int for %3d. [percent.sh]

## winsup/utils/path.cc

[Programs and details](../../prime/bugs/utils-path/bugs.md)

- 439 (medium): cygcheck and strace resolve relative paths wrongly below a mount like "F:/ /f". Fix: In from_fstab_line(), remove a slash at the end of native_path and of posix_path (unless it is "/"), as mount_info::add_item() does. [driveroot.sh]
- 410 (medium): cygcheck and strace look in a directory "none" for usertemp mounts; mount -a fails. Fix: If fs_type is "usertemp", use the result of GetTempPathW() as the native path and add MOUNT_USER_TEMP and MOUNT_IMMUTABLE to the flags, as mount_info::from_fstab_line() in the DLL does. Also reported for utils/mount.cc:179. [usertemp.sh]
- 295 (medium): cygcheck and strace ignore fstab lines with the options "sparse" or "bind". Fix: Add "sparse" (MOUNT_SPARSE) and "bind" (MOUNT_BIND) to oopts[]. For a bind line, convert the first field with the mounts read so far, as the DLL does. [options.sh]
- 837 (medium): cygcheck and strace convert paths with ".." or "/./" to a wrong directory. Fix: Remove "." and ".." components from the absolute POSIX path before the loop over mount_table. [dotdot.sh]
- 470 (medium): cygcheck and strace fail with non-ASCII letters in fstab, root, current directory or symlink targets. Fix: Use UTF-8 for all strings in this file: WideCharToMultiByte (CP_UTF8) instead of wcstombs(), and GetCurrentDirectoryW(). Then convert with CP_UTF8 in wide_path.h and in strace.cc (`_wfopen`, CreateProcessW), and convert the command line of both programs to UTF-8. Also in utils/wide_path.h. [nonascii.sh]
- 826 (medium): cygcheck can't follow symlinks on network drives: `"\\server\..."` is taken as a relative path. Fix: Test isslash (s[0]) instead of s[0] == '/'. A path that begins with one or two backslashes then matches no mount point, except "/" for a single one, so return such native paths unchanged before the lookup. [unc.sh]
- 823 (medium): cygcheck and strace take ".//x" for "/x"; strace -o writes to the wrong file. Fix: After skipping the ".", skip all slashes that follow it, and go on with the relative path. [dotslash.sh]
- 541 (medium): cygcheck and strace ignore an fstab with a single line and no newline at the end. Fix: Drop the condition got > buf and make sure that buf holds an empty string if nothing was read. from_fstab_line() returns false for an empty line anyway. [oneline.sh]
- 481 (low): cygcheck doesn't find programs in /usr/bin if fstab overrides the root directory. Fix: Add the entries for /usr/bin and /usr/lib after the system-wide fstab has been read, if it has none, using the native path of the entry for "/". [override.sh]
- 231 (low): readlink() writes a zero byte behind its buffer for long .lnk symlinks. Fix: Move path[len] = '\0' into the last else branch, behind the memcpy(). wcstombs() with wlen + 1 already writes the terminating zero. [longlnk.sh]
- 98 (low): get_word() and get_dword() return uninitialized memory at the end of a file. Fix: If fewer than 2 or 4 bytes were read, call SetLastError (ERROR_HANDLE_EOF) and return -1. [emptyfile.sh]
- 353 (low): cygcheck, strace and mount -a write behind mount_table[255] with a very long fstab. Fix: Let from_fstab_line() return false before it fills a new entry if m is the last element of mount_table. Also reported for utils/mount.cc:132. [manylines.sh]
- 671 (low): cygcheck and strace ignore upper and lower case when they look for mount points. Fix: Give path_prefix_p() an argument that selects strncmp(), and use that in vcygpath() for entries without MOUNT_NOPOSIX. Keep strncasecmp() for the Windows paths in rel_vconcat(). [case.sh]
- 944 (low): cygcheck -s doesn't show the mount options dos and ihash, nor the default posix=0. Fix: Append ",dos" and ",ihash" in getmntent(), and set MOUNT_NOPOSIX for the default cygdrive entry and before read_flags() for lines of the type cygdrive, as the DLL does. [flags.sh]
- 150 (low): is_symlink() accepts .lnk files that aren't read-only, due to operator precedence. Fix: Write !(local.dwFileAttributes & FILE_ATTRIBUTE_READONLY). [readonly.sh]

## winsup/utils/mount.cc

[Programs and details](../../prime/bugs/utils-mount/bugs.md)

- 485 (medium): mount without -f replaces an existing user mount instead of failing with EBUSY. Fix: Return 1 for any entry with the same path that isn't a cygdrive automount (",noumount"), and drop the checks of mnt_type and MOUNT_SYSTEM, as mount(2) only makes user mounts. Ignore a trailing slash of posix_path in the comparison, because mount /x/ replaces /x, too. [replace.sh]
- 421 (medium): mount -m output, used as /etc/fstab, loses usertemp, a changed root and posix=1. Fix: In mount_entries(), print "none DIR usertemp OPTIONS" without ",usertemp" for such entries. Add ",override" for "/", and ",posix=1" to the cygdrive line if posix=0 is missing. [restore.sh]
- 176 (medium): mount -a fails if a path in fstab ends with a slash. Fix: Remove trailing slashes (except from "/") from the POSIX path when reading a line of fstab, and from the argument of mount POSIXPATH, before comparing. [slash.sh]
- 107 (medium): mount -a stops at the first line that fails. Fix: For lines of fstab, only print the message, remember the failure, go on, and exit with 1 at the end. Lines 164 and 165 for the cygdrive prefix need the same. [firsterror.sh]
- 186 (medium): mount POSIXPATH exits with 0 if fstab has no such line. Fix: Call exit (1) after that message. [status.sh]
- 164 (medium): mount -a replaces the user's cygdrive prefix with the system-wide one. Fix: In the cygdrive branch of from_fstab_line() in winsup/utils/path.cc, remove the condition on MOUNT_SYSTEM (line 397), so that the last line always wins, as in the DLL. Also in utils/path.cc. [userprefix.sh]
- 523 (low): mount -c and mount -a switch off posix=0, the default of the cygdrive prefix. Fix: With -c, set flags to MOUNT_NOPOSIX before CW_CVT_MNT_OPTS reads the options, so that -o posix=1 can still clear it. Do the same for the type cygdrive in from_fstab_line() of winsup/utils/path.cc. Also in utils/path.cc. [posix0.sh]
- 368 (low): mount -o OPTION POSIXPATH and mount -o OPTION -a silently ignore the option. Fix: After parsing all arguments, call usage() if `*options` is set and the command is -a or has only a POSIX path. [ignored.sh]
- 86 (low): do_mount() writes past devtmp if the Windows path has short components. Fix: Make devtmp 3 + 4 * strlen (dev) bytes long. [slashes.sh]
- Listed elsewhere: 432 (mount.cc:1247, bindflags.sh), 179 (utils/path.cc:410, usertemp.sh), 132 (utils/path.cc:353, manylines.sh).

## winsup/utils/umount.cc

[Programs and details](../../prime/bugs/utils-umount/bugs.md)

- 130 (high): umount -U removes no user mounts at all, but exits with status 0. Fix: Look for the whole option "user" in p->mnt_opts instead of p->mnt_type. A plain strstr() for ",user" is wrong: it also matches ",usertemp" of a system mount from /etc/fstab, where cygwin_umount() fails with EPERM and ends the loop. A copy with this fix (umountfix.cc in the same directory) removed all user mounts, also with such a usertemp line. Also in utils/mount.cc. [removeuser.sh]
- 113 (medium): umount fails with "Invalid argument" for path spellings that mount accepts, e.g. /q//n. Fix: In mount_info::del_item() (winsup/cygwin/mount.cc), call normalize_posix_path() instead of slashify() for POSIX paths, as add_item() does, and return its error. With a DLL changed like that, all four forms work, and a path of 1,000,000 bytes fails with ENAMETOOLONG instead of overflowing the buffer. [normpath.sh]

## winsup/utils/regtool.cc

[Programs and details](../../prime/bugs/utils-regtool/bugs.md)

- 520 (high): regtool -v list crashes on values whose type is above REG_QWORD. Fix: Print the number of the type, e.g. "0x200000", if t is not below the number of entries in types[]. [list-type.c]
- 355 (high): regtool with /proc/registry32/... silently uses the 64-bit view. Fix: Set wow64 = KEY_WOW64_32KEY or KEY_WOW64_64KEY when the prefix ends in 32 or 64. [registry32.sh]
- 403 (medium): regtool remove KEY/NAME deletes KEY itself if NAME has invalid characters. Fix: Convert all arguments with one helper function that prints an error and exits with 1 if mbstowcs() returns (size_t) -1. Lines 393, 403, 422, 704, 713 and 716 need it. [invalid-name.sh]
- 306 (medium): regtool runs into the next argument if KEY ends in a backslash or octal escape. Fix: In translate(), treat a backslash before the final NUL as a literal backslash and stop there. Define isodigit(c) as ((c) >= '0' && (c) <= '7'). [backslash-end.sh]
- 761 (medium): regtool get prints garbage or nothing for strings stored without a NUL. Fix: In cmd_get() and cmd_list(), allocate at least 5 more bytes than the data has, and set the bytes behind the data to 0 after each call. That ends strings and multi-strings, also those of odd size. [unterminated.c]
- 803 (medium): regtool -e get overflows the heap and prints a truncated string. Fix: Allocate bufsize * sizeof (wchar_t) bytes, and pass bufsize to the second call. [get-expand.sh]
- 683 (medium): regtool set silently stores other numbers than those it was given. Fix: Parse all numbers with one helper function that checks the end pointer, errno and a maximum, and fails otherwise. When guessing the type, only choose a number if there is no second value and no ERANGE. [set-number.sh]
- 390 (medium): regtool //HOST/HKLM/NAME ignores the host and changes the local registry. Fix: Instead of returning early, set value and make n the empty string, so that the code below connects to the host and then sets key = base. [remote.sh]
- 624 (medium): regtool set, add, unset and remove fail although the user has write access. Fix: Ask only for what is needed: KEY_SET_VALUE in cmd_set() and cmd_unset(), KEY_CREATE_SUB_KEY for the parent and KEY_READ for the new key in cmd_add(), and KEY_READ in cmd_remove(), because Windows checks DELETE on the subkey itself. [write-access.c]
- 795 (medium): regtool get and list silently drop text that the locale can't represent. Fix: Print wide strings with a helper function that converts character by character with wcrtomb() and prints '?' for what fails. The smallest fix is to check printf(), print an error and exit with 1. [locale-output.sh]
- 802 (low): regtool -e get doesn't expand most variables when a Cygwin program starts it. Fix: Call cygwin_internal (CW_SYNC_WINENV) before ExpandEnvironmentStringsW(). [get-expand-env.sh]
- 362 (low): regtool searches the memory behind KEY for a backslash if KEY has none. Fix: Fail with an error if the host's name isn't followed by ':', and end the loop at the NUL with the same error. Allocate strlen (n) + 3 bytes for host. [no-prefix.sh]
- 774 (low): regtool get prints nothing and exits with 0 for other value types. Fix: Add a default label to the case of REG_NONE and REG_BINARY, which writes the data as it is. [get-other-type.sh]
- 355 (low): regtool doesn't understand encoded names that path completion of /proc/registry produces. Fix: If the path has the prefix /proc/registry, decode %XX in each component after splitting it, and take @ as the default value. [encoded-name.sh]
- 418 (low): regtool load and unload do nothing and exit with 0 without a SUBKEY. Fix: Call usage() or print an error if n is empty and access is 0. [load-root.sh]
- 613 (low): regtool -v check prints "key  exists" without the name of the key. Fix: Copy argv[0] with strdup() before find_key(), and print the copy. [check-verbose.sh]
- 872 (low): regtool -v restore says "key saved to" after overwriting the key. Fix: Change the text to "key restored from %ls\n". [restore-message.sh]

## winsup/utils/setfacl.c

[Programs and details](../../prime/bugs/utils-setfacl/bugs.md)

- 347 (high): setfacl recomputes the access mask when only default entries change, and vice versa. Fix: Let check_got_mask() also note whether the input has access entries and default entries. Recompute each mask only if the input has an entry of its kind. [other-mask.sh]
- 516 (high): setfacl -m with a directory's first default entry sets a too small default mask. Fix: Call addmissing() before recompute_mask(), in the default case and in the Set case. [default-mask.sh]
- 247 (medium): setfacl -x OLD -m NEW fails with "Invalid argument" and changes nothing. Fix: In delace(), clear the freed entry after decrementing tcnt: memset (&tgt[tcnt], 0, sizeof `*tgt)`. [x-and-m.sh]
- 234 (medium): setfacl -m and -x change another user's entry if the uid is 2^31 or more. Fix: Make the parameter id of searchace() a uid_t, and compare it with (uid_t) -1 instead of id < 0, as searchace() in winsup/cygwin/sec/acl.cc does. [high-uid.sh]
- 57 (medium): setfacl -f refuses octal permissions such as u::7. Fix: At the start of getperm(), cut the string at the first blank, tab, newline, carriage return or #: in[strcspn (in, " \t\n\r#")] = '\0'. [file-digits.sh]
- 147 (medium): setfacl refuses names of users and groups that begin with a digit. Fix: If something follows the digits, go on with getpwnam() or getgrnam() instead of returning FALSE, as `__aclfromtext()` in winsup/cygwin/sec/acl.cc does. [digit-name.sh]
- 494 (low): setfacl -x d:u fails with "Invalid argument", although it is documented. Fix: Call addmissing() after delacl() in the Delete case. It adds nothing if no default entries are left. [delete-default-owner.sh]
- 208 (low): setfacl -f reads old buffer contents if the file ends with blanks without newline. Fix: Replace the loop with fb += strspn (fb, " \t"). [blank-end.sh]
- 206 (low): setfacl -f parses the rest of a line longer than 255 characters as an entry. Fix: Read the lines with getline() instead of fgets(). [long-line.sh]
- 212 (low): setfacl overflows the stack and crashes with more than 2730 entries. Fix: Return FALSE in both loops of getaclentries() if `*idx` >= MAX_ACL_ENTRIES. [too-many.sh]
- 204 (low): setfacl -f with a file it can't open prints "illegal acl entries". Fix: If fopen() fails, print the file name and strerror (errno), and exit with status 2. [no-file.sh]

## winsup/utils/getconf.c

[Programs and details](../../prime/bugs/utils-getconf/bugs.md)

- 174 (medium): getconf ULONG_MAX and getconf ULLONG_MAX print -1. Fix: Add a type for unsigned constants to conf_variable, use it for ULONG_MAX and ULLONG_MAX, and print such values with %llu. [unsigned_max.sh]
- 492 (medium): getconf hides pathconf() errors: a missing file gives "undefined" and status 0. Fix: In the PATHCONF case, call error (EXIT_FAILURE, errno, "%s", pathname) if errno is neither 0 nor EINVAL. Keep "undefined" for EINVAL, because Cygwin's pathconf() sets it if a variable doesn't apply to an existing file, such as PIPE_BUF for a regular file. NetBSD's current getconf reports these errors, too. [pathconf_error.sh]
- 178 (medium): getconf doesn't know NL_LANGMAX, `_POSIX2_EXPR_NEST_MAX` and POSIX2_EXPR_NEST_MAX, because the table misspells them. Fix: Correct the three strings to NL_LANGMAX, `_POSIX2_EXPR_NEST_MAX` and POSIX2_EXPR_NEST_MAX. [wrong_names.sh]
- 287 (low): getconf `_POSIX_SS_REPL_MAX` and four `_POSIX_TRACE_*_MAX` names print two contradictory lines. Fix: Rename the five SYSCONF rows to SS_REPL_MAX, TRACE_EVENT_NAME_MAX etc., as `<limits.h>` calls the real limits, or remove them. [two_values.sh]
- 545 (low): getconf rejects -vSPECIFICATION without a space. Fix: Use "ahv:V", store optarg in a variable, compare that with spec_table, and don't skip an operand for it any more. [attached_spec.sh]
- 462 (low): getconf -a prints the word "undefined" as the value of 20 confstr() variables. Fix: Use a_flag ? "" : "undefined" in the CONFSTR case (lines 462 and 471), too. [all_undefined.sh]

## winsup/utils/gencat.c

[Programs and details](../../prime/bugs/utils-gencat/bugs.md)

- 305 (high): gencat silently loses the first 1024 bytes of lines that are longer than 1023 bytes. Fix: Save the offset cptr - curline before xrealloc(), and set cptr to curline plus that offset afterwards. [longline.sh]
- 541 (high): gencat rejects every message file without $set, because NL_SETD is 0. Fix: Define NL_SETD as 1 in winsup/cygwin/include/nl_types.h, as NetBSD and glibc do. Changing only gencat.c isn't enough, because programs pass NL_SETD to catgets(). [noset.sh]
- 490 (medium): gencat: messages after $delset go into freed memory or into a wrong set. Fix: Use a local variable for the number of $delset instead of setid. If MCDelSet() frees curSet, set curSet to NULL, and make MCParse() select a set again before the next message (setid = 0). This needs NL_SETD to be 1, too. [delset.sh]
- 753 (medium): gencat exits with 0 and prints nothing if it can't write the catalog. Fix: Compare the result of write() with msgcat_size, and call err (1, ...) if it is different. [devfull.sh]
- 526 (medium): gencat removes all leading blanks of a message, not only the separator. Fix: After cskip(), skip exactly one character instead of calling wskip(): if (`*cptr`) { ++cptr; if (`!*cptr`) { MCAddMsg (msgid, ""); continue; } }. [spaces.sh]
- 179 (medium): gencat writes a corrupt catalog on a text mount. Fix: Add O_BINARY to both open() calls for catfile, and call setmode (STDOUT_FILENO, O_BINARY) if catfile is "-". [textmount.sh]
- 179 (low): gencat leaves an empty catalog behind if it fails. Fix: First try to open an existing catalog with O_RDWR and read it. If there is none, only create it after all message files have been parsed, right before MCWriteCat(). [leftover.sh]
- 200 (low): gencat doesn't accept "-" for stdin together with other message files. Fix: Check for "-" inside the loop over the message files, and call MCParse (STDIN_FILENO) for it, without closing the descriptor. [dash.sh]
- 310 (low): gencat treats a read error in a message file as its end. Fix: In get_line(), call err (1, "Unable to read %s", curfile) if buflen is negative. [readerr.sh]
- 204 (low): gencat's warnings about stdin name "(null)" or the catalog as the file. Fix: Set curfile = "stdin" and lineno = 0 before MCParse (STDIN_FILENO). [stdinname.sh]

## winsup/utils/newgrp.c

[Programs and details](../../prime/bugs/utils-newgrp/bugs.md)

- 216 (medium): newgrp without a group crashes if the user's passwd group has no group entry. Fix: After getgrgid (gid) at line 166, if gr is NULL, print that group `<gid>` does not exist and return 2. [nogroup.sh]
- 203 (medium): newgrp refuses the user's own primary group (SYSTEM, AzureAD users). Fix: Skip the check of the group list if gid == getgid () or gid == pw->pw_gid. [primary.c]
- 123 (medium): newgrp -l loses LANG, because TERM overwrites it. Fix: Write posix_env[idx++] in line 123. The array already has room for it. [lang.sh]
- 97 (medium): newgrp -l doesn't convert Windows variables like the DLL: SYSTEMROOT is missing, PATH gets broken. Fix: Do in create_child_env() what win32env_to_cygenv() in environ.cc does: turn the nine names in renv_arr into upper case, convert TMP, TEMP and TMPDIR with cygwin_conv_path(), and remove quotes from the elements of PATH. Or let the DLL export that function and call it. [names.sh]
- 120 (medium): newgrp -l: a HOME defined in Windows wins over the user's home directory. Fix: Skip HOME, USER and LOGNAME while copying the Windows variables, and also LANG and TERM if getenv() has a value that gets added later. [winenv.c]
- 97 (medium): newgrp -l fails if a Windows variable has a character that the locale's charset lacks. Fix: Don't give up: convert a value that wcstombs() refuses with WideCharToMultiByte (CP_UTF8, ...), or at least leave out only that variable. [winenv.c]
- 175 (low): newgrp cuts off numeric group IDs beyond 32 bits and switches to another group. Fix: Store the result of strtoul() in an unsigned long, and reject it if it is larger than UINT32_MAX - 1 before assigning it to gid. [gid.sh]
- 240 (low): newgrp can't start a shell if the shell field in /etc/passwd is empty. Fix: Use "/bin/sh" if pw->pw_shell is empty. [shell.sh]

## winsup/utils/chattr.c

[Programs and details](../../prime/bugs/utils-chattr/bugs.md)

- 211 (medium): chattr -R leaks a descriptor per directory, so it fails after about 3195 directories. Fix: Call closedir (dir) before free (subpath) at the end of chattr_dir(). Also reported for utils/lsattr.c:164. [leak.sh]
- 149 (medium): chattr can't change any attribute of offline files, such as online-only OneDrive files. Fix: In fhandler_disk_file::ioctl() in disk_file.cc, refuse only flags outside FS_FL_USER_VISIBLE, and then mask with FS_FL_USER_MODIFIABLE, as ext4 does for the same reason; fs_ioc_setflags() already keeps the other attributes. Or mask newflags with FS_FL_USER_MODIFIABLE in chattr(). [offline.sh]
- 205 (medium): chattr -R ends with status 0 although it couldn't change some files. Fix: Add a variable ret = 0 to chattr_dir(), set it to 1 if lstat(), chattr() or the recursive chattr_dir() fails, and return it. Also in utils/lsattr.c. [status.sh]
- 294 (medium): chattr -f (--force) doesn't suppress error messages. Fix: Print the messages about files in chattr(), chattr_dir() and main() only if fopt is 0. [force.sh]
- 318 (low): chattr takes an empty file name for a mode, and ignores the files after it. Fix: Also leave the loop if the argument is empty: if (!opt || `!*opt)` break;. [empty.sh]
- Listed elsewhere: 161 (fhandler/disk_file.cc:2767, chattr_rc.sh).

## winsup/utils/lsattr.c

[Programs and details](../../prime/bugs/utils-lsattr/bugs.md)

- 157 (medium): lsattr -R prints the name of the parent directory as the header of each subdirectory. Fix: Print subpath instead of path in the printf() of the header. [header.sh]
- 266 (low): lsattr without arguments exits with 0 and prints nothing if the directory is unreadable. Fix: Write ret = lsattr_dir (".") in main(). It would also help to print strerror (errno) in lsattr_dir() if opendir() fails. [unreadable.sh]
- 108 (low): lsattr prints the error of close() instead of that of the failed ioctl(). Fix: Print the message first, then call close (fd). chattr() in chattr.c has the same order in two places. Also in utils/chattr.c. [errno.sh]
- 172 (low): lsattr --version describes itself as "Get POSIX ACL information". Fix: Change the string to "List file attributes\n". [version.sh]
- Listed elsewhere: 164 (utils/chattr.c:211, leak.sh).

## winsup/utils/mingw/bloda.cc

[Programs and details](../../prime/bugs/utils-bloda/bugs.md)

- 142 (low): cygcheck -s never ends with low integrity: get_module_list() loops as long as EnumDeviceDrivers() fails. Fix: Remove get_module_list() and find_module_in_list(), and check HOOKDLLNAME with GetModuleHandleA (det->param) != NULL, which also fixes the next bug. If the list stays, leave the loop when EnumDeviceDrivers() returns FALSE. [lowil.sh]
- 142 (low): cygcheck -s never detects the hook DLL wxvault.dll (Embassy Trust Suite), even if it is loaded. Fix: Replace the driver list by GetModuleHandleA (det->param) != NULL: cygcheck uses user32.dll, so Windows loads the DLLs of AppInit_DLLs into it, too. Don't only repair the loop: line 152 allocates name[0] instead of name[i], so GetDeviceDriverBaseNameA() would then get a NULL buffer, which crashed in a test, and without elevation Windows 11 gave address 0 and the name ntoskrnl.exe for all 171 drivers. [hookdll.sh]
