/* lseek() to a negative offset must fail; read() must not return memory that lies
   before the contents of the file. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const struct { off_t off; int whence; const char *name; } t[] = {
    { -48, SEEK_SET, "SEEK_SET" }, { -1000, SEEK_END, "SEEK_END" }, { -48, SEEK_CUR, "SEEK_CUR" } };
  for (int i = 0; i < 3; i++)
    {
      int fd = open ("/proc/version", O_RDONLY);
      unsigned char b[48];
      errno = 0;
      long long r = lseek (fd, t[i].off, t[i].whence);
      int e = errno;
      printf ("%s: lseek (fd, %lld, %s) returned %lld (%s), expected -1 (Invalid argument)\n",
	      r == -1 && e == EINVAL ? "ok" : "BUG", (long long) t[i].off, t[i].name, r, strerror (e));
      ssize_t n = read (fd, b, sizeof b);
      if (r != -1 && n > 0)
	{
	  printf ("    then read() returned %zd bytes from before the buffer:", n);
	  for (int k = 0; k < n; k++)
	    printf (" %02x", b[k]);
	  puts ("");
	}
      close (fd);
    }
  return 0;
}
