/* acl_equiv_mode() must return 1 for an ACL that the mode can't express, and
   still set the mode.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_from_text ("u::rwx,u:1000:rwx,g::r-x,m::rwx,o::r-x");
  mode_t m = 0;
  errno = 0;
  int r = acl_equiv_mode (a, &m);
  printf ("%s: acl_equiv_mode() %d, mode %o, %s, expected 1, 775, no error\n", r == 1 && m == 0775 ? "ok" : "BUG", r, m, r < 0 ? strerror (errno) : "no error");
  return 0;
}
