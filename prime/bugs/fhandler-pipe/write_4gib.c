#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>
/* A nonblocking write() with a length of 4 GiB */
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  size_t len = 1ull << 32; int st;
  char *m = mmap (NULL, len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (m == MAP_FAILED) { perror ("mmap"); return 1; }
  if (mprotect (m, 1 << 20, PROT_READ | PROT_WRITE)) { perror ("mprotect"); return 1; }
  for (int i = 0; i < 1 << 20; i++) m[i] = i % 251;
  pid_t pid = fork ();
  if (!pid)
    {
      int p[2]; pipe (p);
      fcntl (p[1], F_SETFL, O_NONBLOCK); fcntl (p[0], F_SETFL, O_NONBLOCK);
      ssize_t n = write (p[1], m, len);
      static char b[1 << 20];
      ssize_t total = 0, k;
      while ((k = read (p[0], b + total, sizeof b - total)) > 0) total += k;
      int i; for (i = 0; i < total && b[i] == m[i]; i++);
      printf ("%s nonblocking write() returned %zd, but the pipe got %zd bytes, of which %d are right\n", n == total && i == total ? "ok" : "BUG", n, total, i);
      _exit (0);
    }
  waitpid (pid, &st, 0);
}
