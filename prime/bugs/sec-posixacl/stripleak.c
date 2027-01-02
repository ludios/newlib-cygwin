/* acl_strip_np() leaks the copy of the ACL that it makes.  */
#include <stdio.h>
#include <malloc.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_from_text ("u::rwx,u:1000:rwx,g::r-x,m::rwx,o::r-x");
  acl_free (acl_strip_np (a, 1));
  struct mallinfo m = mallinfo ();
  for (int i = 0; i < 1000; ++i)
    acl_free (acl_strip_np (a, 1));
  long leak = (long) (mallinfo ().uordblks - m.uordblks) / 1000;
  printf ("%s: acl_strip_np() leaks %ld bytes per call, expected 0\n", leak >= 16 ? "BUG" : "ok", leak);
  return 0;
}
