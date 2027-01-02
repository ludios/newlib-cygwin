/* ftruncate() to the current size must update st_mtime */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int
main (void)
{
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("ft", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write (fd, "abc", 3);
  close (fd);
  struct timespec old[2] = { { 1000000000, 0 }, { 1000000000, 0 } };
  utimensat (AT_FDCWD, "ft", old, 0);
  fd = open ("ft", O_RDWR);
  int res = ftruncate (fd, 3);
  close (fd);
  stat ("ft", &st);
  unlink ("ft");
  printf ("%s: ftruncate() to the same size = %d, st_mtime is %ld; expected the current time\n",
	  st.st_mtime == 1000000000 ? "BUG" : "ok", res, (long) st.st_mtime);
  return 0;
}
