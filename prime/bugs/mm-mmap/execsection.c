/* A program that a child starts keeps the parent's mappings of files. */
#include "common.h"

int
main ()
{
  setup ();
  int fd = temp_file (4 * page);
  char *p = map (NULL, 4 * page, RW, MAP_SHARED, fd, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      execl ("/bin/sleep", "sleep", "5", NULL);
      _exit (1);
    }
  sleep (2);
  munmap (p, 4 * page);
  int r = ftruncate (fd, 0);
  printf ("%s: after munmap(), ftruncate() = %d (%s), expected 0\n",
	  r ? "BUG" : "ok", r, r ? strerror (errno) : "");
  waitpid (pid, NULL, 0);
  r = ftruncate (fd, 0);
  printf ("After the end of the other program, ftruncate() = %d\n", r);
}
