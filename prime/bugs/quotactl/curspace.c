/* dqb_curspace counts bytes on Linux, but KB here.  ADMIN=1 */
#include "vhd.h"

int
main (void)
{
  struct dqblk q = { 0 };
  vhd_create ();
  quota (Q_QUOTAON, QFMT_VFS_V1, NULL);
  long long n = vhd_write ("file", 10 << 20);
  if (quota (Q_GETQUOTA, getuid (), &q))
    return 2;
  long long cur = q.dqb_curspace;
  printf ("%s: wrote a file of %lld bytes, dqb_curspace is %lld, expected at least %lld\n",
	  cur >= n ? "ok" : "BUG", n, cur, n);
  return 0;
}
