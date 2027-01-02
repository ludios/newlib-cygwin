/* For a user who has nothing on the disk yet, Q_GETQUOTA says that the limit is
   0, not the default limit, which applies.  ADMIN=1 */
#include "vhd.h"

int
main (void)
{
  struct dqblk def = { 0 }, first = { 0 }, second = { 0 };
  vhd_create ();
  quota (Q_QUOTAON, QFMT_VFS_V1, NULL);
  def.dqb_bhardlimit = 20480;
  def.dqb_bsoftlimit = 10240;
  def.dqb_valid = QIF_BLIMITS;
  quota (Q_SETQUOTA, -1, &def);
  if (quota (Q_GETQUOTA, getuid (), &first))
    return 2;
  long long n = vhd_write ("file", 1 << 20);
  if (quota (Q_GETQUOTA, getuid (), &second))
    return 2;
  printf ("%s: default limits 20480/10240; the user's are %lld/%lld before the first file, and %lld/%lld after writing %lld bytes, expected 20480/10240 both times\n",
	  first.dqb_bhardlimit == 20480 ? "ok" : "BUG",
	  (long long) first.dqb_bhardlimit, (long long) first.dqb_bsoftlimit,
	  (long long) second.dqb_bhardlimit, (long long) second.dqb_bsoftlimit, n);
  return 0;
}
