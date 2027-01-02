/* Starting a Windows program moves the position of all files with O_APPEND to their end,
   also of those with O_CLOEXEC, which that program doesn't get.  (Without O_CLOEXEC, this
   is done on purpose.) */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <unistd.h>
#include <sys/wait.h>

int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
#ifdef __CYGWIN__
  char *args[] = { "/cygdrive/c/Windows/System32/hostname.exe", NULL };
#else
  char *args[] = { "/bin/sh", "-c", "uname -n", NULL };
#endif
  extern char **environ;
  for (int cloexec = 1; cloexec >= 0; cloexec--)
    {
      char b[10] = "";
      int fd = open ("appendpos.txt", O_RDWR | O_CREAT | O_TRUNC | O_APPEND | (cloexec ? O_CLOEXEC : 0), 0666);
      write (fd, "0123456789", 10);
      lseek (fd, 0, SEEK_SET);
      read (fd, b, 3);
      pid_t p;
      int st, e = posix_spawn (&p, args[0], NULL, NULL, args, environ);
      if (e) { printf ("posix_spawn: %s\n", strerror (e)); return 1; }
      waitpid (p, &st, 0);
      int r = read (fd, b, 3);
      printf ("%s: O_APPEND%s: after running a program, read () returns %d bytes, expected 3\n", r == 3 ? "ok" : cloexec ? "BUG" : "on purpose", cloexec ? " | O_CLOEXEC" : "", r);
      close (fd);
    }
  unlink ("appendpos.txt");
  return 0;
}
