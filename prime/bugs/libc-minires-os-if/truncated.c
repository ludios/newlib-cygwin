/* If the answer doesn't fit, res_query() must return at least the size of the buffer, so that the caller notices. */
#include "fake.h"
static uc *answer (struct query *q, uc *p) { q->m[7] = 1; return put_rr (p, NULL, 33, 60, "\0\1\0\2\0\120\4mail\7example\3org", 24); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  uc full[512], b[512]; int n = res_query ("www.test", 1, 33, full, sizeof full), bad = 0;
  for (int size = 30; size <= n; size++)
    {
      int r = res_query ("www.test", 1, 33, b, size);
      if (r >= 0 && r < size && (r != n || memcmp (b, full, n)))
	{
	  bad = 1; printf ("BUG: res_query() with a buffer of %d bytes returned %d, but the answer has %d bytes and is cut off: ", size, r, n);
	  print_bytes (b + n - 18, size - n + 18); printf ("; expected: %d or more\n", size);
	}
    }
  if (!bad) printf ("ok: res_query() returned the size of the buffer or more when the answer didn't fit\n");
  stop_server ();
}
