/* A Windows path of almost 32768 bytes gets longer as a POSIX path. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <malloc.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/cygwin.h>
#include <sys/wait.h>
#include <sys/stat.h>
int main (int argc, char **argv)
{
  int status;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      char p[300]; memset (p, 'p', 300); p[0] = '/'; p[atoi (argv[1])] = 0;
      printf ("mount = %d\n", mount (NULL, p, MOUNT_CYGDRIVE));
    }
  size_t len = 32760;
  char *s = malloc (len + 1);
  memset (s, 'a', len); memcpy (s, "C:\\", 3); s[len] = 0;
  for (int i = 100; i < len; i += 100) s[i] = '\\';
  errno = 0;
  if (!fork ())
    {
  ssize_t r = cygwin_conv_path (CCP_WIN_A_TO_POSIX, s, NULL, 0);
  printf ("%s cygwin_conv_path() needs %d bytes, errno %d, the buffer in the DLL has 32768\n", r > 32768 ? "BUG" : "ok", (int) r, errno);
      struct stat st;
      symlink ("lnk1", "/tmp/lnk0"); symlink ("lnk2", "/tmp/lnk1"); symlink ("/usr/bin/../bin", "/tmp/lnk2");
      printf ("stat = %d\n", stat ("/tmp/lnk0/../bin/ls.exe", &st));
      chdir ("/tmp/lnk0");
      system ("true");
      _exit (0);
    }
  wait (&status);
  printf ("child status %x\n", status);
  return 0;
}
