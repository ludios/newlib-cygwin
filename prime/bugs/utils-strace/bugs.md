# Bugs found in winsup/utils/mingw/strace.cc

[README.md](../README.md) explains this.

## strace removes all double quotes from the arguments of the program it starts

- Line 243, high, ran on Windows.
- Problem: make_command_line() writes a quote inside a quoted argument as two quotes. strace also sets CYGWIN=noglob, and in that mode quoted() in winsup/cygwin/dcrt0.cc (the `if (!winshell)` branch) simply removes pairs of quotes and doesn't know "". So the traced Cygwin program silently gets other arguments than without strace.
- Example: strace -o /dev/null printf '%s' '{"a": "b c"}' prints {a: b c}, expected {"a": "b c"}. Also, strace bash -c 'echo "a b"' prints "a b" with one space.
- Fix: In winsup/cygwin/dcrt0.cc, let the !winshell branch of quoted() keep one quote when the closing quote is followed by another one, and go on looking for the closing quote. Tried with a changed DLL: all the tested arguments then arrived unchanged.
- Run: `./run utils-strace/quotes.sh`
- Printed:

		BUG: strace printf %s '{"a": "b  c"}' printed {a: b  c}, expected {"a": "b  c"}

## strace -p can't be interrupted with Ctrl+C, and killing it kills the traced process

- Line 311, high, ran on Windows.
- Problem: attach_process() never calls DebugSetProcessKillOnExit (FALSE), so Windows ends the traced process as soon as strace ends. Ctrl+C doesn't work either: loading cygwin1.dll makes strace ignore it (init_console_handler (false) in dll_entry()), and only create_child() undoes that. So there is no way to stop tracing a running process without losing it, while Linux detaches.
- Example: sleep 15 & strace -p $! -o log, then press Ctrl+C: nothing happens. Then kill strace: the sleep dies, too. Expected: strace detaches and the process goes on.
- Fix: In attach_process(), after DebugActiveProcess() has succeeded (before it, the call has no effect), call DebugSetProcessKillOnExit (FALSE) and SetConsoleCtrlHandler (NULL, FALSE). Tried with a changed strace.exe ([strace-fix.patch](strace-fix.patch)): Ctrl+C then ends strace, and the process survives.
- Also in: utils/profiler.cc
- Run: `T=60 ./run utils-strace/detach.sh`
- Printed:

		BUG: the program died together with strace -p, expected it to go on; BUG: strace -p ended 14.2 s after its start, Ctrl+C came after 4 s

## Ctrl+C has no effect on a Cygwin program that strace runs in a terminal

- Line 262, medium, ran on Windows.
- Problem: strace's ctrl_c() swallows Ctrl+C and leaves it to the program. But the DLL marks the traced program PID_DEBUGGED (winsup/cygwin/pinfo.cc:114), and fhandler_termios::process_sigs() takes that for a program under gdb, so it only sends a CTRL_C_EVENT and no SIGINT. In a pty, Cygwin programs ignore CTRL_C_EVENT, so nobody reacts.
- Example: In a pty (e.g. mintty): strace -o log sleep 10, then Ctrl+C after 4 s: it goes on until the 10 s are over. Expected: sleep ends at once, as it does without strace, and a handler for SIGINT runs.
- Fix: In winsup/cygwin/pinfo.cc:114, only set PID_DEBUGGED if `being_debugged () && !strace.active ()`. With a DLL changed like that, Ctrl+C ended the sleep, and a shell's trap for INT ran.
- Run: `T=60 ./run utils-strace/ctrlc.sh`
- Printed:

		ok: sleep 10 ended after 4.2 s, Ctrl+C came after 4 s; BUG: strace -o /dev/null sleep 10 ended after 10.3 s, Ctrl+C came after 4 s

## strace returns the raw exit code of whichever process ended last

- Line 768, medium, ran on Windows.
- Problem: proc_child() overwrites res at the end of every process, not only for the program that strace started (child_pid). With -w, the last process is often the console host, whose code is 109. Also, a program that was killed by signal N has the Windows exit code N << 8, of which Cygwin only keeps the lower 8 bits, so a killed program looks successful.
- Example: strace -o /dev/null sh -c 'sleep 1 & exit 3' returns 0, expected 3. strace -o /dev/null sh -c 'kill -9 $$' returns 0, expected 137. strace -w sh -c 'exit 3' returns 109, expected 3.
- Fix: Set res only if ev.dwProcessId == child_pid. Before ExitProcess(), turn a code below 0x10000 whose low byte is 0 and whose high byte is N into 128 + N.
- Also in: utils/profiler.cc
- Run: `./run utils-strace/status.sh`
- Printed:

		BUG: strace -o /dev/null sh -c sleep 1 & exit 3 returned 0, expected 3; BUG: strace -o /dev/null sh -c kill -9 $$ returned 0, expected 137; BUG: strace -o /dev/null -w sh -c exit 3 returned 109, expected 3

## strace -T always fails with "failed to toggle tracing"

- Line 821, medium, ran on Windows.
- Problem: dotoggle() passes the Windows pid to cygwin_internal (CW_STRACE_TOGGLE), which expects a Cygwin pid, so no process is found. With the right pid, nothing would change either: strace::activate() in winsup/cygwin/strace.cc does nothing if tracing is already on, and nothing ever turns it off.
- Example: sleep 10 & strace -p $! -o log & strace -T -p PID_OF_SLEEP prints "failed to toggle tracing for process" and returns 1. Expected: tracing stops, and the next -T starts it again.
- Fix: Pass pid instead of child_pid. In the DLL, let `__SIGSTRACE` (sigproc.cc:1548) clear `strace._active` if it is set, and otherwise call strace.activate().
- Run: `./run utils-strace/toggle.sh`
- Printed:

		strace.exe: failed to toggle tracing for process 1500<15552>

## strace -t prints the time since the program's start, not the time of day

- Line 616, medium, ran on Windows.
- Problem: The time is computed from child->start_time, but the code that sets it has been disabled with `#if 1` in line 546 since 2011 (commit 07e7349db295 or so, `"Disable code which attempted to add stuff in between '****' blocks")`. So start_time is always 0, and the output starts at 00:00:00.
- Example: strace -t -o log true at 13:02:05 prints 00:00:00 in each line. Expected: 13:02:05, as -t is documented as "an absolute hh:mm:ss timestamp".
- Fix: At the first message of a child, set child->start_time to the local time as a FILETIME, minus usecs * 10.
- Run: `./run utils-strace/timestamp.sh`
- Printed:

		BUG: strace -t printed 00:00:00, expected about 13:02:05

## strace replaces an argument @FILE with the contents of the file

- Line 235, medium, ran on Windows.
- Problem: make_command_line() only quotes arguments with white space or quotes. Cygwin's build_argv() replaces an unquoted @FILE on a command line from a Windows program with the words in that file, if it exists. So the traced program gets other arguments than without strace.
- Example: echo one two > atfile; strace printf '[%s]' @atfile prints [one][two], expected [@atfile]. In the same way, strace curl -d @data.json URL would get the contents as arguments.
- Fix: Also quote arguments that begin with '@'. build_argv() doesn't expand those.
- Also in: utils/profiler.cc
- Run: `./run utils-strace/atfile.sh`
- Printed:

		BUG: strace printf '[%s]' @atfile printed [one][two], expected [@atfile]

## strace replaces characters outside of the ANSI codepage with ? in arguments and file names

- Line 369, medium, ran on Windows.
- Problem: strace uses main(), CreateProcessA() and fopen(), so all arguments go through the ANSI codepage of Windows. Each character that it lacks becomes a question mark, in the program's arguments, its name, and the file name of -o.
- Example: With codepage 1252 and a UTF-8 locale, strace printf %s 日本 prints ??, expected 日本. strace -o /tmp/日本.txt true fails with "can't open /tmp/??.txt: Invalid argument".
- Fix: Take the arguments from CommandLineToArgvW (GetCommandLineW ()), keep them as UTF-8, and use CreateProcessW() and `_wfopen()`. A manifest that sets activeCodePage to UTF-8 would also do on current Windows.
- Also in: utils/profiler.cc
- Run: `./run utils-strace/ansi.sh`
- Printed:

		BUG: strace printf %s 日本 printed ??, expected 日本

## strace doesn't find programs like python3.12, and runs others than PATH says

- Line 369, medium, ran on Windows.
- Problem: create_child() lets CreateProcess() search for a name without a slash. That doesn't append .exe if the name contains a dot, and it looks into strace's own directory (/bin), the current directory and the Windows directories before it looks into PATH.
- Example: strace python3.12 -c 'print(1)' fails with "error creating process python3.12, (error 2)", though the shell can run it. If /tmp/a is first in PATH and has zz.exe, and the current directory has another zz.exe, strace zz runs the one in the current directory.
- Fix: If the name has no slash, look for NAME and NAME.exe in the directories of PATH first, and pass the full path to CreateProcess() as the name of the program.
- Also in: utils/profiler.cc
- Run: `./run utils-strace/path.sh`
- Printed:

		BUG: strace can't start prog-1.2, but the shell can; BUG: strace ran zz from the current directory, but PATH has /tmp/a

## strace merges or changes arguments of native programs that have backslashes before quotes

- Line 242, medium, ran on Windows.
- Problem: Native Windows programs read `\"` as a literal quote. make_command_line() doesn't double backslashes that come before a quote or at the end of a quoted argument, so the closing quote gets lost, and the next argument becomes part of this one.
- Example: `strace ./nargs 'C:\Program Files\' x`: the program gets one argument, C:\Program Files" x, expected two: C:\Program Files\ and x.
- Fix: Double the backslashes before a quote and at the end of a quoted argument, but only if the program is a native one, because Cygwin's build_argv() takes backslashes literally under CYGWIN=noglob.
- Also in: utils/profiler.cc
- Run: `CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32 -lshell32" ./run utils-strace/nargs.c && ./run utils-strace/native.sh`
- Printed:

		BUG: under strace, a native program got [C:\Program Files" a"b c][d], expected [C:\Program Files\][a\"b c][d]

## strace -b with about 2 MB or more crashes with a stack overflow

- Line 1188, medium, ran on Windows.
- Problem: The buffer for setvbuf() comes from alloca(), with any size that the user gives, but the stack of strace.exe has only 2 MB. strace dies without a message, before it starts the program.
- Example: strace -b 4194304 -o log true ends with STATUS_STACK_OVERFLOW (0xC00000FD, exit status 127 in bash), and log is empty. Expected: a normal trace. 2000000 also crashes, 1000000 works.
- Fix: Use malloc(), or pass NULL as the buffer, so that setvbuf() allocates it.
- Run: `./run utils-strace/bufsize.sh`
- Printed:

		BUG: strace -b 4194304 crashed (exit status 127, 0 lines of output), expected exit status 0

## strace --crack-error-numbers doesn't exist, though --help and the manual document it

- Line 1038, low, ran on Windows.
- Problem: The table of long options calls the option translate-error-numbers, while usage() and winsup/doc/utils.xml call it crack-error-numbers.
- Example: strace --crack-error-numbers true prints "unknown option -- crack-error-numbers" and returns 1. Expected: the same as strace -n true.
- Fix: Add {"crack-error-numbers", no_argument, NULL, 'n'} to longopts, and keep the old name for compatibility.
- Run: `./run utils-strace/crack.sh`
- Printed:

		C:\b\utils-strace\bin\strace.exe: unknown option -- crack-error-numbers

## strace -n leaves nearly all Windows error numbers untranslated

- Line 390, low, ran on Windows.
- Problem: output_winerror() only looks for "Win32 error N", which the DLL prints for %E. The usual messages about errors, from winsup/cygwin/errno.cc, say "windows error N", and stay as they are. If it does translate one, it drops the rest of the line after the number.
- Example: strace -n -o log cat /nonexistent/x: log still contains "status 0xC000003A -> windows error 3" and "windows error 3 == errno 2". Expected: "The system cannot find the path specified."
- Fix: Also look for "windows error ", and print what follows the number after the text of the error.
- Run: `./run utils-strace/crack.sh`
- Printed:

		BUG: strace -n left 2 times 'windows error 3', expected the text of the error

## strace doesn't flush lines about Windows events, so they come late or get lost

- Line 721, low, ran on Windows.
- Problem: Without -b, each message of the DLL gets flushed, but the "--- Process ..." lines only go into the buffer of stdio. For a native program nothing is written until the buffer is full or strace ends. If strace is killed, or the program hangs while it loads DLLs, the lines that tell why are missing.
- Example: strace -o log ping -n 6 127.0.0.1: after 4 s, log is still empty. At the end it has 23 lines, most of them from the first second.
- Fix: In proc_child(), call fflush (ofile) after each event if bufsize is 0, e.g. just before ContinueDebugEvent().
- Run: `./run utils-strace/flush.sh`
- Printed:

		BUG: after 4 s, the log had 0 complete lines, at the end 23, though nearly all events were in the first second

## strace swallows breakpoint exceptions, so a program goes on where it should die

- Line 783, low, ran on Windows.
- Problem: Every STATUS_BREAKPOINT is continued with DBG_CONTINUE, and nothing is logged. That is right for the breakpoint that Windows raises when a debugger starts or attaches, but an int3 or DebugBreak() of the program itself, e.g. from a failed assertion, then has no effect.
- Example: A program that runs int3 and then prints "after" ends at the int3 without strace, but prints "after" under strace. On Linux, it dies with SIGTRAP with and without strace.
- Fix: Remember in child_list whether the first breakpoint of the process has come. Continue only that one with DBG_CONTINUE, and treat later ones like other exceptions.
- Also in: utils/profiler.cc
- Run: `./run utils-strace/int3.c`
- Printed:

		BUG: int3 in a program printed "before " without strace, "before after" with strace

## strace cuts off names of DLLs at the first character above U+00FF

- Line 743, low, ran on Windows.
- Problem: fprintf() with %ls converts the name in the C locale. That fails for characters above U+00FF, so the rest of the name is missing. Characters from U+0080 to U+00FF come out as single Latin-1 bytes, not as UTF-8 like the rest of the output.
- Example: A program in /tmp/日本 loads cygwin1.dll from there: the log says "loaded C:\b\utils-strace\tmp\ at 00007ffb49c00000". Expected: `C:\b\utils-strace\tmp\日本\cygwin1.dll`.
- Fix: Convert dllname with WideCharToMultiByte (CP_UTF8, ...) and print it with %s.
- Run: `./run utils-strace/dllname.sh`
- Printed:

		BUG: --- Process 22908 (pid: 1535) loaded C:\b\utils-strace\tmp\ at 00007ffb49c00000, expected C:\b\utils-strace\tmp\日本\cygwin1.dll

## strace -f -p still attaches to the children of the traced process

- Line 503, low, ran on Windows.
- Problem: With -p, the DLL tells strace about each child (`_STRACE_CHILD_PID`), and handle_output_debug_string() attaches to it without looking at forkdebug. So -f, which turns tracing of children off, doesn't do that for forked children. strace logs their events and also waits for them to end.
- Example: sh -c 'sleep 2; (sleep 1); :' & strace -f -p $! -o log: log has the events of 2 processes, expected 1.
- Fix: Only call DebugActiveProcess (n) if forkdebug is set.
- Run: `./run utils-strace/childopt.sh`
- Printed:

		BUG: strace -f -p attached to 2 processes, expected 1

## strace -q PROGRAM turns the messages on that it should suppress

- Line 1175, low, ran on Windows.
- Problem: Without -p, strace is quiet by default, and -q toggles that, so it prints "Windows process N attached" and "detached". --help says that -q suppresses these messages, and utils.xml says that the default is quiet with -p and not quiet otherwise, which is also the wrong way round.
- Example: strace -q -o log true prints 2 messages, and strace -o log true prints none. Expected: none with -q.
- Fix: Set quiet = sawquiet > 0 for both cases, or quiet = !pid || sawquiet > 0 to keep the default of today, and correct winsup/doc/utils.xml.
- Run: `./run utils-strace/quiet.sh`
- Printed:

		BUG: with -q, strace true printed 2 messages about attaching, without -q 0, expected 0 with -q

## strace -H overwrites part of the time in each line

- Line 633, low, ran on Windows.
- Problem: The code makes room for 8 characters before the line, but "%012llx" writes 12 digits, and then a space. So the first 5 characters of the line get lost: the delta, or with -d the first digits of the time. Until the 64-bit port, the format had 8 digits.
- Example: strace -H -d -o log sleep 1: the last line begins with "000000000800 77 [main]". Expected: 000000000800 and then a time of 7 digits, such as 1096877.
- Fix: Print the mask directly with fprintf (ofile, "%08llx ", n) before the line, instead of writing it into the buffer.
- Run: `./run utils-strace/hex.sh`
- Printed:

		BUG: 000000000800 77 [main] sleep 109 pinfo::exit: Calling ExitProcess n 0x0, exitcode 0x0, expected a time of 7 digits after the hex number

## strace -m adds overlapping masks instead of combining them

- Line 933, low, ran on Windows.
- Problem: parse_mask() uses += for the parts of the mask. If a bit is in two of them, it carries over into the next bit, so strace silently shows other messages than asked for.
- Example: strace -m debug+0x40 true: both parts mean 0x40, but the mask becomes 0x80 (paranoid), and the log has 27 instead of 127 lines. In the same way, syscall,syscall becomes startup.
- Fix: Use retval |= thisval.
- Run: `./run utils-strace/mask.sh`
- Printed:

		BUG: -m debug shows 127 lines, but -m debug+0x40, the same mask, 27

## strace's error() overflows a 4 KB stack buffer with long arguments

- Line 104, low, ran on Windows.
- Problem: error() and warn() format into char buf[4096] with vsprintf(). The name of the program, the file name of -o and the mask go in there unchecked, so a longer one overwrites the stack behind the buffer, including the arguments of error() that are still to be printed.
- Example: strace with a name of 5000 zeros prints "(error 808464432)", which is the text "0000". Expected: the real error number, such as 2 or 206.
- Fix: Print directly to stderr with fprintf() and vfprintf(), and append strerror (errno) if geterrno is set.
- Run: `./run utils-strace/longarg.sh`
- Printed:

		BUG: the error number is (error 808464432), which is '0000' from the name, expected 2, 3, 123 or 206

## strace prints negative times after tracing a process for 36 minutes

- Line 624, low, ran on Windows with a changed DLL.
- Problem: The DLL counts the microseconds since the start of the trace in an int (strace::microseconds() in winsup/cygwin/strace.cc), which overflows after 2147 s and is printed with %7d. strace.cc reads the number as an unsigned DWORD, but copies the text of the DLL to the log.
- Example: Trace a server for more than 35.8 minutes: the time jumps from 2147483647 to -2147483648, and then counts up from there. Expected: it goes on growing.
- Fix: Let strace::microseconds() return a long long, print it with %7D in vsprntf(), and read it with strtoull() in handle_output_debug_string().
- Printed:

		With a DLL whose clock started 0.2 s before the overflow, a line that began with "362 2147284009 [main] sleep" was followed 1 s later by "205 -2146593556 [main] sleep".

## What else was checked

I read all of strace.cc, the DLL's side of it (strace.cc, spawn.cc, dcrt0.cc, termios.cc, pinfo.cc) and the documentation, and tried every option except --help's contents on Windows; upstream's strace.cc of today is identical, so none of this is fixed there. These suspicions were wrong: output with -b to stdout isn't lost at the end, -o /dev/null, single quotes, wildcards, empty arguments and newlines work, 32-bit programs run, and the offsets in handle_output_debug_string() stay inside the buffer. The four mask names flush, inherit, exitdump and nomutex have no effect, and scripts can't be started (error 193 by reading, not tried), which I left out as missing features. utils/profiler.cc is a copy of much of this code and has several of the same bugs, which I confirmed by running it, except for the lost double quotes, which it doesn't have.
