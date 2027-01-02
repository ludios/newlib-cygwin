/* acl_check() must tell which entry is wrong, and refuse an empty ACL.  */
#include <stdio.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_from_text ("u::rwx,u:1000:r-x,u:1001:r-x,u:1001:r--,g::r-x,m::rwx,o::r-x");
  int last = -99, r = acl_check (a, &last);
  /* The duplicates are entries 2 and 3.  */
  printf ("%s: acl_check() %d (%s), last %d, expected %d, 2 or 3\n", last == 2 || last == 3 ? "ok" : "BUG", r, acl_error (r), last, ACL_DUPLICATE_ERROR);
  a = acl_init (0);
  r = acl_check (a, &last);
  printf ("%s: acl_check() of an empty ACL: %d, acl_valid() %d, expected %d, -1\n", r == ACL_MISS_ERROR ? "ok" : "BUG", r, acl_valid (a), ACL_MISS_ERROR);
  return 0;
}
