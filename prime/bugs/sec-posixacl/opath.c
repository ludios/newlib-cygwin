/* acl_set_fd(), acl_get_fd() and acl_extended_fd() accept O_PATH descriptors.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/acl.h>
#include <acl/libacl.h>

static void check (const char *what, int ok)
{
  printf ("%s: %s with an O_PATH descriptor: %s, expected Bad file descriptor\n", ok || errno != EBADF ? "BUG" : "ok", what, ok ? "success" : strerror (errno));
}
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("opath.f", O_CREAT | O_RDWR, 0644));
  int fd = open ("opath.f", O_PATH);
  check ("acl_set_fd()", !acl_set_fd (fd, acl_from_mode (0600)));
  check ("acl_get_fd()", !!acl_get_fd (fd));
  check ("acl_extended_fd()", acl_extended_fd (fd) >= 0);
  unlink ("opath.f");
  return 0;
}
