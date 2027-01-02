/* speed1.c: SNDCTL_DSP_SPEED accepts 1 Hz, and write() then loops forever, and
   not even SIGKILL ends the process. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <windows.h>
#include <sys/cygwin.h>
#include <sys/wait.h>

static char file[1000];

static int
ends (pid_t pid, int ms)
{
  int status;
  for (; ms > 0 && waitpid (pid, &status, WNOHANG) == 0; ms -= 100)
    usleep (100000);
  return ms > 0;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      int fd = open ("/dev/dsp", O_WRONLY | O_NONBLOCK), rate = 1;
      int res = ioctl (fd, SNDCTL_DSP_SPEED, &rate);
      printf ("SPEED 1 returned %d and set %d Hz; on Linux, 1000 Hz is the least\n", res, rate);
      write (fd, file, sizeof file);
      _exit (0);
    }
  if (ends (pid, 5000))
    printf ("ok: write() of 1000 bytes ended within 5 s\n");
  else
    {
      FILETIME c, e, k, u;
      HANDLE h = OpenProcess (PROCESS_ALL_ACCESS, FALSE, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
      GetProcessTimes (h, &c, &e, &k, &u);
      printf ("BUG: write() of 1000 bytes didn't end within 5 s, and used %d ms of CPU time\n", (int) (*(long long *) &u / 10000));
      kill (pid, SIGTERM);
      printf ("%s\n", ends (pid, 2000) ? "ok: SIGTERM ended it" : "BUG: SIGTERM didn't end it within 2 s");
      kill (pid, SIGKILL);
      printf ("%s\n", ends (pid, 5000) ? "ok: SIGKILL ended it" : "BUG: SIGKILL didn't end it within 5 s");
      TerminateProcess (h, 1);
    }
  return 0;
}
