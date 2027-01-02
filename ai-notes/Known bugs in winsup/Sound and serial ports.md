# Sound and serial ports

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/fhandler/dsp.cc

[Programs and details](../../prime/bugs/fhandler-dsp/bugs.md)

- 668 (high): write() on /dev/dsp plays AFMT_S8, AFMT_S16_BE and `AFMT_U16_*` without converting the samples. Fix: In `_write()`, if parsewav() didn't find a WAV header, call `audio_out_->setconvert` (`audioformat_`), or pass `audioformat_` to parsewav() as the default. [outformat.c]
- 680 (high): WAV data with an unknown size, e.g. from ffmpeg through a pipe, is played as noise. Fix: Don't use the RIFF size at all: the end of the buffer already limits the loop over the chunks. [wavsize.c]
- 371 (high): Playing a WAV file with 24 bits per sample gives noise, and then hangs forever. Fix: Round the size of the blocks to a multiple of the frame size (channels * bits / 8) of the format that is really played. In sendcurrent(), only send whole frames. [wav24.sh]
- 721 (medium): A WAV file with a damaged chunk length makes write() loop forever, even after SIGKILL. Fix: Use an unsigned length, and stop looking if the chunk is longer than the rest of the buffer. [wavchunk.c]
- 1519 (medium): SNDCTL_DSP_SETFRAGMENT with large fragments makes write() overwrite other malloc() blocks. Fix: In SNDCTL_DSP_SETFRAGMENT, read the count as (`*p` >> 16) & 0xffff, and limit the shift, e.g. to between 4 and 16, so that count * size always fits into an int. [fragment.c]
- 1188 (medium): After read(), write() and fork(), read() in the child records beyond its buffer. Fix: Keep the block size that the buffer was allocated with in the class Audio, and use it in start(), init() and buf_info(). `fragsize_` should only hold what SETFRAGMENT asked for. [forkread.c]
- 1201 (medium): Two open() of /dev/dsp in a process share format, O_NONBLOCK and access mode. Fix: Give each open() an archetype of its own, as build_fh_pc() in dtable.cc already does for /dev/ptmx, so that only dup() and fork() share one. [twice.c]
- 1192 (medium): After a WAV header, the buffers only hold some 10 ms of sound, so it has gaps. Fix: Compute `fragsize_` after parsewav(), from `freq_`, `bits_` and `channels_` of the Audio_out object. [wavbuffer.c]
- 1364 (medium): SNDCTL_DSP_SETFMT pretends to accept formats that it doesn't support. Fix: If nBits is 0, set `*intbuf` = `audioformat_` before returning 0 (or treat the request as AFMT_U8, like Linux). The error paths should also return `audioformat_` instead of `audiobits_`. [setfmt.c]
- 1245 (medium): With small fragments, read() on /dev/dsp loses a part of the sound. Fix: Compute the size in `_read()` as in `_write()`, best in one function that GETBLKSIZE, GETOSPACE and GETISPACE use, too. [smallfrag.c]
- 1442 (medium): SNDCTL_DSP_CHANNELS, SPEED and SETFMT return -1 without setting errno. Fix: Return 0 after storing the current value in the argument, as OSS and Linux do, or call set_errno (EINVAL) before each return -1. [ioctlerr.c]
- 887 (low): read() with an odd size converts the wrong bytes of 16-bit samples. Fix: Convert each block as a whole, once, in waitfordata(), instead of converting the pieces that read() copies. [oddread.c]
- 721 (low): A WAV file with a chunk of odd length before "fmt " is played as noise. Fix: Add (blklen & 1) when going to the next chunk. [wavodd.c]
- 1401 (low): SNDCTL_DSP_SPEED accepts 1 to 7 Hz, and write() then loops forever, even after SIGKILL. Fix: Limit the rate to 1000 to 192000 Hz as Linux does, and return the limited rate in the argument. [speed1.c]
- 1546 (low): SNDCTL_DSP_SYNC goes on after a signal handler without SA_RESTART. Fix: In the loop of SNDCTL_DSP_SYNC, return -1 with EINTR if unlocked_wait() returns WAIT_SIGNALED. The loop in Audio_out::stop() should stay as it is. [syncsig.c]
- 1174 (low): write() of 2 GB or more fails with EFAULT, or claims to have written everything. Fix: Limit len to e.g. 0x7ffff000 at the start of `_write()` and `_read()`, as Linux does for all files. [huge.c]
- 673 (low): The first write() reads 12 bytes of the buffer even if it is shorter. Fix: Return false at the start of parsewav() if nBytes < 12, and return 0 from `_write()` if len is 0. [shortwrite.c]
- 534 (low): GETOSPACE and GETISPACE in a forked child ignore SNDCTL_DSP_SETFRAGMENT. Fix: In `_ioctl()`, only call buf_info() if the device is open (`audio_out_->dev_` or `audio_in_->dev_)`, so that the code for an unused device handles the child. [forkspace.c]

## winsup/cygwin/fhandler/mixer.cc

[Programs and details](../../prime/bugs/fhandler-mixer/bugs.md)

- 136 (medium): Repeated volume ioctls on /dev/mixer sometimes crash the program inside waveOutGetDevCaps(). Fix: Call CoIncrementMTAUsage() (combase.dll) once per process, also in a forked child, before the first of these calls. Or ask for the device's capabilities only once per process instead of in every ioctl, which I have not tested. [fade.c]
- 37 (medium): open("/dev/mixer") succeeds on a machine without a sound device. Fix: Initialize ret with 0 instead of -1, as fhandler_dev_dsp::open() does. With that, the program prints ok. [nodevice.c]
- 127 (medium): Setting the volume through /dev/mixer only changes the volume of the calling program. Fix: Use IAudioEndpointVolume (COM) of the default device for SOUND_MIXER_VOLUME; winmm's mixerGetControlDetails() also only shows the program's own volume. If the present behaviour is wanted, because players then don't change the volume of everything, document it. [otherprogram.c]
- 124 (low): `SOUND_MIXER_WRITE_*` doesn't return the value that was really set. Fix: After a successful write of the volume, go on with the code that reads it, and after a write of the recording source, store 1 << rec_source in `*(int` `*)` buf. With that, the program prints ok. [writeback.c]
- 98 (low): ioctl() on /dev/mixer with an invalid pointer crashes instead of failing with EFAULT. Fix: Put the switch into `__try` { ... } `__except` (EFAULT) { ret = -1; } `__endtry`, and replace "goto out" with `__leave`. With that, the program prints ok. [badpointer.c]
- 68 (low): Bits above the lower 16 of a volume make the right channel loud. Fix: vol_r = (((unsigned int) vol_oss) >> 8) & 0xff; with that, the program prints ok. [highbits.c]

## winsup/cygwin/fhandler/serial.cc

[Programs and details](../../prime/bugs/fhandler-serial/bugs.md)

- 101 (high): Leaving read() or write() with siglongjmp() lets Windows overwrite the program's stack later. Fix: Wait with cw_cancel | cw_sig_eintr, cancel the I/O and wait for GetOverlappedResult(), and only then call `_my_tls.call_signal_handler()`. Tried in a changed DLL, and it works for both functions. [longjmp.c]
- 147 (high): read() doesn't return when a signal arrives, or returns 0 and loses input. Fix: After a signal, treat ERROR_OPERATION_ABORTED as 0 bytes, and return tot or EINTR; after another abort, read again. To lose no data, always set port timeouts that end ReadFile() at the first byte (MAXDWORD, MAXDWORD, MAXDWORD - 1), and do VTIME with the timeout of cygwait(). (Tried.) [eintr.c]
- 28 (high): On a newly opened port, read() waits for a full buffer, or returns 0 at once. Fix: Start with `vmin_` = 1, and let open() set the same timeouts as tcsetattr() does for VMIN 1 and VTIME 0. (Tried.) [fresh.c]
- 225 (high): A nonblocking write() waits until everything is sent, possibly forever. Fix: In nonblocking mode, copy up to 4096 bytes into a buffer of the fhandler, leave that overlapped write running, and return their number; later calls return EAGAIN while it isn't finished. select_write() then has to wait for its event, and tcdrain() and close() for its end. [nbwrite.c]
- 879 (high): With ICANON, read() returns 0 at once instead of waiting for input. Fix: Use `vmin_` = 1 and `vtime_` = 0 for ICANON, so that read() waits for at least one byte. (Tried.) [icanon.c]
- 83 (medium): With VMIN and VTIME both set, read() doesn't return after VMIN bytes. Fix: Let ReadFile() return at the first byte, loop until minchars bytes are there, and use VTIME as the timeout of cygwait() after the first byte. Or, as a smaller change, set bytes_to_read = minchars if VTIME is set and the queue has fewer bytes. [vtime.c]
- 212 (medium): write() fails with EINTR although part of the data was sent. Fix: Before cancelling, read cbOutQue with ClearCommError(), then return len - cbOutQue if that is above 0, else EINTR. The driver itself reports 0 bytes for a cancelled write. Tried in a changed DLL, and the count was right. [partial.c]
- 812 (medium): A receive error, such as a full input buffer, makes a waiting write() fail with EACCES. Fix: Set fAbortOnError to FALSE here and in open() (line 301), and ignore io_err in raw_read(). (Tried.) [abort.c]
- 408 (medium): ioctl(TIOCMSET) silently turns off CRTSCTS flow control. Fix: Don't change fRtsControl if it is RTS_CONTROL_HANDSHAKE. (Tried.) [crtscts.c]
- 244 (medium): Cygwin programs fail if a Windows program gives them a COM port as stdin or stdout. Fix: Let init() set the port timeouts and the event mask on the given handle, then call fhandler_base::init (f, a, bin). Tried in a changed DLL, and both commands work. Also reported for dtable.cc:412. [redir.sh]
- 798 (medium): tcsetattr() turns DTR and RTS on again after the program has turned them off. Fix: Keep fDtrControl and fRtsControl of the old DCB unless CRTSCTS or CRTSXOFF changes, and only call SETDTR if the previous speed was B0. Turn both lines on in open() instead. [lines.c]
- 884 (medium): VMIN and VTIME aren't shared with duplicates of the descriptor and child processes. Fix: Encode both values in the port's COMMTIMEOUTS, which the driver shares, e.g. in ReadTotalTimeoutConstant, and get them with GetCommTimeouts() in tcgetattr() and raw_read(). [dup.c]
- 826 (medium): Output is changed in raw mode: ONLCR works although OPOST is off. Fix: Only convert if both OPOST and ONLCR are set, and report both in tcgetattr() (line 1119). (Tried.) [onlcr.c]
- 825 (medium): With IGNCR, read() hangs after a carriage return, and doesn't remove lone ones. Fix: Keep the port in binary mode for reading, remember IGNCR in the fhandler, and remove every \r in raw_read(), which reads again if nothing is left. In base.cc, compare (ssize_t) c1len with 0. [igncr.c]
- 1024 (medium): tcgetattr() fails with EINVAL if the port has a speed without a B constant. Fix: Return the number itself (state.BaudRate) as c_ispeed and c_ospeed instead of failing, and let tcsetattr() accept the current number unchanged. [baud.c]
- 1100 (low): Turning CRTSCTS off leaves half of the hardware flow control on. Fix: Report CRTSXOFF only if fOutxCtsFlow is off ("else if" in line 1100). (Tried.) [crtsxoff.c]
- 379 (low): tcflow(), tcdrain(), tcgetattr() and others fail without setting errno. Fix: Call `__seterrno()` before each of these "return -1", and set EINVAL for invalid actions in tcflow() and tcsetattr(). Let tcdrain() return 0 if the descriptor is O_RDONLY. [errno.c]
- 712 (low): tcsetattr() refuses CS5 with CSTOPB. Fix: Use ONE5STOPBITS if ByteSize is 5, and report CSTOPB for it in tcgetattr() (line 1056). Setting it was tried in a changed DLL, and it works. [cs5.c]
- 132 (low): A thread cancelled in read() or write() leaks an event handle. Fix: Close the event before static_cancel_self() in both functions. Tried in a changed DLL for read(), and it works. [cancel.c]
