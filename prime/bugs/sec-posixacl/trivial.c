/* acl_is_trivial_np() returns 0, but doesn't store a result, if the ACL isn't
   valid, e.g. if it is empty or has no mask yet.  acl_get_fd_np() takes any type.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_from_text ("u::rwx,u:1000:rwx,g::r-x,o::r-x");
  for (int i = 0; i < 2; ++i)
    {
      int trivial = -77;
      int r = acl_is_trivial_np (i ? acl_init (0) : a, &trivial);
      printf ("%s: acl_is_trivial_np() of %s returns %d, *trivialp is %s, expected 0 or -1 with errno\n",
	      r == 0 && trivial == -77 ? "BUG" : "ok", i ? "an empty ACL" : "an ACL with user:1000 and no mask", r, trivial == -77 ? "unchanged" : "set");
    }
  errno = 0;
  acl_t b = acl_get_fd_np (open (".", O_RDONLY), 99);
  printf ("%s: acl_get_fd_np (fd, 99): %s, expected Invalid argument\n", b ? "BUG" : "ok", b ? "an ACL" : strerror (errno));
  return 0;
}
