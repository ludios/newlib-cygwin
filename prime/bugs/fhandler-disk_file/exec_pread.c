/* pread()/pwrite() on a descriptor that a program inherits by exec() after the
   old program used pread(): uses the value of a handle of the old program. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
int
main (int argc, char **argv)
{
  char buf[64] = { 0 };
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      int fd = open ("right.txt", O_RDWR | O_CREAT | O_TRUNC, 0600);
      write (fd, "right", 5);
      pread (fd, buf, 5, 0);
      char a[20];
      sprintf (a, "%d", fd);
      execl (argv[0], argv[0], a, NULL);
      return 1;
    }
  int fd = atoi (argv[1]);
  ssize_t r1 = pread (fd, buf, 5, 0);
  int e1 = errno;
  /* Windows gives the old value of the handle to one of these files. */
  for (int i = 0; i < 200; i++)
    {
      char n[20];
      sprintf (n, "other%d.txt", i);
      write (open (n, O_RDWR | O_CREAT | O_TRUNC, 0600), "other", 5);
    }
  ssize_t r2 = pread (fd, buf, 5, 0);
  pwrite (fd, "WRITE", 5, 0);
  char victim[100] = "none";
  for (int i = 0; i < 200; i++)
    {
      char n[20], c[6] = { 0 };
      sprintf (n, "other%d.txt", i);
      int f = open (n, O_RDONLY);
      read (f, c, 5);
      close (f);
      if (!strcmp (c, "WRITE"))
	strcpy (victim, n);
    }
  if (r1 == 5 && r2 == 5 && !strcmp (buf, "right") && !strcmp (victim, "none"))
    printf ("ok: pread() = 5, '%s', and pwrite() changed right.txt\n", buf);
  else
    printf ("BUG: after exec(), pread() of right.txt = %zd (errno %d), then, after opening other files, %zd '%s', and pwrite() changed %s; expected 5 'right' both times and no other file changed\n",
	    r1, r1 < 0 ? e1 : 0, r2, buf, victim);
  return 0;
}
