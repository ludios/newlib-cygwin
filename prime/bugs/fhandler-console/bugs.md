# Bugs found in winsup/cygwin/fhandler/console.cc

[README.md](../README.md) explains this.

## write() of an escape sequence with a NUL byte to a console ends the process

- Line 163, high, ran on Windows.
- Problem: `write_pending_buffer::send()` converts the collected sequence with `f_mbtowc()`, which returns 0 for a NUL. The loop then never advances, and writes zeros past the end of `bufw[256]` up the whole stack. So `cat` of a file with e.g. ESC NUL, ESC [ NUL, or a title that ends with NUL kills the program, in a pseudo console such as Windows Terminal's, too.
- Example: write (1, "\033\0", 2) in a console: segmentation fault. Expected: NUL is ignored and write() returns 2. `printf '\033]0;title\0'` in bash: bash ends silently with status 0.
- Fix: In `send()`, treat a return value of 0 as 1 byte, or don't put NUL bytes into `wpbuf`.
- Run: `./run fhandler-console/escnul.c`
- Printed:

		BUG: write (1, "\033\0", 2); _exit (7): wait status 0xb (expected: 0x700)

## First key after resizing the window is often swallowed by read() in a console

- Line 1971, high, ran on Windows.
- Problem: `process_input_message()` calls `send_winch_maybe()`, which releases `input_mutex` while it sends SIGWINCH. Meanwhile `cons_master_thread()` removes the WINDOW_BUFFER_SIZE_EVENT, but `discard_key_events (discard_len)` (line 2011) still removes one record. ReadConsoleInputW() then blocks with `input_mutex` and `attach_mutex` held until a key is pressed, and eats that key.
- Example: One process reads from a raw console and handles SIGWINCH; the window changes its size, and 150 ms later a key is pressed. 16 of 127 keys (6 of 133 in a second run) never arrive; expected: all arrive.
- Fix: Discard the processed records before `input_mutex` is released for the signal, and set `discard_len` to 0 then.
- Run: `T=70 ./run fhandler-console/keylost.c`
- Printed:

		BUG: read () didn't get 16 of 127 keys that were pressed after the size changed (expected: 0)

## Programs that call poll(), read() or TIOCGWINSZ regularly miss many SIGWINCH in a console

- Line 1341, high, ran on Windows.
- Problem: SIGWINCH is only sent if `con.fillin()` finds a size that differs from the shared `con.dwWinSize`. But other callers of `con.fillin()` update that field without sending the signal: TIOCGWINSZ, `set_cursor_maybe()` in each poll(), select() and read(), and ESC 7 and ESC 8. If one of them is first, the signal never comes, and the program keeps drawing for the old size.
- Example: The window changes its size 20 times, 200 ms apart, while the program calls poll (..., 16) in a loop: 9 SIGWINCH (14 in a second run). Expected: 20, as with usleep() instead of poll(). With a loop of TIOCGWINSZ only 2 came.
- Fix: Keep the size that was last signalled in a field of its own in `dev_console`, and compare with that one in `send_winch_maybe()` and `cons_master_thread()`.
- Run: `T=60 ./run fhandler-console/sigwinch.c`
- Printed:

		BUG: poll (..., 16) in a loop: 9 SIGWINCH for 20 changes of the size (expected: 20)

## Console read() fails with EINTR on Ctrl+C although SIGINT is ignored or blocked

- Line 1508, medium, ran on Windows.
- Problem: After a signal from the keyboard, `read()` only looks at SA_RESTART in `sa_flags`. It doesn't check whether the signal is ignored or blocked, so it returns EINTR though no handler has run. Programs that inherit an ignored SIGINT then stop with an error.
- Example: bash -c "trap '' INT; exec sed -n 's/^/got /p'", then Ctrl+C: "sed: read error on stdin: Interrupted system call", status 4. Expected: sed goes on reading.
- Fix: Return EINTR only if the signal has a handler, isn't blocked and lacks SA_RESTART; otherwise `continue`.
- Run: `T=40 ./run fhandler-console/ignored.c`
- Printed:

		BUG: trap '' INT; sed, Ctrl+C: sed ends with status 4 (expected: 0)

## Console input taken by poll() or read() is lost for children, or read twice

- Line 74, medium, ran on Windows.
- Problem: poll(), select() and read() move a whole line from the shared console into `con_ra` and `input_ready`, which belong to one process. A child started with exec() never sees it, and after a mere fork() both processes read the same rest. What is left when a process ends is lost.
- Example: Type "hello" and Enter, call poll(), then run `head -n1`: it waits forever. Or read() 1 byte and fork(): the child and the parent both read "ello\n". Expected, as with ptys and on Linux: each byte is read once, by whoever reads first.
- Fix: Keep the read-ahead buffer and `input_ready` in the shared memory of the console (`con`), protected by `input_mutex`.
- Run: `./run fhandler-console/inherit.c`
- Printed:

		BUG: poll () = 1, then 'timeout 2 head -n1' ends with status 124 (expected: 0)

## write() of 64 KiB or more to a console drops one character per 64 KiB

- Line 4096, medium, ran on Windows.
- Problem: `write_normal()` takes up to CONVERT_LIMIT (65536) bytes per round. `str_to_con()` converts them with a buffer of CONVERT_LIMIT characters, of which one is reserved for the NUL. So the last character of each full round is silently dropped. Programs such as `cat` write blocks of this size.
- Example: write() of 65540 ASCII characters, 100 per line, without ESC: one digit is missing on the screen, though write() returns 65540. Expected: all of them.
- Fix: Stop at CONVERT_LIMIT - 1 bytes, in the loop's condition and in the check after `write_console()` (line 4148).
- Run: `./run fhandler-console/lost64k.c`
- Printed:

		BUG: write () = 65540, the last line is '012345678901234567890123456789012346789' (expected: '0123456789012345678901234567890123456789')

## Emoji are garbled in a console if split between two writes, or when echoed

- Line 4101, medium, ran on Windows.
- Problem: With a 16-bit wchar_t, `__utf8_mbtowc()` returns 3 and the high surrogate for the first 3 bytes of a 4-byte character, not -2. So `write_normal()` doesn't see that the character is truncated, and prints the two halves separately. The echo of a typed emoji goes the same way, and after `f0 9f 98` a following valid `A` is swallowed.
- Example: write (1, "\xf0\x9f", 2), then write (1, "\x98\x80|", 3): the screen shows U+FFFD, a replacement character and '|'. Expected: the emoji and '|', as with one write().
- Fix: When `f_mbtowc()` returns a high surrogate (`ps.__count == 4`), convert the next byte, too: if there is none, store all bytes in `trunc_buf`, and if it is invalid, treat the sequence as invalid. Do that in the `trunc_buf` branch as well.
- Run: `./run fhandler-console/emoji.c`
- Printed:

		BUG: split after 2 bytes: screen shows '�□|' (expected: '�|')

## Opening a console whose first process has ended redirects output and breaks its programs

- Line 2159, medium, ran on Windows.
- Problem: If the owner of a console has ended, `open()` makes the calling process the owner, even if it is attached to another console. Its output then goes to its own console. Programs in the opened console try to attach to the new owner, and their write() fails.
- Example: The first Cygwin process of /dev/cons1 has ended and others still run there; a process in /dev/cons0 opens /dev/cons1 and writes "HELLO": it appears on /dev/cons0. write() of the programs in /dev/cons1 fails with EBADF while it is open. Expected: HELLO appears on /dev/cons1, and the programs there go on.
- Fix: Only take the ownership if the process is attached to that console (`GetConsoleWindow ()` equals the window of this unit). Otherwise make another living process of that console the owner, or fail.
- Run: `T=40 ./run fhandler-console/owner.c`
- Printed:

		BUG: write (fd of /dev/cons1, "HELLO") = 5, and our console, /dev/cons0, shows 'HELLO' (expected: '')

## Invalid byte written to /dev/cons4 by an elevated process detaches it from its console

- Line 4013, medium, ran on Windows.
- Problem: `write_replacement_char()` calls `check_font (get_output_handle (), unit)`, but the second parameter is the process ID of the owner. In /dev/cons4 that is process 4 (System), which an elevated process can open. So it frees its console, tries to attach to System's, and can't come back.
- Example: As administrator in /dev/cons4: write (1, "a\xffb", 3) = -1, and all later writes fail, too. Expected: 3, and a replacement character on the screen. cons5 and cons6 did the same; cons1 to cons3, and processes that aren't elevated, work.
- Fix: Pass `con.owner` instead of `unit`.
- Run: `ADMIN=1 T=40 ./run fhandler-console/fontpid.c`
- Printed:

		BUG: /dev/cons4: write (1, "a\xffb", 3) = -1, then write (1, "x", 1) = -1, and GetConsoleWindow () = 0x0 (expected: 3, 1, not nil)

## Console read() with VMIN > 1 loses bytes already read when a signal arrives

- Line 1574, medium, ran on Windows.
- Problem: At `sig_exit`, `read()` always returns -1 with EINTR, even if `copied_chars` bytes have already been taken from the console. These bytes are lost.
- Example: Raw mode with VMIN 5, type "abc", then SIGALRM with a handler: read() = -1, EINTR, and the next read() only gives what was typed later. Expected, as on Linux and in a pty: 3.
- Fix: At `sig_exit`, return `copied_chars` if it isn't 0.
- Run: `./run fhandler-console/partial.c`
- Printed:

		BUG: VMIN 5, 'abc', signal: read () = -1, Interrupted system call; then 'defgh': read () gives 'defgh' (expected: 3, then 'defgh')

## Console read() treats VMIN 0 and VTIME wrongly and fails with EAGAIN

- Line 1428, medium, ran on Windows.
- Problem: With VMIN 0 the timeout is always 0, so VTIME is ignored, and without input the result is -1 with EAGAIN instead of 0. With VMIN 1 and VTIME > 0, the timer already runs before the first byte. ptys have the same bugs, except that they wait for VTIME if VMIN is 0.
- Example: Blocking read() in raw mode without input. VMIN 0, VTIME 10: -1, EAGAIN at once; expected 0 after 1 s. VMIN 1, VTIME 10: -1, EAGAIN after 1 s; expected: waits for the first byte.
- Fix: Use VTIME as the timeout if VMIN is 0, and return 0 when it expires. If VMIN > 0, wait without a limit for the first byte, and use VTIME only between bytes.
- Also in: fhandler/pty.cc
- Run: `./run fhandler-console/vtime.c`
- Printed:

		BUG: VMIN 0, VTIME 10: read () = -1, Resource temporarily unavailable after 0 ms (expected: 0 after 1000 ms)

## tcsetattr(TCSAFLUSH) doesn't discard what was typed, in consoles and ptys

- Line 2641, medium, ran on Windows.
- Problem: `tcsetattr()` ignores its first argument, the action. So with TCSAFLUSH, input that was typed before stays and is read later, e.g. as the answer to a password prompt. The slave side of a pty has the same bug.
- Example: Type "typeahead" and Enter, call tcsetattr (0, TCSAFLUSH, &t), then a nonblocking read(): 10 bytes. Expected, as on Linux: -1, EAGAIN.
- Fix: Call `tcflush (TCIFLUSH)` if the action is TCSAFLUSH, in both files.
- Also in: fhandler/pty.cc
- Run: `./run fhandler-console/flush.c`
- Printed:

		BUG: console: read () = 10 after TCSAFLUSH (expected: -1)

## FIONREAD on a console returns 0 although read() has data

- Line 2542, medium, ran on Windows.
- Problem: FIONREAD only counts the records that are still in the console. What poll(), select() or a shorter read() has already moved into `con_ra` isn't counted. The usual order, poll() and then FIONREAD, thus gives 0, which programs take for the end of the input.
- Example: Type "hello" and Enter, call poll(), then ioctl (0, FIONREAD, &n): n = 0. Expected: 6.
- Fix: Add what is left in `con_ra` (`ralen - raixget`) and in `con.cons_rapoi` to the result.
- Run: `./run fhandler-console/fionread.c`
- Printed:

		BUG: FIONREAD after poll (): 0 (expected: 6)

## OSC 4, 10 to 19, etc. don't set colors after any CSI ? sequence

- Line 4377, medium, ran on Windows.
- Problem: OSC sequences for colors are dropped if `con.saw_question_mark` is set, which is meant for queries. But ESC ] doesn't reset it, so it is still set from an earlier CSI ? sequence or an earlier query. The next colors are then ignored until some CSI without `?` comes.
- Example: printf '\033[?25h\033]4;1;rgb:44/55/66\007': color 1 stays as it was. Expected: it changes, as it does after '\033[m'.
- Fix: Set `con.saw_question_mark = false` in the branch for `]`.
- Run: `./run fhandler-console/palette.c`
- Printed:

		BUG: after CSI ? 25 h, OSC 4 gives color 1 the BGR value 332211 (expected: 665544)

## ESC 8 in a console restores neither the colors nor the row after scrolling

- Line 4326, medium, ran on Windows.
- Problem: In the xterm mode, Cygwin handles ESC 7 and ESC 8 itself and only saves the absolute position in the screen buffer. Attributes, colors and the character set aren't restored. If the window has scrolled in between, the cursor goes to the wrong row.
- Example: printf '\0337\033[31m\0338X': X is red; expected: the default color. ESC 7 in the last row, 4 new lines, ESC 8: row 26; expected: row 30. Without Cygwin, the same console does both right.
- Fix: Send ESC 7 and ESC 8 to the console as well, and save the row relative to the top of the window.
- Run: `./run fhandler-console/decrc.c`
- Printed:

		BUG: ESC 7, CSI 31 m, ESC 8, X: X has the attributes 0x4 (expected, as without Cygwin: 0x7)

## read(fd, buf, 0) on a console waits for input instead of returning 0

- Line 1434, medium, ran on Windows.
- Problem: `read()` enters its waiting loop without looking at `buflen`. So a read of 0 bytes, which should return at once, blocks until a key is pressed (or Enter, in canonical mode). ptys do it right.
- Example: read (0, b, 0) on a console without input: blocks until alarm() interrupts it, then -1, EINTR. Expected, as on Linux: 0 at once.
- Fix: Return at the start of `read()` if `buflen` is 0.
- Run: `./run fhandler-console/read0.c`
- Printed:

		BUG: read (0, b, 0) = -1, Interrupted system call, after 2014 ms (expected: 0 at once)

## TIOCGWINSZ on a console leaves ws_xpixel and ws_ypixel uninitialized

- Line 2494, medium, ran on Windows.
- Problem: Only `ws_row` and `ws_col` are set. The two sizes in pixels keep what was in the caller's memory. Programs that compute the size of a cell from them, e.g. to show images, get random values; ptys and Linux set them.
- Example: Fill a struct winsize with 0x55 and call ioctl (1, TIOCGWINSZ, &w): both are still 21845. Expected: 0, if unknown.
- Fix: Set `ws_xpixel` and `ws_ypixel` to 0.
- Run: `./run fhandler-console/winsize.c`
- Printed:

		BUG: TIOCGWINSZ = 0: 30 rows, 120 columns, ws_xpixel 21845, ws_ypixel 21845 (expected: not the old values, 21845)

## Emoji at the end of 2048 waiting input records is read as broken bytes

- Line 1720, medium, ran on Windows.
- Problem: `process_input_message()` looks for the low surrogate only among the records that it has peeked, at most 2048. If the high one is the last of them, it is dropped, and the low one is converted alone in the next round. This happens with a long pasted text.
- Example: 2047 'a' and an emoji are waiting, and read() is called with a buffer of more than 2048 bytes: 2047 'a', then ed b8 80. Expected: f0 9f 98 80 at the end.
- Fix: If the search reaches the end of a full block and something precedes the high surrogate, stop before it, so that the next round gets both halves.
- Run: `./run fhandler-console/pair.c`
- Printed:

		BUG: 2047 a and an emoji: 2047 a, then ed b8 80 (expected: 2047 a, then f0 9f 98 80)

## Keys typed directly after Ctrl+C in a console are lost

- Line 587, low, ran on Windows.
- Problem: After a signal key, `cons_master_thread()` jumps to `skip_writeback` and so drops all records it has read, also those after the key. `tcflush()` then removes the rest. Only the input before the key should be flushed, as ptys do.
- Example: "abc", Ctrl+C, "def" and Enter arrive together (pasted, or sent by a tool) or within about 40 ms: read() gives nothing. Expected: "def\n".
- Fix: Flush before the remaining records are written back, and write back those that follow the signal key.
- Run: `./run fhandler-console/ctrlc.c`
- Printed:

		BUG: 'abc', Ctrl+C, 'def', Enter: read () gives 0 bytes (expected, as in a pty: 4, 'def')

## A process that uses two consoles reads the input of one from the other

- Line 75, low, ran on Windows.
- Problem: `con_ra` and `input_ready` exist once per process, not per console. So input that poll() has taken from one console is returned by read() from another one. Moving them into the shared memory of each console fixes this together with the lost input of children.
- Example: A process in /dev/cons0 opens /dev/cons1 and polls it while "other" is typed there; then read (0, ...) gives "other\n". Expected: nothing to read in /dev/cons0.
- Fix: Keep both per console, in `con`.
- Run: `./run fhandler-console/twocons.c`
- Printed:

		BUG: 'other' was typed in /dev/cons1, and read () from /dev/cons0 gives 6 bytes: 'other' (expected: nothing)

## Legacy console: tput rmcup shows garbage instead of the old screen

- Line 3118, low, ran on Windows.
- Problem: CSI ? 47 h saves the screen in the cygheap of the process, but stores the pointer `save_buf` in memory that all processes share. CSI ? 47 l in another process reads from that foreign address, prints what is there, and frees it with `cfree()`. Line 3075 also sets `save_bufsize.X` where it means `Y`.
- Example: In a console in legacy mode: printf '\033[?47h', then printf '\033[2J\033[?47l' (two processes, as with tput smcup and rmcup): garbage on the screen. Expected: the old text. The program emulates the legacy mode by making SetConsoleMode() refuse ENABLE_VIRTUAL_TERMINAL_INPUT.
- Fix: Save the screen in something that all processes of the console can use, such as a second screen buffer or a named file mapping. At least store the process ID with the pointer, and ignore the pointer in other processes.
- Run: `CC_ARGS=-Wl,-e,legacy_entry ./run fhandler-console/legscreen.c`
- Printed:

		BUG: printf '\033[?47h', then '\033[2J\033[?47l': the screen shows 'ā ' (expected: 'hello')

## Legacy console: CSI T clears the window if lines are above it

- Line 3832, low, ran on Windows.
- Problem: `n = con.b.srWindow.Top + con.args[0] ?: 1` adds the top of the window to the number of lines to scroll, and because of the precedence, the default of 1 only applies if the sum is 0. So the window scrolls down by too many lines and loses its contents.
- Example: In a console in legacy mode whose window begins at line 11: printf '\033[1T' empties the window. Expected: it scrolls down by 1 line.
- Fix: Use `n = con.args[0] ?: 1`, and check that `scroll_buffer_screen()` takes `n` relative to the window.
- Run: `CC_ARGS=-Wl,-e,legacy_entry ./run fhandler-console/legscroll.c`
- Printed:

		BUG: window at line 11, CSI 1 T: the second row has '' (expected: 'line 12')

## Legacy console: cursor doesn't move to the last column if the column is too large by one

- Line 2914, low, ran on Windows.
- Problem: `cursor_set()` limits `x` only if it is greater than the width, not if it is equal. SetConsoleCursorPosition() then gets an invalid column and does nothing. A TAB near the right margin has the same effect.
- Example: In a console in legacy mode with 120 columns: printf '\033[1;121H' leaves the cursor in column 0, and a TAB in column 115 leaves it there. Expected: column 119 for both.
- Fix: Use `x >= con.dwWinSize.X`.
- Run: `CC_ARGS=-Wl,-e,legacy_entry ./run fhandler-console/legcursor.c`
- Printed:

		BUG: CUP to the width + 1: column 0 of 0..119 (expected: 119)

## Legacy console: a window title longer than about 250 characters appears on the screen

- Line 4512, low, ran on Windows.
- Problem: In the title state, each character also goes into `wpbuf`, which has 256 bytes. When it is full, `put()` sends it to the console, also in legacy mode, which prints the sequence as text.
- Example: In a console in legacy mode: ESC ] 0 ; with 300 characters and BEL prints the first 256 bytes on the screen. Expected: it only sets the title.
- Fix: Don't send a full `wpbuf` in legacy mode; just empty it.
- Run: `CC_ARGS=-Wl,-e,legacy_entry ./run fhandler-console/legtitle.c`
- Printed:

		BUG: after setting a title of 300 characters, the screen shows '←]0;tttttttttttttt' (expected: '')

## Home, End, F1 etc. give Linux console sequences though TERM is xterm-256color

- Line 4636, low, ran on Windows.
- Problem: Keys that are pressed while a Windows program has turned off ENABLE_VIRTUAL_TERMINAL_INPUT are translated with `keytable`, which has the sequences of the old TERM=cygwin. A Cygwin program that reads them later doesn't know them with TERM=xterm-256color.
- Example: Clear the flag 0x200 of the console's input mode, press Home and F1, set it again, then read(): ESC [ 1 ~ and ESC [ [ A. Expected: ESC [ H and ESC O P.
- Fix: Take upstream's commit 546f66374458, which adds tables for the xterm mode.
- Run: `./run fhandler-console/keytable.c`
- Printed:

		BUG: TERM=xterm-256color, F1 gives ESC[[A (expected: ESCOP)

## What else was checked

I read all of console.cc, compared it with upstream, and tested input, output, signals, opening other consoles and an emulated legacy mode with the unchanged DLL; several of the output bugs also showed in a pseudo console. These suspicions were wrong: leaks of handles or views, stealing of input by background reads, EINTR after Ctrl+Z and fg, signals after the owner's exec(), and other differences of the output parser from the native one (about 40,000 random streams). I couldn't settle two things: a possible deadlock between close() by the owner and a reader that echoes, which didn't occur even with an added delay, and whether ignoring `wRepeatCount` > 1 differs from native programs. The legacy bugs were only shown with SetConsoleMode() patched in the test program, not in a real legacy console.
