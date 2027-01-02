/* dup() of a queue, then close() of both, frees a buffer in the DLL twice.
   Afterwards, the DLL uses one block of memory for several things at once. */
#include "common.h"
static int child (int dups)
{
  char n[30];
  int bad = 0;
  mqd_t m = mq_open ("/dupfree", O_RDWR);
  for (int i = 0; i < dups; i++)
    close (dup (m));
  close (m);
  for (int i = 0; i < 8; i++)
    {
      sprintf (n, "/tmp/dupfree%d", i);
      if (open (n, O_RDONLY) < 0)
	printf ("   open (\"%s\"): %s\n", n, strerror (errno)), bad++;
    }
  return bad;
}
int main (void)
{
  char n[30];
  setvbuf (stdout, NULL, _IONBF, 0);
  make ("/dupfree", 4, 64, 0);
  for (int i = 0; i < 8; i++)
    {
      sprintf (n, "/tmp/dupfree%d", i);
      close (open (n, O_CREAT | O_RDWR, 0600));
    }
  for (int dups = 0; dups < 4; dups++)
    {
      pid_t pid = fork ();
      if (!pid)
	_exit (child (dups));
      int st = reap (pid, 5);
      printf ("%s: after %d times dup() and close(), a process that opens 8 files ended with status %d (-1: hung), expected 0\n",
	      st ? "BUG" : "ok", dups, st);
    }
  _exit (0);
}
