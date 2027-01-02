/* mount() copies paths of 260 bytes or more into arrays of 260 bytes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <mntent.h>
#include <signal.h>
#include <sys/mount.h>
#include <sys/cygwin.h>
#include <sys/stat.h>
#include <sys/wait.h>

static char *repeat (const char *prefix, size_t len)
{
  char *s = malloc (len + 1);
  memset (s, 'a', len);
  memcpy (s, prefix, strlen (prefix));
  s[len] = 0;
  return s;
}

static void show (const char *what, int status)
{
  if (WIFSIGNALED (status))
    printf ("BUG %s: the process died from signal %d (%s), expected an error\n",
	    what, WTERMSIG (status), strsignal (WTERMSIG (status)));
  else
    printf ("%s: child exited with %d\n", what, WEXITSTATUS (status));
}

int main (int argc, char **argv)
{
  struct stat st;
  int status, r;
  char one[300];

  setvbuf (stdout, NULL, _IONBF, 0);
  /* 1. The Windows path. */
  mkdir ("/test/one", 0755);
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/test/one", one, sizeof one);
  mount (one, "/m1", 0);
  mount (one, "/m2", 0);
  printf ("before: stat /m2 = %d\n", stat ("/m2", &st));
  errno = 0;
  r = mount (repeat ("C:/", 800), "/m1", 0);
  printf ("mount (800 bytes, /m1) = %d, errno %d (%s)\n", r, errno, strerror (errno));
  errno = 0;
  r = stat ("/m2", &st);
  printf ("%s after that: stat /m2 = %d (%s), expected 0\n", r ? "BUG" : "ok", r,
	  strerror (errno));
  umount ("/m2");
  umount ("/m1");

  /* 2. The POSIX path. */
  if (!fork ())
    {
      errno = 0;
      r = mount (one, repeat ("/", atoi (argc > 1 ? argv[1] : "1000")), 0);
      printf ("mount (one, 1000 bytes) = %d, errno %d (%s)\n", r, errno, strerror (errno));
      _exit (0);
    }
  wait (&status);
  show ("mount() with a mount point of 1000 bytes", status);

  /* 3. The cygdrive prefix. */
  errno = 0;
  r = mount (NULL, repeat ("/", 300), MOUNT_CYGDRIVE);
  printf ("mount (prefix of 300 bytes) = %d, errno %d (%s)\n", r, errno, strerror (errno));
  if (!fork ())
    {
      r = stat ("/test", &st);
      printf ("stat /test = %d (%s)\n", r, strerror (errno));
      _exit (0);
    }
  wait (&status);
  show ("stat (\"/test\") after setting a cygdrive prefix of 300 bytes", status);
  return 0;
}
