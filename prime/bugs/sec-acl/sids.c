/* set_posix_access() keeps pointers to the SIDs in the cache of accounts. If
   it looks up more than ten new accounts, the cache moves, and the pointers
   point to freed memory. Shows the bug only with a DLL whose _cfree()
   overwrites the memory. */
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <cygwin/acl.h>

int main ()
{
  static const int gids[] = { 4, 11, 18, 544, 545, 546, 547, 551, 552, 555, 556, 558, 559, 562, 568, 569, 573, 578, 579, 580 };
  aclent_t a[100], b[100];
  int n = 0, m, diff = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("sids.f");
  close (open ("sids.f", O_CREAT | O_RDWR, 0644));
  a[n++] = (aclent_t) { USER_OBJ, getuid (), 6 };
  a[n++] = (aclent_t) { GROUP_OBJ, getgid (), 4 };
  for (int i = 0; i < 20; ++i)
    a[n++] = (aclent_t) { GROUP, gids[i], 4 };
  a[n++] = (aclent_t) { CLASS_OBJ, -1, 4 };
  a[n++] = (aclent_t) { OTHER_OBJ, -1, 4 };
  errno = 0;
  int r = acl ("sids.f", SETACL, n, a);
  printf ("SETACL returned %d, errno %d\n", r, errno);
  m = acl ("sids.f", GETACL, 100, b);
  for (int i = 0; i < n && i < m; ++i)
    diff += a[i].a_type != b[i].a_type || a[i].a_id != b[i].a_id || a[i].a_perm != b[i].a_perm;
  printf ("%s: set %d entries, got %d, %d differ (expected: 0)\n", r || n != m || diff ? "BUG" : "ok", n, m, diff);
  unlink ("sids.f");
  return 0;
}
