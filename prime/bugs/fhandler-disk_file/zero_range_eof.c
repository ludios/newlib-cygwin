/* fallocate (FALLOC_FL_ZERO_RANGE) beyond the end of a sparse file that ends
   in a hole */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int
main (void)
{
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("zr", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write (fd, "x", 1);
  fallocate (fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, 0, 1); /* sparse */
  ftruncate (fd, (1 << 20) + 100);
  int res = fallocate (fd, FALLOC_FL_ZERO_RANGE, 1 << 20, 50000);
  fstat (fd, &st);
  unlink ("zr");
  long want = (1 << 20) + 50000;
  printf ("%s: fallocate() = %d, st_size = %ld; expected 0 and %ld\n",
	  st.st_size == want ? "ok" : "BUG", res, (long) st.st_size, want);
  return 0;
}
