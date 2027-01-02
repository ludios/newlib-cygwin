/* open ("/dev/mixer") must fail with ENXIO if there is no sound device.

   This VM has one, so make waveInGetNumDevs() and waveOutGetNumDevs() return 0
   in this process only, as they do on a machine without a sound card.  Nothing
   of cygwin1.dll is changed.  Build it with -lwinmm. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <sys/wait.h>
#include <windows.h>
#include <mmsystem.h>

static void
return_zero (const char *name)
{
  static const unsigned char code[] = { 0x31, 0xc0, 0xc3 }; /* xor eax,eax; ret */
  void *p = (void *) GetProcAddress (LoadLibraryA ("winmm.dll"), name);
  DWORD old;
  if (!VirtualProtect (p, sizeof code, PAGE_EXECUTE_READWRITE, &old))
    printf ("VirtualProtect: %u\n", (unsigned) GetLastError ());
  memcpy (p, code, sizeof code);
  VirtualProtect (p, sizeof code, old, &old);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  return_zero ("waveInGetNumDevs");
  return_zero ("waveOutGetNumDevs");
  printf ("devices: %u in, %u out\n", waveInGetNumDevs (), waveOutGetNumDevs ());

  errno = 0;
  int dsp = open ("/dev/dsp", O_WRONLY);
  printf ("open (\"/dev/dsp\") = %d, errno %d (%s)\n", dsp, errno, strerror (errno));
  errno = 0;
  int fd = open ("/dev/mixer", O_RDWR | O_CLOEXEC);
  int err = errno;
  printf ("open (\"/dev/mixer\") = %d, errno %d (%s)\n", fd, err, strerror (err));
  if (fd < 0)
    {
      printf (err == ENXIO ? "ok: open failed with ENXIO\n"
			   : "BUG: open failed, but not with ENXIO\n");
      return 0;
    }
  int mask = -1;
  int r = ioctl (fd, SOUND_MIXER_READ_DEVMASK, &mask);
  printf ("SOUND_MIXER_READ_DEVMASK: %d, mask %#x\n", r, mask);
  errno = 0;
  int d = dup (fd);
  printf ("dup = %d, errno %d (%s)\n", d, errno, strerror (errno));
  pid_t pid = fork ();
  if (!pid)
    _exit (0);
  waitpid (pid, NULL, 0);
  errno = 0;
  r = close (fd);
  printf ("close = %d, errno %d (%s)\n", r, errno, strerror (errno));
  printf ("BUG: open returned %d without a sound device, expected -1 with ENXIO\n", fd);
  return 0;
}
