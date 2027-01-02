/* Cygwin: two serial ports that are connected to each other. Linux: a pty,
   whose slave is TTY, the side that a test is about. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <termios.h>
#include <poll.h>
#include <time.h>
#include <pthread.h>
#include <setjmp.h>
#include <sys/ioctl.h>
#include <sys/wait.h>

static int tty, peer;
static volatile int signals;

static double now (void)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}
static void die (const char *what) { printf ("%s: %s\n", what, strerror (errno)); exit (2); }
static int port (const char *name, int flags)
{
  int fd;
  for (int i = 0; i < 50; i++, usleep (100000))	/* maybe another program has it open */
    if ((fd = open (name, flags | O_NOCTTY)) >= 0)
      return fd;
  die (name);
  return -1;
}
static void raw (int fd, int vmin, int vtime)
{
  struct termios t;
  if (tcgetattr (fd, &t))
    die ("tcgetattr");
  cfmakeraw (&t);
  t.c_iflag = t.c_oflag = 0;
  t.c_cflag = CS8 | CREAD | CLOCAL;
  t.c_cc[VMIN] = vmin;
  t.c_cc[VTIME] = vtime;
  cfsetispeed (&t, B115200);
  cfsetospeed (&t, B115200);
  if (tcsetattr (fd, TCSANOW, &t))
    die ("tcsetattr");
  tcflush (fd, TCIOFLUSH);
}
static void handler (int sig) { signals++; }
static void start (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = handler };	/* no SA_RESTART */
  sigaction (SIGALRM, &sa, NULL);
#ifdef __linux__
  peer = posix_openpt (O_RDWR | O_NOCTTY);
  grantpt (peer); unlockpt (peer);
  tty = port (ptsname (peer), O_RDWR);
#else
  peer = port ("/dev/ttyS0", O_RDWR);
  tty = port ("/dev/ttyS1", O_RDWR);
  raw (peer, 1, 0);
  raw (tty, 1, 0);
#endif
}
/* Open the port anew, as a program does that starts now. */
static void reopen (void)
{
  close (tty);
#ifdef __linux__
  tty = port (ptsname (peer), O_RDWR);
#else
  tty = port ("/dev/ttyS1", O_RDWR);
#endif
}
/* Let a child process send DATA after some seconds. */
static pid_t send_later (double delay, const char *data)
{
  pid_t pid = fork ();
  if (pid)
    return pid;
  usleep (delay * 1e6);
  write (peer, data, strlen (data));
  _exit (0);
}
static const char *result (int n, int e)
{
  static char s[100];
  if (n < 0)
    snprintf (s, sizeof s, "-1, %s", strerror (e));
  else
    snprintf (s, sizeof s, "%d", n);
  return s;
}
