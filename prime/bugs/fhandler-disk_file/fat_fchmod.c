/* fchmod() on a read-only descriptor on a FAT32 disk */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#define FILE_ "/cygdrive/f/fhandler-disk_file.tmp"
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open (FILE_, O_CREAT | O_RDWR, 0644));
  int r1 = chmod (FILE_, 0644);
  int fd = open (FILE_, O_RDONLY);
  errno = 0;
  int r2 = fchmod (fd, 0644);
  int e2 = errno;
  close (fd);
  unlink (FILE_);
  printf ("%s: chmod() = %d, fchmod() of a descriptor opened with O_RDONLY = %d (%s); expected 0 both times\n",
	  r1 || r2 ? "BUG" : "ok", r1, r2, strerror (e2));
  return 0;
}
