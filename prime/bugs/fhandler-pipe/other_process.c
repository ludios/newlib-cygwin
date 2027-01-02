/* A child opens the ends of its parent's pipe through /proc/PPID/fd/N. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st; char b[64], n[64];
  pipe (p);
  write (p[1], "hello", 5);
  pid_t pid = fork ();
  if (pid == 0)
    {
      close (p[0]); close (p[1]);
      sprintf (n, "/proc/%d/fd/%d", getppid (), p[1]);
      errno = 0;
      int fd = open (n, O_WRONLY);
      printf ("%s open (writing end, O_WRONLY) returned %d, %s; expected a descriptor\n", fd >= 0 ? "ok" : "BUG", fd, strerror (errno));
      sprintf (n, "/proc/%d/fd/%d", getppid (), p[0]);
      fd = open (n, O_RDONLY);
      if (fd < 0) { perror ("open"); _exit (0); }
      errno = 0;
      ssize_t r = read (fd, b, 5);
      printf ("%s read() from the reading end returned %zd, %s; expected 5\n", r == 5 ? "ok" : "BUG", r, strerror (errno));
      _exit (0);
    }
  for (int i = 0; i < 50; i++)
    {
      if (waitpid (pid, &st, WNOHANG) == pid) return 0;
      usleep (100000);
    }
  printf ("BUG read() from the reading end didn't return within 5 s, although the pipe contains 5 bytes\n");
  kill (pid, SIGKILL); waitpid (pid, &st, 0);
}
