/* write() after futimens() doesn't update st_mtime anymore */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int
main (void)
{
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("fut", O_CREAT | O_RDWR | O_TRUNC, 0600);
  struct timespec old[2] = { { 1000000000, 0 }, { 1000000000, 0 } };
  futimens (fd, old);
  sleep (1);
  write (fd, "new data", 8);
  close (fd);
  stat ("fut", &st);
  unlink ("fut");
  printf ("%s: after futimens (1000000000) and write(), st_mtime is %ld; expected the current time\n",
	  st.st_mtime == 1000000000 ? "BUG" : "ok", (long) st.st_mtime);
  return 0;
}
