/* open() and access() of a FIFO that the caller may use because of one of its
   supplementary groups, here 545 (Users).  Needs an administrator, for chown(). */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("fifo_group.tmp");
  unlink ("fifo_group.file");
  mkfifo ("fifo_group.tmp", 0660);
  chmod ("fifo_group.tmp", 0660);
  close (open ("fifo_group.file", O_RDWR | O_CREAT, 0660));
  chmod ("fifo_group.file", 0660);
  if (chown ("fifo_group.tmp", 18, 545) || chown ("fifo_group.file", 18, 545))
    perror ("chown");
  struct stat st;
  stat ("fifo_group.tmp", &st);
  int g[100], n = getgroups (100, g), member = 0;
  while (n-- > 0)
    member |= g[n] == 545;
  printf ("   uid %d, in group 545: %d; the FIFO: uid %d, gid %d, mode %o\n",
	  getuid (), member, st.st_uid, st.st_gid, st.st_mode & 0777);
  errno = 0;
  int fd = open ("fifo_group.file", O_RDONLY | O_NONBLOCK);
  printf ("%s open () of a file with the same permissions: %s; expected success\n",
	  fd < 0 ? "BUG" : "ok", strerror (errno));
  errno = 0;
  fd = open ("fifo_group.tmp", O_RDONLY | O_NONBLOCK);
  printf ("%s open () of the FIFO: %s; expected success\n",
	  fd < 0 ? "BUG" : "ok", strerror (errno));
  errno = 0;
  n = access ("fifo_group.tmp", R_OK);
  printf ("%s access () of the FIFO: %d, %s; expected 0\n", n ? "BUG" : "ok", n,
	  strerror (errno));
  unlink ("fifo_group.tmp");
  unlink ("fifo_group.file");
  return 0;
}
