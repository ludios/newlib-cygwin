# Terminals

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/fhandler/console.cc

[Programs and details](../../prime/bugs/fhandler-console/bugs.md)

- 74 (medium): Console input taken by poll() or read() is lost for children, or read twice. Fix: Keep the read-ahead buffer and `input_ready` in the shared memory of the console (`con`), protected by `input_mutex`. [inherit.c]
- 4096 (medium): write() of 64 KiB or more to a console drops one character per 64 KiB. Fix: Stop at CONVERT_LIMIT - 1 bytes, in the loop's condition and in the check after `write_console()` (line 4148). [lost64k.c]
- 4101 (medium): Emoji are garbled in a console if split between two writes, or when echoed. Fix: When `f_mbtowc()` returns a high surrogate (`ps.__count == 4`), convert the next byte, too: if there is none, store all bytes in `trunc_buf`, and if it is invalid, treat the sequence as invalid. Do that in the `trunc_buf` branch as well. [emoji.c]
- 2159 (medium): Opening a console whose first process has ended redirects output and breaks its programs. Fix: Only take the ownership if the process is attached to that console (`GetConsoleWindow ()` equals the window of this unit). Otherwise make another living process of that console the owner, or fail. [owner.c]
- 4013 (medium): Invalid byte written to /dev/cons4 by an elevated process detaches it from its console. Fix: Pass `con.owner` instead of `unit`. [fontpid.c]
- 1574 (medium): Console read() with VMIN > 1 loses bytes already read when a signal arrives. Fix: At `sig_exit`, return `copied_chars` if it isn't 0. [partial.c]
- 1428 (medium): Console read() treats VMIN 0 and VTIME wrongly and fails with EAGAIN. Fix: Use VTIME as the timeout if VMIN is 0, and return 0 when it expires. If VMIN > 0, wait without a limit for the first byte, and use VTIME only between bytes. Also in fhandler/pty.cc. [vtime.c]
- 2641 (medium): tcsetattr(TCSAFLUSH) doesn't discard what was typed, in consoles and ptys. Fix: Call `tcflush (TCIFLUSH)` if the action is TCSAFLUSH, in both files. Also in fhandler/pty.cc. [flush.c]
- 2542 (medium): FIONREAD on a console returns 0 although read() has data. Fix: Add what is left in `con_ra` (`ralen - raixget`) and in `con.cons_rapoi` to the result. [fionread.c]
- 4377 (medium): OSC 4, 10 to 19, etc. don't set colors after any CSI ? sequence. Fix: Set `con.saw_question_mark = false` in the branch for `]`. [palette.c]
- 4326 (medium): ESC 8 in a console restores neither the colors nor the row after scrolling. Fix: Send ESC 7 and ESC 8 to the console as well, and save the row relative to the top of the window. [decrc.c]
- 1434 (medium): read(fd, buf, 0) on a console waits for input instead of returning 0. Fix: Return at the start of `read()` if `buflen` is 0. [read0.c]
- 2494 (medium): TIOCGWINSZ on a console leaves ws_xpixel and ws_ypixel uninitialized. Fix: Set `ws_xpixel` and `ws_ypixel` to 0. [winsize.c]
- 1720 (medium): Emoji at the end of 2048 waiting input records is read as broken bytes. Fix: If the search reaches the end of a full block and something precedes the high surrogate, stop before it, so that the next round gets both halves. [pair.c]
- 587 (low): Keys typed directly after Ctrl+C in a console are lost. Fix: Flush before the remaining records are written back, and write back those that follow the signal key. [ctrlc.c]
- 75 (low): A process that uses two consoles reads the input of one from the other. Fix: Keep both per console, in `con`. [twocons.c]
- 3118 (low): Legacy console: tput rmcup shows garbage instead of the old screen. Fix: Save the screen in something that all processes of the console can use, such as a second screen buffer or a named file mapping. At least store the process ID with the pointer, and ignore the pointer in other processes. [legscreen.c]
- 3832 (low): Legacy console: CSI T clears the window if lines are above it. Fix: Use `n = con.args[0] ?: 1`, and check that `scroll_buffer_screen()` takes `n` relative to the window. [legscroll.c]
- 2914 (low): Legacy console: cursor doesn't move to the last column if the column is too large by one. Fix: Use `x >= con.dwWinSize.X`. [legcursor.c]
- 4512 (low): Legacy console: a window title longer than about 250 characters appears on the screen. Fix: Don't send a full `wpbuf` in legacy mode; just empty it. [legtitle.c]

## winsup/cygwin/fhandler/pty.cc

[Programs and details](../../prime/bugs/fhandler-pty/bugs.md)

- 777 (high): write() of over 128 KB of lines to a master with echo hangs forever. Fix: Before line_edit(), limit the number of bytes to what fits into the echo pipe (space_in_pipe (echo_w)), and return a short count or EAGAIN, or drop the echo that doesn't fit, as Linux does. [echo-full.c]
- 859 (high): Lines written to a master are lost when 128 KB of input are waiting. Fix: In accept_input(), stop at the first line that wasn't written completely and put back exactly the rest. In master::write(), don't take more than fits in canonical mode either, and send the rest when the slave has read, as is done for raw mode. [lost-lines.c]
- 5149 (high): tcdrain() on a terminal hangs until all typed input has been read. Fix: Return 0 at once for ptys, as Linux does: what has been written is in the pipe already. [tcdrain.c]
- 840 (high): Ctrl+D typed after a line that isn't read yet is lost; read() hangs. Fix: Queue the EOF in order with the data, e.g. as a message of 0 bytes in the pipe, which transfers messages anyway, and let read() return 0 when it takes that message. [eof.c]
- 4692 (medium): After dup() and close() of a master, its threads use the deleted fhandler. Fix: Give the threads a pointer to the archetype, which lives as long as any descriptor is open, and keep the half-typed line (readahead) there, too. [dup-other.c]
- 5170 (medium): exec() of a Windows program after setsid() fails with EFAULT. Fix: Check cygheap->ctty for NULL before using it in replace_nat_handles(). [setsid.c]
- 2619 (medium): Slave can't be opened after the process that opened the master exits or execs. Fix: When the owner closes the master or execs, and other handles of it remain, let another process that has it open (at the latest when it reads or writes, or in fixup_after_exec()) become master_pid and start the two threads. [opener.c]
- 4888 (medium): Type-ahead before or during a Windows program ends in "TP_NUM_C_BUFS too small". Fix: Call tp.c_get() for mbbuf once, before the loops. [transfer.c]
- 646 (medium): Output of Windows programs with many non-ASCII characters gets lost without pseudo console. Fix: Let pty_master_fwd_thread() read at most NT_MAX_PATH / 3 bytes at a time if it has to convert, or use a larger target buffer (w_get() has 64 KB, and a third of that is enough). [codepage.c]
- 859 (medium): Nonblocking write() to a master hangs if a Windows program doesn't read. Fix: Check space_in_pipe (to_slave_nat) before writing, and return a short count or EAGAIN with O_NONBLOCK. Without it, wait for space without holding input_mutex. [nat-full.c]
- 1844 (medium): read() with VMIN=0 fails with EAGAIN instead of returning 0. Fix: In the WAIT_TIMEOUT case, only set EAGAIN if is_nonblocking(). Otherwise return what has been read, i.e. 0. [vmin.c]
- 1801 (medium): read() with VMIN>0 and VTIME>0 fails before the first byte comes. Fix: Start with time_to_wait = INFINITE if vmin > 0, and set it to 100 * vtime after the first bytes have been read. [vtime.c]
- 1910 (medium): After one Ctrl+D, a nonblocking read() returns 0 forever. Fix: Call ResetEvent (input_available_event) before this early return, while input_mutex is still held. [eof-nonblock.c]
- 2068 (medium): tcsetattr (TCSAFLUSH) doesn't discard unread input. Fix: Call tcflush (TCIFLUSH) in fhandler_pty_slave::tcsetattr() if the action is TCSAFLUSH. [tcsaflush.c]
- 1918 (medium): read() in canonical mode returns at most 256 bytes of a longer line. Fix: In canonical mode, go on with the loop while the caller has room, the last byte read doesn't end the line, and the rest of the message is still in the pipe. [long-line.c]
- 1752 (medium): After SIGCONT, a background read() steals the input instead of stopping again. Fix: After bg_signalled, call the signal handler and then bg_check() again in a loop, as tcsetattr() in winsup/cygwin/termios.cc does, and return EINTR if the handler doesn't restart. [background.c]
- 1751 (medium): A background process that ignores SIGTTIN steals the input instead of getting EIO. Fix: In fhandler_termios::bg_check() (fhandler/termios.cc), return bg_error with EIO if sig is SIGTTIN and it is ignored or blocked. [sigttin.c]
- 3132 (medium): No hangup if a Windows program has inherited a close-on-exec master. Fix: Make the master's handles non-inheritable before starting a Windows program (at least those of close-on-exec descriptors). Windows programs can't use them anyway. [cloexec.c]
- 533 (medium): CreateProcess() without inheritance or with a new console gives the child wrong handles. Fix: If the caller didn't set STARTF_USESTDHANDLES, only set the handles if inh is TRUE and the flags have neither CREATE_NEW_CONSOLE nor DETACHED_PROCESS nor CREATE_NO_WINDOW. Otherwise pass the STARTUPINFO on unchanged. [createprocess.c]
- 4122 (medium): Two threads that run Windows programs at once kill each other's pseudo console. Fix: Don't detach and attach if the process itself owns the pseudo console, and count its users in the process, so that only the last one closes it. hpcon must also be initialized with NULL before the goto skip_create. [two-threads.c]
- 2143 (medium): ioctl (fd, TIOCSPGRP, &pgid) takes the pointer itself as the process group. Fix: Use tcsetpgrp (`*(const` pid_t `*)` arg) in both functions. [tiocspgrp.c]
- 1770 (medium): tcflush() hangs after tcflow (TCIOFF). Fix: Only wait for input_stopped if ptr isn't NULL, i.e. not in tcflush(). The same goes for the EAGAIN with O_NONBLOCK in line 1762. [tcioff.c]
- 2316 (medium): chmod() and chown() of a terminal fail with ENOENT until somebody opens it. Fix: Treat a missing "inuse" event as all right, and skip it in fch_set_sd(). open() should then create it with the permissions of input_available_event instead of always 0620. [chmod.c]
- 2114 (medium): With stty tostop, TIOCGWINSZ and FIONREAD stop a background process. Fix: Remove this block, and use bg_check (-SIGTTOU) only for the ioctls that change the terminal, such as TCXONC, TCFLSH and TIOCSPGRP. [tostop.c]
- 3068 (low): Duplicated master descriptors don't share the half-typed line and the packet mode. Fix: Keep the readahead buffer and pktmode of a master in its archetype, or in the shared tty for pktmode. [dup.c]
- 5113 (low): A terminal process with its own console ends up in its parent's console. Fix: Take over upstream's commit c49a076dbcae, which goes back to a process in the own console. It has a side effect, see [Known bugs in winsup](../Known%20bugs%20in%20winsup.md). (Fixed upstream.) [console.c]
- 2148 (low): FIONREAD counts only the first line or key, and no echo. Fix: For FIONREAD, use the total number of bytes from PeekNamedPipe() (navail), and for the master add that of echo_r. [fionread.c]
- 941 (low): read() on a master can say EIO although the last output is still there. Fix: If hit_eof() is true, call bytes_available() for both pipes once more, and only return EIO if they are still empty. [eio.c]
- 1905 (low): read() on a slave after the hangup fails with EIO instead of returning 0. Fix: Return totalread, i.e. 0, if bytes_available() fails because the pipe is broken (ERROR_BROKEN_PIPE). [hangup.c]
- 5056 (low): tcsetpgrp() leaks a handle when it takes the terminal from a Windows program. Fix: Call CloseHandle (from) after transfer_input() in the branch that got it from get_handle_from_process(). [leak.c]
- 4137 (low): Windows programs in a terminal of size 0x0 print "CreatePseudoConsole() failed". Fix: Use 80 columns and 25 rows for a pseudo console if the terminal's are 0, here and in resize_pseudo_console(). [winsize.c]
- 3086 (low): tcgetsid() of a master fails with ENOTTY. Fix: Add fhandler_pty_master::tcgetsid(), which returns get_ttyp ()->getsid (), or ENOTTY if that is 0. [tcgetsid.c]
- 4193 (low): Windows programs don't start if Cygwin's directory has a very long name. Fix: Use tmp_pathbuf::w_get() for cmd, which has room for 32768 characters. [long-root.sh]
