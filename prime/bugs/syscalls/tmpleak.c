/* open (O_TMPFILE), and so tmpfile(), leaks the name that it makes. */
#include <stdio.h>
#include <malloc.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 20; i++) fclose (tmpfile ());
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < 200; i++) fclose (tmpfile ());
  long grown = (long) mallinfo ().uordblks - (long) before;
  printf ("%s: 200 times tmpfile() and fclose() left %ld more bytes allocated, expected about 0\n", grown > 2000 ? "BUG" : "ok", grown);
  return 0;
}
