/* isatty() doesn't set errno to ENOTTY. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev/null", O_RDWR);
  errno = EBADF;	/* as after isatty() of a closed descriptor */
  int r = isatty (fd);
  printf ("%s: isatty (/dev/null) returned %d and %s, expected 0 and %s\n", r || errno != ENOTTY ? "BUG" : "ok", r, errno == EBADF ? "left errno alone" : strerror (errno), strerror (ENOTTY));
  return 0;
}
