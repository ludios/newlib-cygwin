/* After fork(), the child uses the value of a file handle of the parent, which
   belongs to nothing in the child, or to another file. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  enum { FILES = 150 };
  struct stat p, c;
  char n[40];
  umask (0);
  for (int j = 0; j < 50; j++)
    open ("/dev/null", O_RDONLY);
  mqd_t m = make ("/forkstat", 4, 64, 0);
  fstat (m, &p);
  printf ("parent: fstat(): mode %o\n", p.st_mode);
  if (!fork ())
    {
      int r = fstat (m, &c);
      printf ("%s: child: fstat() = %d, mode %o, expected 0, mode %o\n",
	      r == 0 && c.st_mode == p.st_mode ? "ok" : "BUG", r, c.st_mode, p.st_mode);
      for (int i = 0; i < FILES; i++)
	{
	  sprintf (n, "/tmp/forkstat%d", i);
	  int fd = open (n, O_CREAT | O_RDWR, 0600);
	  fchmod (fd, 0604);
	}
      errno = 0;
      r = fchmod (m, 0777);
      printf ("%s: child: fchmod() = %d, %s, expected 0\n", r ? "BUG" : "ok", r, strerror (errno));
      for (int i = 0; i < FILES; i++)
	{
	  sprintf (n, "/tmp/forkstat%d", i);
	  if (!stat (n, &c) && c.st_mode != 0100604)
	    printf ("BUG: child: fchmod() of the queue changed the mode of %s to %o, expected %o\n", n, c.st_mode, 0100604);
	  unlink (n);
	}
      _exit (0);
    }
  wait (NULL);
  mq_unlink ("/forkstat");
}
