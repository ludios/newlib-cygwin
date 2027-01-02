/* wlog_scan_backward() crashes if a record has 128 bytes or more: it reads the
   length from signed chars. */
#include "common.h"

static int calls, good;
static int
count (struct wlog_rec *r, long data)
{
  calls++;
  good += r->w_pathlen == data && r->w_offset == 7;
  return WLOG_CONTINUE_SCAN;
}

/* A log with one record with a path of LEN bytes */
static int
bad (int len)
{
  int st;
  setup ();
  append (7, len, 20);
  long size = lseek (wf.w_rfd, 0, SEEK_END);
  pid_t pid = fork ();
  if (!pid)
    {
      calls = good = 0;
      wlog_scan_backward (&wf, 0, count, len);
      _exit (calls == 1 && good == 1 ? 0 : 1);
    }
  waitpid (pid, &st, 0);
  wlog_close (&wf);
  unlink (wf.w_file);
  if (st)
    printf ("BUG: path of %d bytes (record of %ld): wlog_scan_backward() %s %d, expected: 1 correct record\n",
	    len, size - 2, WIFSIGNALED (st) ? "died of signal" : "returned wrong records, status",
	    WIFSIGNALED (st) ? WTERMSIG (st) : WEXITSTATUS (st));
  else
    printf ("fine with a path of %d bytes (record of %ld)\n", len, size - 2);
  return st != 0;
}

int
main (void)
{
  int b = bad (75);
  b |= bad (76);
  b |= bad (100);
  if (!b)
    puts ("ok");
  return b;
}
