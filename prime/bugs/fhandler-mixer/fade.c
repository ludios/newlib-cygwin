/* A program that changes the volume in steps through /dev/mixer, and reads it
   back, must not crash.  Usage: fade [CHILDREN [STEPS]].  4 children at a time
   fade the volume in and out, until one of them has crashed.  An exit code of
   0xC0000005 or 0xC0000409 is a crash in waveOutGetDevCaps(), called by
   fhandler_dev_mixer::ioctl().  Cygwin's waitpid() reports the latter as a normal
   exit, so look at the exit code of Windows.  Run it with T=200. */
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/cygwin.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <sys/wait.h>
#include <windows.h>

static int
child (int steps)
{
  int fd = open ("/dev/mixer", O_RDWR);
  if (fd < 0)
    return 1;
  for (int i = 0; i < steps; i++)
    {
      int level = i % 200 < 100 ? i % 200 : 200 - i % 200, now;
      int vol = level | level << 8;
      if (ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &vol)
	  || ioctl (fd, SOUND_MIXER_READ_VOLUME, &now))
	return 2;
    }
  return 42;
}

int
main (int argc, char **argv)
{
  int children = argc > 1 ? atoi (argv[1]) : 80;
  int steps = argc > 2 ? atoi (argv[2]) : 1500;
  int crashed = 0, other = 0, n;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (n = 0; n < children && !crashed && !other; n += 4)
    {
      pid_t pid[4];
      HANDLE h[4];
      int go[2];
      pipe (go);
      for (int i = 0; i < 4; i++)
	if (!(pid[i] = fork ()))
	  {
	    char c;
	    close (go[1]);
	    read (go[0], &c, 1);	/* Wait until the parent has a handle. */
	    _exit (child (steps));
	  }
      for (int i = 0; i < 4; i++)
	h[i] = OpenProcess (PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE,
			    cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid[i]));
      close (go[0]);
      close (go[1]);
      for (int i = 0; i < 4; i++)
	{
	  int status;
	  DWORD code = 0;
	  waitpid (pid[i], &status, 0);
	  WaitForSingleObject (h[i], 5000);
	  GetExitCodeProcess (h[i], &code);
	  CloseHandle (h[i]);
	  if (code >= 0xc0000000)
	    {
	      if (!crashed++)
		printf ("first crash: exit code %#x, waitpid status %#x\n", (unsigned) code, status);
	    }
	  else if (status != 42 << 8)
	    {
	      if (!other++)
		printf ("other failure: exit code %#x, waitpid status %#x\n", (unsigned) code, status);
	    }
	}
    }
  if (crashed || other)
    printf ("BUG: %d of %d children crashed while they set the volume up to %d times, %d failed otherwise, expected 0\n",
	    crashed, n, steps, other);
  else
    printf ("ok: %d children set the volume %d times each\n", children, steps);
  return 0;
}
