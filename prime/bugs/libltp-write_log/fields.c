/* The bit fields of struct wlog_rec_disk are too narrow for WLOG_MAX_PATH,
   WLOG_MAX_PATTERN and for pids of 131072 and more. */
#include "common.h"

static struct wlog_rec got;
static int
save (struct wlog_rec *r, long data)
{
  got = *r;
  return WLOG_CONTINUE_SCAN;
}

int
main (void)
{
  int b = 0;
  setup ();
  append (200000, WLOG_MAX_PATH, 10);
  wlog_scan_backward (&wf, 1, save, 0);
  if (got.w_pathlen != WLOG_MAX_PATH)
    b = printf ("BUG: a path of %d bytes came back with %d bytes\n", WLOG_MAX_PATH, got.w_pathlen);
  if (got.w_pid != 200000)
    b = printf ("BUG: pid 200000 came back as %d\n", got.w_pid);
  append (200000, 10, WLOG_MAX_PATTERN);
  wlog_scan_backward (&wf, 1, save, 0);
  if (got.w_patternlen != WLOG_MAX_PATTERN)
    b = printf ("BUG: a pattern of %d bytes came back with %d bytes\n", WLOG_MAX_PATTERN, got.w_patternlen);
  wlog_close (&wf);
  unlink (wf.w_file);
  if (!b)
    puts ("ok");
  return !!b;
}
