/* Mandatory locks: fcntl (fd, F_LCK_MANDATORY, 1) */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static int
lock (int fd, int cmd, int type, off_t start, off_t len)
{
  struct flock fl = { .l_type = type, .l_whence = SEEK_SET, .l_start = start, .l_len = len };
  return fcntl (fd, cmd, &fl);
}

/* Which bytes are locked?  */
static const char *
locked (void)
{
  static char res[100];
  int fd = open ("mandatory.lock", O_RDWR);
  char *p = res;
  fcntl (fd, F_LCK_MANDATORY, 1);
  for (int i = 0; i < 20; i++)
    {
      int r = lock (fd, F_SETLK, F_WRLCK, i, 1);
      *p++ = r ? 'L' : '.';
      if (!r)
	lock (fd, F_SETLK, F_UNLCK, i, 1);
    }
  *p = 0;
  close (fd);
  return res;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("mandatory.lock", O_RDWR | O_CREAT | O_TRUNC, 0600);
  int other = open ("mandatory.lock", O_RDWR), res;
  ftruncate (fd, 20);
  fcntl (fd, F_LCK_MANDATORY, 1);
  fcntl (other, F_LCK_MANDATORY, 1);

  res = lock (fd, F_SETLK, F_WRLCK, 5, 5);
  printf ("l_start 5, l_len 5: %d, locked %s\n", res, locked ());

  errno = 0;
  res = lock (other, F_SETLK, F_WRLCK, 5, 5);
  printf ("%s F_SETLK of what another one has locked: %d, errno %d (%s), expected -1, EAGAIN or EACCES\n",
	  res == -1 && (errno == EAGAIN || errno == EACCES) ? "ok " : "BUG", res, errno, strerror (errno));
  errno = 0;
  res = flock (other, LOCK_EX | LOCK_NB);
  printf ("%s flock (LOCK_EX | LOCK_NB) of what another one has locked: %d, errno %d (%s), expected -1, EWOULDBLOCK\n",
	  res == -1 && errno == EWOULDBLOCK ? "ok " : "BUG", res, errno, strerror (errno));
  lseek (other, 5, SEEK_SET);
  errno = 0;
  res = lockf (other, F_TEST, 5);
  printf ("%s lockf (F_TEST) of what another one has locked: %d, errno %d (%s), expected -1, EAGAIN or EACCES\n",
	  res == -1 && (errno == EAGAIN || errno == EACCES) ? "ok " : "BUG", res, errno, strerror (errno));
  res = lock (fd, F_SETLK, F_UNLCK, 5, 5);

  res = lock (fd, F_SETLK, F_WRLCK, 10, -5);
  const char *l = locked ();
  printf ("%s l_start 10, l_len -5: %d, locked %s, expected .....LLLLL..........\n",
	  strcmp (l, ".....LLLLL..........") ? "BUG" : "ok ", res, l);
  lock (fd, F_SETLK, F_UNLCK, 10, -5);

  errno = 0;
  res = lock (fd, F_SETLK, F_WRLCK, 10, 0);
  l = locked ();
  printf ("%s l_start 10, l_len 0: %d, errno %d (%s), locked %s, expected 0, ..........LLLLLLLLLL\n",
	  strcmp (l, "..........LLLLLLLLLL") ? "BUG" : "ok ", res, errno, strerror (errno), l);
  close (fd);
  close (other);
  unlink ("mandatory.lock");
}
