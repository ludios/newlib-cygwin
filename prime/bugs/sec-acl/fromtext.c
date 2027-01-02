/* acl_from_text() refuses texts that acl(5) on Linux, and the POSIX.1e draft
   allow. */
#include <stdio.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  const char *t[] = {
    "user::rwx,group::r-x,other::r--",
    "u::rwx\ng::r-x\no::r--\n",
    "u::rwx,g::rx,o::r",
    "u::rwx, g::r-x, o::r--",
    "user::rwx  # owner\ngroup::r-x\nother::r--\n",
  };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 5; ++i)
    {
      mode_t m = 0;
      errno = 0;
      acl_t a = acl_from_text (t[i]);
      int e = errno;
      if (a)
	acl_equiv_mode (a, &m);
      printf ("%s: text %d: ", m == 0754 ? "ok" : "BUG", i);
      if (a)
	printf ("mode 0%o", m);
      else
	printf ("NULL, errno %d", e);
      puts (" (expected: mode 0754)");
    }
  return 0;
}
