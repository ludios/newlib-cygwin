/* acl(SETACL) with an id that Windows doesn't know says "Permission denied". */
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <cygwin/acl.h>

int main ()
{
  aclent_t a[] = { { USER_OBJ, getuid (), 6 }, { USER, 99999999, 4 }, { GROUP_OBJ, getgid (), 4 }, { CLASS_OBJ, -1, 4 }, { OTHER_OBJ, -1, 4 } };

  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("badid.f", O_CREAT | O_RDWR, 0644));
  errno = 0;
  int r = acl ("badid.f", SETACL, 5, a), e = errno;
  errno = 0;
  int r2 = chown ("badid.f", 99999999, -1);
  printf ("%s: acl(SETACL) for uid 99999999 returned %d, errno %d (expected: -1, errno %d, as chown(): %d, errno %d)\n", r == -1 && e == EACCES ? "BUG" : "ok", r, e, EINVAL, r2, errno);
  unlink ("badid.f");
  return 0;
}
