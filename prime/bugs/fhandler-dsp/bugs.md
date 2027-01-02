# Bugs found in winsup/cygwin/fhandler/dsp.cc

[README.md](../README.md) explains this.

## write() on /dev/dsp plays AFMT_S8, AFMT_S16_BE and `AFMT_U16_*` without converting the samples

- Line 668, high, ran on Windows.
- Problem: SNDCTL_DSP_SETFMT accepts AFMT_S8, AFMT_U16_LE, AFMT_U16_BE and AFMT_S16_BE, for which the samples must be converted to U8 or S16_LE. When playing, parsewav() always chooses "no conversion", and nothing sets the converter to `audioformat_` afterwards `(_read()` does that for recording). So the sound is loud noise, without any error.
- Example: SETFMT with AFMT_S16_BE returns 0 and keeps AFMT_S16_BE. Then write() of the bytes 12 34 passes 12 34 to waveOutWrite() as S16_LE; it must pass 34 12. For AFMT_S8, silence (0) gets played as the lowest level of U8 instead of 0x80.
- Fix: In `_write()`, if parsewav() didn't find a WAV header, call `audio_out_->setconvert` (`audioformat_`), or pass `audioformat_` to parsewav() as the default.
- Run: `CC_ARGS=-lwinmm ./run fhandler-dsp/outformat.c`
- Printed:

		BUG AFMT_S16_BE: SETFMT=0 (0x20), wrote 12 34, waveOutWrite() got 12 34 in 16 bits, expected 34 12

## WAV data with an unknown size, e.g. from ffmpeg through a pipe, is played as noise

- Line 680, high, ran on Windows.
- Problem: parsewav() reads the size in the RIFF header as a signed int and only looks at the chunks if it is positive. Programs that write a WAV file into a pipe put 0xffffffff there, because they don't know the size, and files of more than 2 GB also have a "negative" size. Then the header is ignored, and everything is played in the default format, 8000 Hz, 8 bits, mono.
- Example: ffmpeg -i FILE -f wav - > /dev/dsp (ffmpeg writes ff ff ff ff after RIFF) plays noise in 8000 Hz and 8 bits. Expected: 44100 Hz and 16 bits, as with the same header and a real size.
- Fix: Don't use the RIFF size at all: the end of the buffer already limits the loop over the chunks.
- Run: `CC_ARGS=-lwinmm ./run fhandler-dsp/wavsize.c`
- Printed:

		BUG: ffmpeg into a pipe (RIFF size 0xffffffff): write() returned 2000, plays 2000 bytes in 8000 Hz, 8 bits; expected 1922 bytes in 44100 Hz, 16 bits

## Playing a WAV file with 24 bits per sample gives noise, and then hangs forever

- Line 371, high, ran on Windows.
- Problem: Blocks have a multiple of 64 bytes, but a sample frame of 24-bit sound has 6 bytes (stereo) or 3 (mono), so each block ends in the middle of a frame. Windows drops or misplaces such partial frames, and never returns the last block, so close() waits forever. The same happens with 16-bit stereo if a program writes 1025 bytes and calls SNDCTL_DSP_POST several times.
- Example: cat x24.wav > /dev/dsp, with 0.5 s of 48000 Hz, 24 bits, stereo, PCM format tag 1 (as Python's wave module writes it): still running after 5 s, until SIGTERM. Expected: it ends after about 0.5 s, like the 16-bit file. In a loopback recording of a constant level of 0.25 (bits24.c), only 15732 of about 47000 samples had that level.
- Fix: Round the size of the blocks to a multiple of the frame size (channels * bits / 8) of the format that is really played. In sendcurrent(), only send whole frames.
- Run: `T=60 ./run fhandler-dsp/wav24.sh`
- Printed:

		BUG: cat x24.wav > /dev/dsp (0.5 s of sound) is still running after 5 s

## A WAV file with a damaged chunk length makes write() loop forever, even after SIGKILL

- Line 721, medium, ran on Windows.
- Problem: parsewav() reads the length of a chunk as a signed int and adds it to its position without a check. With the length 0xfffffff8 (-8), the position never changes, so the loop never ends, with 100% CPU and the lock held, and no signal ends the process. Other lengths above 0x7fffffff make it read memory before the buffer.
- Example: write() of "RIFF\0\1\0\0WAVELIST\xf8\xff\xff\xff" and more bytes, e.g. by cat broken.wav > /dev/dsp: never returns, and SIGTERM and SIGKILL have no effect. Expected: returns and plays something.
- Fix: Use an unsigned length, and stop looking if the chunk is longer than the rest of the buffer.
- Run: `T=40 ./run fhandler-dsp/wavchunk.c`
- Printed:

		BUG: write() of 1000 bytes didn't end within 5 s, and used 5515 ms of CPU time; BUG: SIGKILL didn't end it within 5 s

## SNDCTL_DSP_SETFRAGMENT with large fragments makes write() overwrite other malloc() blocks

- Line 1519, medium, ran on Windows.
- Problem: The size of a fragment, 1 << (`*p` & 0xffff), isn't limited, and the product of count and size is computed as an int. 256 fragments of 16 MB overflow to 0, so the buffer has 0 bytes, and write() copies the sound over the program's other memory. The count is also read as a signed number, so 0xffff fragments ("as many as possible") become 2, and sizes of 1 << 32 and more are undefined.
- Example: SETFRAGMENT with 0x7fff0018 or 0x0004001e, then write() of 20000 bytes: returns 20000, has changed 11976 bytes of other blocks, and the process crashes later. Expected: EINVAL or smaller fragments; Linux refuses a shift of 25 and more.
- Fix: In SNDCTL_DSP_SETFRAGMENT, read the count as (`*p` >> 16) & 0xffff, and limit the shift, e.g. to between 4 and 16, so that count * size always fits into an int.
- Run: `T=60 ./run fhandler-dsp/fragment.c`
- Printed:

		BUG: SETFRAGMENT 0x7fff0018 returned 0, write() returned 20000 (errno 0) and changed 11976 bytes of other malloc() blocks, expected 0; fragments: 256 * 16777216

## After read(), write() and fork(), read() in the child records beyond its buffer

- Line 1188, medium, ran on Windows.
- Problem: Recording and playing share the member `fragsize_`, and `_write()` enlarges it while the recorder already has a buffer of the old size. A forked child opens the device again, keeps the old buffer, but uses the new size for its blocks, so Windows writes behind the buffer. Until then, GETISPACE also tells too many bytes in the parent.
- Example: open(O_RDWR), SETFRAGMENT 2 << 16 | 5, read() of 1 byte, write() of 1 byte, fork(), read() in the child: changes 448 bytes of other malloc() blocks, and the child crashes with SIGSEGV. Without the write(), nothing is overwritten.
- Fix: Keep the block size that the buffer was allocated with in the class Audio, and use it in start(), init() and buf_info(). `fragsize_` should only hold what SETFRAGMENT asked for.
- Run: `./run fhandler-dsp/forkread.c`
- Printed:

		BUG: read() in the child returned 2000 and changed 448 bytes of other malloc() blocks, expected 0; fragments: 2 * 320

## Two open() of /dev/dsp in a process share format, O_NONBLOCK and access mode

- Line 1201, medium, ran on Windows.
- Problem: All open() of /dev/dsp in a process use one common object (the archetype) for the settings and the flags, as if the second descriptor was a dup() of the first. So setting the format for recording also changes the one for playing, and F_GETFL returns the flags of the first open(). O_NONBLOCK of one descriptor works on the other, too, and close() of one doesn't play the last block while the other is open.
- Example: in = open(O_RDONLY | O_NONBLOCK), out = open(O_WRONLY): fdopen (out, "w") fails with EBADF. With out set to 44100 Hz and then in to 8000 Hz, out plays in 8000 Hz, and a blocking write() of 200000 bytes returns 12288. On Linux, both have their own settings and flags.
- Fix: Give each open() an archetype of its own, as build_fh_pc() in dtable.cc already does for /dev/ptmx, so that only dup() and fork() share one.
- Run: `CC_ARGS=-lwinmm ./run fhandler-dsp/twice.c`
- Printed:

		BUG: the output was set to 44100 Hz, 16 bits, but plays in 8000 Hz, 8 bits

## After a WAV header, the buffers only hold some 10 ms of sound, so it has gaps

- Line 1192, medium, ran on Windows.
- Problem: `_write()` computes the size of the blocks before parsewav() has read the format from the WAV header. So the blocks fit 8000 Hz, 8 bits, mono (1024 bytes), although e.g. 44100 Hz, 16 bits, stereo is played. All 12 blocks together last 69 ms instead of 1.5 s, which is less than the 80 ms that the code calls the minimum for Windows.
- Example: Write a WAV file in pieces of 250 ms, with 200 ms of other work after each: 2000 ms of sound take 3346 ms, because it stops again and again. With the same format set by ioctl(), they take 2131 ms. GETOSPACE tells 12 * 1024 bytes instead of 12 * 22080.
- Fix: Compute `fragsize_` after parsewav(), from `freq_`, `bits_` and `channels_` of the Audio_out object.
- Run: `T=40 ./run fhandler-dsp/wavbuffer.c`
- Printed:

		BUG: format set by WAV header: buffers hold 12 * 1024 bytes = 69 ms, expected at least 1500 ms; 2000 ms of sound took 3346 ms

## SNDCTL_DSP_SETFMT pretends to accept formats that it doesn't support

- Line 1364, medium, ran on Windows.
- Problem: For an unknown format, SETFMT changes nothing, returns 0, and leaves the requested format in the argument. Programs compare the argument afterwards to learn whether the format was accepted, as OSS demands. So they believe that it was, and send data that is played as noise in the old format.
- Example: SETFMT with AFMT_MU_LAW, AFMT_A_LAW, AFMT_AC3 or AFMT_S32_LE returns 0 and keeps the argument, but the format is still AFMT_U8. Linux sets AFMT_U8 for a format that it can't play, and returns that in the argument.
- Fix: If nBits is 0, set `*intbuf` = `audioformat_` before returning 0 (or treat the request as AFMT_U8, like Linux). The error paths should also return `audioformat_` instead of `audiobits_`.
- Run: `./run fhandler-dsp/setfmt.c`
- Printed:

		BUG: SETFMT AFMT_MU_LAW (0x1) returned 0 and told that the format is 0x1 now, but it is 0x8; expected to be told 0x8

## With small fragments, read() on /dev/dsp loses a part of the sound

- Line 1245, medium, ran on Windows.
- Problem: `_write()` enlarges the fragments if all of them together last less than 80 ms, because Windows needs that, but `_read()` doesn't. So Windows often has no free buffer while recording, and sound gets lost. SNDCTL_DSP_GETBLKSIZE, and GETISPACE before the first read(), tell the enlarged size, which read() then doesn't use.
- Example: SETFRAGMENT 2 << 16 | 8, 44100 Hz, 16 bits, stereo, then read() of 176400 bytes, which are 1000 ms: takes 3775 ms, so about 3/4 of the sound is missing. GETBLKSIZE told 7104 bytes, but read() uses 256. With 2 << 16 | 1, it takes minutes.
- Fix: Compute the size in `_read()` as in `_write()`, best in one function that GETBLKSIZE, GETOSPACE and GETISPACE use, too.
- Run: `T=60 ./run fhandler-dsp/smallfrag.c`
- Printed:

		BUG: SETFRAGMENT 0x00020008: recording 1000 ms of sound took 3775 ms; GETBLKSIZE told 7104 bytes, but read() uses 2 * 256

## SNDCTL_DSP_CHANNELS, SPEED and SETFMT return -1 without setting errno

- Line 1442, medium, ran on Windows.
- Problem: If Windows refuses the format, these requests return -1, but none of the error paths sets errno. So the program sees an old error or none ("No error"). On Linux, the request wouldn't fail at all: it sets the nearest supported value and returns 0.
- Example: errno = 0, then ioctl (fd, SNDCTL_DSP_CHANNELS, &n) with n = 6 on a stereo card: returns -1 with errno 0. Expected: 0 with n = 2 as on Linux, or at least -1 with EINVAL.
- Fix: Return 0 after storing the current value in the argument, as OSS and Linux do, or call set_errno (EINVAL) before each return -1.
- Run: `./run fhandler-dsp/ioctlerr.c`
- Printed:

		BUG: SNDCTL_DSP_CHANNELS 6 returned -1, errno 0 (No error), channels now 1; expected 0 as on Linux, or -1 with an errno

## read() with an odd size converts the wrong bytes of 16-bit samples

- Line 887, low, ran on Windows.
- Problem: Audio_in::read() converts only the bytes that it has just copied, and assumes that they begin with a whole sample. If a read() begins or ends in the middle of a sample, the wrong byte gets changed or swapped, or none. This concerns AFMT_U16_LE, AFMT_U16_BE and AFMT_S16_BE.
- Example: SETFMT AFMT_U16_LE, then read() of 1 byte at a time while it is silent: returns 00 00 for each sample instead of 00 80. With 3 bytes at a time, 8 of 12 samples are wrong.
- Fix: Convert each block as a whole, once, in waitfordata(), instead of converting the pieces that read() copies.
- Run: `./run fhandler-dsp/oddread.c`
- Printed:

		BUG: reading 3 bytes at a time: 8 of 12 samples are wrong, expected 0: 0080 0000 7fff 0080 0000 8000 0080 ffff 8000 0080 0000 8000

## A WAV file with a chunk of odd length before "fmt " is played as noise

- Line 721, low, ran on Windows.
- Problem: In RIFF files, a chunk with an odd length is followed by a padding byte that its length doesn't include. parsewav() doesn't skip that byte, so it finds none of the later chunks. If "fmt " comes later, the sound is played in the default format; if only "data" does, the header is audible as a click.
- Example: A WAV file with a JUNK chunk of 27 bytes before "fmt " is played in 8000 Hz and 8 bits, including the header. With 28 bytes, it is played correctly in 44100 Hz and 16 bits.
- Fix: Add (blklen & 1) when going to the next chunk.
- Run: `CC_ARGS=-lwinmm ./run fhandler-dsp/wavodd.c`
- Printed:

		BUG: first chunk has 27 bytes and a padding byte: plays 1080 bytes in 8000 Hz, 8 bits; expected 1000 bytes in 44100 Hz, 16 bits

## SNDCTL_DSP_SPEED accepts 1 to 7 Hz, and write() then loops forever, even after SIGKILL

- Line 1401, low, ran on Windows.
- Problem: SPEED accepts whatever WAVE_FORMAT_QUERY of Windows accepts, and that is nearly any number, even -1. Below 8 Hz, blockSize() returns 0, so write() gets blocks of 0 bytes and never makes progress. It loops with the lock held, even if the descriptor is nonblocking, and no signal ends the process; read() waits forever.
- Example: SPEED with 1 returns 0 and keeps 1, then write() of 1000 bytes never returns. With -1, SPEED also returns 0, and write() fails with EIO. Linux sets at least 1000 Hz and at most 192000 Hz.
- Fix: Limit the rate to 1000 to 192000 Hz as Linux does, and return the limited rate in the argument.
- Run: `T=40 ./run fhandler-dsp/speed1.c`
- Printed:

		BUG: write() of 1000 bytes didn't end within 5 s, and used 1125 ms of CPU time; BUG: SIGKILL didn't end it within 5 s

## SNDCTL_DSP_SYNC goes on after a signal handler without SA_RESTART

- Line 1546, low, ran on Windows.
- Problem: SYNC ignores that unlocked_wait() tells that a signal handler without SA_RESTART has run, and waits until everything was played. So a program can't end SYNC with a signal handler that only sets a flag. With large fragments, this can take minutes.
- Example: Write 4 s of sound, then call SYNC with a SIGALRM after 0.3 s, whose handler has no SA_RESTART: returns 0 after 4085 ms. Expected: -1 with EINTR right after the handler, as on Linux, and as read() and write() do here.
- Fix: In the loop of SNDCTL_DSP_SYNC, return -1 with EINTR if unlocked_wait() returns WAIT_SIGNALED. The loop in Audio_out::stop() should stay as it is.
- Run: `./run fhandler-dsp/syncsig.c`
- Printed:

		BUG: the handler ran after 313 ms, SNDCTL_DSP_SYNC returned 0 (errno 0) after 4085 ms; expected -1 (errno 4) at once

## write() of 2 GB or more fails with EFAULT, or claims to have written everything

- Line 1174, low, ran on Windows.
- Problem: `_write()` stores the length in an int. 2 GB to 4 GB become negative, and memcpy() then faults, so write() fails with EFAULT. From 4 GB on, only the rest of the division by 4 GB is played, but write() returns the whole length. `_read()` has the same conversion (not tested).
- Example: mmap() a file of 3 GB and write() it at once to a nonblocking /dev/dsp: -1 with EFAULT. With 4 GB, it returns 4294967296, but plays nothing. Expected: as many bytes as fit, here about 12288.
- Fix: Limit len to e.g. 0x7ffff000 at the start of `_write()` and `_read()`, as Linux does for all files.
- Run: `T=60 ./run fhandler-dsp/huge.c`
- Printed:

		BUG: nonblocking write() of 4294967296 bytes returned 4294967296 (errno 0), expected about 12288, which is what fits

## The first write() reads 12 bytes of the buffer even if it is shorter

- Line 673, low, ran on Windows.
- Problem: parsewav() compares the first bytes with "RIFF" and "WAVE" before it checks the length. So write (fd, NULL, 0) fails with EFAULT. So does a write() of just "RIFF" if the memory behind it isn't accessible.
- Example: write (open ("/dev/dsp", O_WRONLY), NULL, 0) returns -1 with EFAULT, expected 0. write (fd, "RIFF", 4) with the 4 bytes at the end of the last accessible page also fails with EFAULT, expected 4.
- Fix: Return false at the start of parsewav() if nBytes < 12, and return 0 from `_write()` if len is 0.
- Run: `./run fhandler-dsp/shortwrite.c`
- Printed:

		BUG: write (fd, NULL, 0) returned -1, errno 14; expected 0

## GETOSPACE and GETISPACE in a forked child ignore SNDCTL_DSP_SETFRAGMENT

- Line 534, low, ran on Windows.
- Problem: In a child of a program that already plays or records, the Audio object exists, but its device isn't open yet. buf_info() then returns the default fragments and doesn't look at fragment_has_been_set, unlike the code for a device that was never used. In upstream, this only happens with O_CLOEXEC, because fork() doesn't reset the device there otherwise.
- Example: SETFRAGMENT 2 << 16 | 13, write() of 4 bytes, fork(), GETOSPACE in the child: 12 * 1024 bytes. Expected: 2 * 8192, as in the parent, and as in the child after its first write().
- Fix: In `_ioctl()`, only call buf_info() if the device is open (`audio_out_->dev_` or `audio_in_->dev_)`, so that the code for an unused device handles the child.
- Run: `./run fhandler-dsp/forkspace.c`
- Printed:

		BUG: GETOSPACE tells 2 * 8192 in the parent, 12 * 1024 in the child, and 2 * 8192 after write() there

## What else was checked

I read all of dsp.cc, its class in fhandler.h, its callers, its history and the fork's changes, and showed every bug above with the unchanged DLL; upstream has all of them, and I found no new bug in the fork's locking. What Linux does (SETFMT, SPEED, SETFRAGMENT, SYNC) is from my memory of its OSS emulation, not from a run there. These suspicions were wrong: exec() doesn't cut off the sound, a fault in the middle of write() doesn't make close() hang, and WAV headers written alone still set the format. I couldn't settle what happens if the sound card is unplugged (read() would loop forever if waveInAddBuffer() kept failing), or if O_RDWR is used with a card whose input and output support different formats.
