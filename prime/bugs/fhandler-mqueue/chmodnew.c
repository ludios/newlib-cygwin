/* After fchmod() on a new queue, fstat() says that it is a directory. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat s;
  mqd_t m = make ("/chmodnew", 4, 64, 0);
  int r = fchmod (m, 0666);
  fstat (m, &s);
  printf ("%s: fchmod() = %d, then fstat(): mode %o, S_ISREG %d, S_ISDIR %d, expected mode 100666\n",
	  s.st_mode == 0100666 ? "ok" : "BUG", r, s.st_mode, S_ISREG (s.st_mode), S_ISDIR (s.st_mode));
  r = fchmod (m, 0660);
  stat ("/dev/mqueue/chmodnew", &s);
  printf ("   2nd fchmod %d: stat(): mode %o\n", r, s.st_mode);
  system ("lsattr /dev/mqueue/chmodnew; getfacl /dev/mqueue/chmodnew; icacls \"`cygpath -w /dev/mqueue/chmodnew`\"");
  mq_unlink ("/chmodnew");
}
