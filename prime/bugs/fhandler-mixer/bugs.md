# Bugs found in winsup/cygwin/fhandler/mixer.cc

[README.md](../README.md) explains this.

## Repeated volume ioctls on /dev/mixer sometimes crash the program inside waveOutGetDevCaps()

- Line 136, medium, ran on Windows.
- Problem: Each ioctl that reads or writes the volume also calls waveOutGetDevCaps() (since commit abfa508e727b). Together with waveOutGetVolume() or waveOutSetVolume(), this hits a race in Windows' COM code: CoCreateInstance() calls an object that is already gone, apparently because no thread of the program keeps COM initialized. Windows then ends the process with 0xC0000409 or 0xC0000005, often without SIGSEGV, and bash even sees exit status 0.
- Example: A program that calls ioctl (fd, SOUND_MIXER_READ_VOLUME, &v) 1500 times in a row: 5 of 10 runs died in one test, 1 of 10 in another; expected: none. Writing and then reading every 20 ms also crashed 2 of 8 programs, after 5 s and 15 s. Only reading every 20 ms never crashed in 80000 calls, and neither did 1000 programs that wrote and read once.
- Fix: Call CoIncrementMTAUsage() (combase.dll) once per process, also in a forked child, before the first of these calls. Or ask for the device's capabilities only once per process instead of in every ioctl, which I have not tested.
- Run: `T=200 ./run fhandler-mixer/fade.c`
- Printed:

		BUG: 2 of 28 children crashed while they set the volume up to 1500 times, 0 failed otherwise, expected 0 (first crash: exit code 0xc0000005, waitpid status 0xb). A debugger shows fhandler_dev_mixer::ioctl -> waveOutGetDevCapsA -> wdmaud -> AudioSes -> CoCreateInstance -> combase. The same calls in a program without cygwin1.dll (native.c) crash in 27 of 48 runs, but in 0 of 40 with only one of the two kinds of calls, and in 0 of 40 after CoIncrementMTAUsage(). A DLL with that call crashed in none of 64 children and 10 programs.

## open("/dev/mixer") succeeds on a machine without a sound device

- Line 37, medium, ran on Windows.
- Problem: open() in an fhandler must return 0 for failure, but this one returns -1 after it has set ENXIO or EINVAL. fhandler_base::open_with_arch() and open() take any value but 0 as success. So the program gets a descriptor without a Windows handle, whose dup() and close() fail with EBADF.
- Example: open ("/dev/mixer", O_RDWR) without any sound device, e.g. on a server: it returns 3, and SOUND_MIXER_READ_DEVMASK on it succeeds and claims that there are volume, mic and line controls. Expected is -1 with ENXIO, as /dev/dsp does. open ("/dev/mixer", 3) also returns a descriptor, though the code wants to fail with EINVAL.
- Fix: Initialize ret with 0 instead of -1, as fhandler_dev_dsp::open() does. With that, the program prints ok.
- Run: `CC_ARGS=-lwinmm ./run fhandler-mixer/nodevice.c`
- Printed:

		BUG: open returned 3 without a sound device, expected -1 with ENXIO. (The VM has a sound card, so the program makes waveInGetNumDevs() and waveOutGetNumDevs() return 0 in its own process; the DLL is unchanged. After fork() with O_CLOEXEC, the child also prints "fork_fixup: /dev/mixer - Win32 error 6".)

## Setting the volume through /dev/mixer only changes the volume of the calling program

- Line 127, medium, ran on Windows.
- Problem: The ioctl uses waveOutSetVolume() and waveOutGetVolume(), which since Windows Vista only concern the calling program's own slider in the volume mixer. So a mixer program can't change what other programs play, and it shows 100 % while the sound card's volume is e.g. 67 %. On Linux and in the OSS guide, SOUND_MIXER_VOLUME is the master volume of the card, for everybody. Nothing documents the difference.
- Example: One program sets SOUND_MIXER_WRITE_VOLUME to 0x1e1e (30 %), then another one reads SOUND_MIXER_READ_VOLUME: it gets 0x6464 (100 %) instead of 0x1e1e, and its sound stays as loud as before.
- Fix: Use IAudioEndpointVolume (COM) of the default device for SOUND_MIXER_VOLUME; winmm's mixerGetControlDetails() also only shows the program's own volume. If the present behaviour is wanted, because players then don't change the volume of everything, document it.
- Run: `./run fhandler-mixer/otherprogram.c`
- Printed:

		BUG: this program still has volume 0x6464, expected 0x1e1e

## `SOUND_MIXER_WRITE_*` doesn't return the value that was really set

- Line 124, low, ran on Windows.
- Problem: These ioctls are defined with `_SIOWR`, and the OSS guide says that they store the new setting in the argument, which Linux does, too. Cygwin leaves the argument unchanged for the volume and for the recording source. So a program that shows or keeps the returned value is wrong whenever the setting was limited or refused.
- Example: v = 0x7878 (120 %); ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &v): v stays 0x7878, although the volume is now 0x6464; Linux stores 0x6464 in v. The same with SOUND_MIXER_WRITE_RECSRC and SOUND_MASK_CD: v stays 0x100, although the source is still the microphone, 0x80.
- Fix: After a successful write of the volume, go on with the code that reads it, and after a write of the recording source, store 1 << rec_source in `*(int` `*)` buf. With that, the program prints ok.
- Run: `./run fhandler-mixer/writeback.c`
- Printed:

		BUG: WRITE_VOLUME of 0x7878 = 0, argument is 0x7878 afterwards, real volume 0x6464, expected 0x6464 for both

## ioctl() on /dev/mixer with an invalid pointer crashes instead of failing with EFAULT

- Line 98, low, ran on Windows.
- Problem: The function reads and writes `*(int` `*)` buf without `__try` and `__except` (EFAULT). So an invalid pointer ends the program with SIGSEGV, where Linux returns EFAULT.
- Example: ioctl (fd, SOUND_MIXER_READ_VOLUME, NULL): the program gets SIGSEGV; expected is -1 with EFAULT, as for /dev/dsp in this fork.
- Fix: Put the switch into `__try` { ... } `__except` (EFAULT) { ret = -1; } `__endtry`, and replace "goto out" with `__leave`. With that, the program prints ok.
- Run: `./run fhandler-mixer/badpointer.c`
- Printed:

		BUG: /dev/mixer ioctl (SOUND_MIXER_READ_VOLUME, NULL) got Segmentation fault, expected -1 with EFAULT

## Bits above the lower 16 of a volume make the right channel loud

- Line 68, low, ran on Windows.
- Problem: volume_oss_to_winmm() takes vol_oss >> 8 as the right volume without "& 0xff". So any bit above the lower 16 makes the right channel too large, and it is then limited to 100 %. The OSS guide says that the upper 16 bits are undefined and should be ignored, and Linux masks them.
- Example: v = 0x10a0a; ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &v) sets 10 % left and 100 % right; expected are 10 % and 10 %.
- Fix: vol_r = (((unsigned int) vol_oss) >> 8) & 0xff; with that, the program prints ok.
- Run: `./run fhandler-mixer/highbits.c`
- Printed:

		BUG: after writing 0x10a0a, the volume is 10 % left, 100 % right, expected 10 and 10

## What else was checked

I checked every function and ioctl of the file, its base class functions, and Linux's OSS mixer and the OSS guide, and tried a fix in a changed DLL for every bug except the per-program volume. These suspicions were wrong: the rounding of volumes (1515 pairs came back unchanged), a handle leak when reopening through /proc/self/fd, and volume ioctls after fork(); I left out the recording source, and the mic and line levels that always read 0, because comments or the commit message call them dummies or not yet possible. I could not settle how devices without separate left and right volumes behave, as the VM has none, nor which COM object is freed too early in the crash, which also happens in programs without Cygwin. While testing I saw a bug that isn't this file's: bash gets exit status 0 from any program that Windows ends with 0xC0000409 (fhandler-mixer/ff.c shows it); pinfo::status_exit() in pinfo.cc would be the place to start looking, but I did not look for the cause.
