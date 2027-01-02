/* close() of an inherited descriptor, on which the old program has used
   pread() before exec(), closes the handle of another file. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#define N 200
int
main (int argc, char **argv)
{
  char c;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      char a[20];
      int fd = open ("inherited", O_RDWR | O_CREAT | O_TRUNC, 0600);
      write (fd, "x", 1);
      pread (fd, &c, 1, 0);
      sprintf (a, "%d", fd);
      execl (argv[0], argv[0], a, NULL);
      return 1;
    }
  int fds[N], bad = 0, err = 0;
  for (int i = 0; i < N; i++)
    fds[i] = open ("inherited", O_RDONLY);
  close (atoi (argv[1]));
  for (int i = 0; i < N; i++)
    if (read (fds[i], &c, 1) != 1)
      bad++, err = errno;
  unlink ("inherited");
  printf ("%s: after close() of the inherited descriptor, read() fails on %d of %d other files (%s); expected 0\n",
	  bad ? "BUG" : "ok", bad, N, strerror (err));
  return 0;
}
