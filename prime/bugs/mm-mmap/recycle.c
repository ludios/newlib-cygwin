/* Memory from mmap() and calloc() contains old data. */
#include "common.h"

int
main ()
{
  setup ();
  char *p = map (NULL, 32 * page, RW, ANON, -1, 0);
  memset (p, 'x', 32 * page);
  munmap (p + 16 * page, 16 * page);

  char *c = calloc (1, 8 * page);
  printf ("%s: calloc() returned memory with 0x%x in it, expected 0\n",
	  c[0] ? "BUG" : "ok", c[0]);
  free (c);

  char *q = map (NULL, page, RW, ANON, -1, 0);
  printf ("%s: new anonymous mapping contains 0x%x, expected 0\n",
	  q[page / 2] ? "BUG" : "ok", q[page / 2]);

  q = map (p, page, RW, ANON | MAP_FIXED, -1, 0);
  printf ("%s: new anonymous mapping with MAP_FIXED contains 0x%x, "
	  "expected 0\n", q[0] ? "BUG" : "ok", q[0]);

  /* Shared memory. The child still has all of it. */
  char *s = map (NULL, 4 * page, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  int to_child[2], to_parent[2];
  char byte;
  pipe (to_child);
  pipe (to_parent);
  if (fork () == 0)
    {
      read (to_child[0], &byte, 1);
      strcpy (s + 2 * page, "child's");
      write (to_parent[1], "", 1);
      _exit (0);
    }
  munmap (s + 2 * page, 2 * page);
  char *t = map (NULL, 2 * page, RW, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  strcpy (t, "parent's");
  write (to_child[1], "", 1);
  read (to_parent[0], &byte, 1);
  printf ("%s: the parent's new shared mapping contains \"%s\", "
	  "expected \"parent's\"\n", strcmp (t, "parent's") ? "BUG" : "ok", t);
  wait (NULL);
}
