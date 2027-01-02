/* close() of a terminal doesn't release its flock() lock if another open()ed
   descriptor of the terminal exists */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pty.h>
#include <sys/file.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int master, slave;
  char name[100];
  openpty (&master, &slave, name, NULL, NULL);
  int a = open (name, O_RDWR | O_NOCTTY), b = open (name, O_RDWR | O_NOCTTY);
  if (flock (a, LOCK_EX | LOCK_NB))
    perror ("flock a");
  if (!flock (b, LOCK_EX | LOCK_NB))
    printf ("   flock () doesn't work at all\n");
  close (a);
  errno = 0;
  int n = flock (b, LOCK_EX | LOCK_NB);
  printf ("%s flock () after closing the descriptor that had the lock: %d, %s; "
	  "expected 0\n", n ? "BUG" : "ok", n, strerror (errno));
  return 0;
}
