/* wlog_record_write() doesn't notice that write() failed. */
#include "common.h"

int
main (void)
{
  setup ();
  int first = append (1, 10, 10);
  int second = append (2, 10, 10);
  printf ("offsets %d and %d\n", first, second);
  wlog_close (&wf);
  unlink (wf.w_file);
  strcpy (wf.w_file, "/dev/full");
  if (wlog_open (&wf, 0, 0600))
    return printf ("wlog_open: %s", Wlog_Error_String), 2;
  errno = 0;
  int ret = append (3, 10, 10);
  if (ret != -1)
    printf ("BUG: no space on the device, but wlog_record_write() returned %d, expected: -1 (errno %s)\n", ret, strerror (errno));
  else
    puts ("ok");
  return ret != -1;
}
