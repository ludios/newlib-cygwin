/* A limit of 0 means "no limit" on Linux, but "no space at all" here.  ADMIN=1 */
#include "vhd.h"

int
main (void)
{
  struct dqblk q = { 0 };
  vhd_create ();
  quota (Q_QUOTAON, QFMT_VFS_V1, NULL);
  long long before = vhd_write ("before", 1 << 20);
  /* What "setquota -u USER 0 0 0 0 DEVICE" does on Linux to remove the limits. */
  q.dqb_valid = QIF_LIMITS;
  if (quota (Q_SETQUOTA, getuid (), &q))
    return 2;
  long long after = vhd_write ("after", 1 << 20);
  printf ("%s: wrote %lld bytes before, and %lld after setting both block limits to 0, expected 1048576 both times\n",
	  after == 1 << 20 ? "ok" : "BUG", before, after);
  memset (&q, 0, sizeof q);
  q.dqb_bhardlimit = q.dqb_bsoftlimit = -1;
  q.dqb_valid = QIF_BLIMITS;
  quota (Q_SETQUOTA, getuid (), &q);
  return 0;
}
