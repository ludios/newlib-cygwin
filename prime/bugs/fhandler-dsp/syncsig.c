/* syncsig.c: SNDCTL_DSP_SYNC goes on after a signal handler without SA_RESTART. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static double handled;

static void
handler (int sig)
{
  handled = now ();
}

static char sound[32768];

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* 2 fragments of 16 KB, which take 4 s */
  int fd = open ("/dev/dsp", O_WRONLY), fragment = 2 << 16 | 14;
  ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &fragment);
  write (fd, sound, sizeof sound);
  struct sigaction action = { .sa_handler = handler };
  sigaction (SIGALRM, &action, NULL);
  setitimer (ITIMER_REAL, &(struct itimerval) { { 0 }, { 0, 300000 } }, NULL);
  double start = now ();
  int res = ioctl (fd, SNDCTL_DSP_SYNC, NULL), err = res ? errno : 0;
  double end = now ();
  printf ("%s: the handler ran after %.0f ms, SNDCTL_DSP_SYNC returned %d (errno %d) after %.0f ms; expected -1 (errno %d) at once\n",
	  end - handled > 1500 ? "BUG" : "ok", handled - start, res, err, end - start, EINTR);
  ioctl (fd, SNDCTL_DSP_RESET);
  return 0;
}
