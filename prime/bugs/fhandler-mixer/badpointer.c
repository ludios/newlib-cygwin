/* An invalid pointer must make ioctl() fail with EFAULT, not crash. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <sys/wait.h>

static void
check (const char *path, const char *name, unsigned long cmd)
{
  int status;
  pid_t pid = fork ();
  if (!pid)
    {
      int fd = open (path, O_RDWR);
      errno = 0;
      int r = ioctl (fd, cmd, (void *) 0);
      _exit (r == -1 && errno == EFAULT ? 0 : 1);
    }
  waitpid (pid, &status, 0);
  if (WIFSIGNALED (status))
    printf ("BUG: %s ioctl (%s, NULL) got %s, expected -1 with EFAULT\n", path, name, strsignal (WTERMSIG (status)));
  else
    printf ("%s: %s ioctl (%s, NULL)\n", WEXITSTATUS (status) ? "BUG: no EFAULT" : "ok", path, name);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  check ("/dev/mixer", "SOUND_MIXER_READ_DEVMASK", SOUND_MIXER_READ_DEVMASK);
  check ("/dev/mixer", "SOUND_MIXER_READ_VOLUME", SOUND_MIXER_READ_VOLUME);
  check ("/dev/mixer", "SOUND_MIXER_WRITE_VOLUME", SOUND_MIXER_WRITE_VOLUME);
  check ("/dev/dsp", "SNDCTL_DSP_GETFMTS", SNDCTL_DSP_GETFMTS);
  return 0;
}
