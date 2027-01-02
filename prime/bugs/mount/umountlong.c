/* umount() copies paths longer than 32767 bytes into a buffer of 32768 bytes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/wait.h>
#include <sys/stat.h>
int main (int argc, char **argv)
{
  int status;
  size_t len = argc > 1 ? atoi (argv[1]) : 1000000;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!fork ())
    {
      char *s = malloc (len + 1);
      memset (s, 'a', len); s[0] = '/'; s[len] = 0;
      errno = 0;
      int r = umount (s);
      printf ("umount (%d bytes) = %d, errno %d (%s)\n", (int) len, r, errno, strerror (errno));
      /* Use more of the DLL's path buffers. */
      struct stat st;
      symlink ("lnk1", "/tmp/lnk0"); symlink ("lnk2", "/tmp/lnk1"); symlink ("/usr/bin/../bin", "/tmp/lnk2");
      printf ("stat = %d\n", stat ("/tmp/lnk0/../bin/ls.exe", &st));
      chdir ("/tmp/lnk0");
      system ("true");
      _exit (r == -1 && errno == ENAMETOOLONG ? 0 : 1);
    }
  wait (&status);
  if (WIFSIGNALED (status))
    printf ("BUG umount() killed the process with signal %d, expected ENAMETOOLONG\n", WTERMSIG (status));
  else
    printf ("%s exit status %d\n", WEXITSTATUS (status) ? "BUG wrong errno," : "ok", WEXITSTATUS (status));
  return 0;
}
