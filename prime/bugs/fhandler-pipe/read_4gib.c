#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
/* read() with a length of 4 GiB from a pipe with 3 bytes */
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  size_t len = 1ull << 32; int st;
  pid_t pid = fork ();
  if (!pid)
    {
      char *m = mmap (NULL, len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
      if (m == MAP_FAILED) { perror ("mmap"); return 1; }
      if (mprotect (m, 1 << 20, PROT_READ | PROT_WRITE)) { perror ("mprotect"); return 1; }
      int p[2]; pipe (p);
      write (p[1], "abc", 3);
      alarm (3);
      ssize_t n = read (p[0], m, len);
      printf ("%s read() returned %zd; expected 3\n", n == 3 ? "ok" : "BUG", n);
      _exit (0);
    }
  int i;
  for (i = 0; i < 60 && waitpid (pid, &st, WNOHANG) == 0; i++) usleep (100000);
  if (i == 60) printf ("BUG read() didn't return within 6 s, not even after SIGALRM; expected 3\n");
  if (i == 60) { kill (pid, SIGKILL); for (i = 0; i < 50 && waitpid (pid, &st, WNOHANG) == 0; i++) usleep (100000); printf ("SIGKILL %s\n", i == 50 ? "didn't work within 5 s" : "worked"); }
}
