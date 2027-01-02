/* While one process mounts something, others look up paths in the wrong mount. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <time.h>
int main (void)
{
  volatile int *c = mmap (0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  printf ("before: stat = %d\n", stat ("/usr/bin/ls.exe", &st));
  pid_t p = fork ();
  if (!p)
    for (;;)
      {
        char n[40];
        for (int i = 0; i < 10; i++)
          { snprintf (n, 40, "/m%d", i); mount ("C:/b", n, 0); c[0]++; }
        for (int i = 0; i < 10; i++)
          { snprintf (n, 40, "/m%d", i); umount (n); }
      }
  int bad = 0, n = 0, err = 0;
  for (time_t t = time (0); time (0) < t + 10; n++)
    if (stat ("/usr/bin/ls.exe", &st))
      bad++, err = errno;
  kill (p, SIGKILL);
  wait (0);
  printf ("%s stat (/usr/bin/ls.exe) failed %d of %d times (%s), during %d mounts and umounts each, expected 0\n",
          bad ? "BUG" : "ok", bad, n, strerror (err), c[0]);
  return 0;
}
