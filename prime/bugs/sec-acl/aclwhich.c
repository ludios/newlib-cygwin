/* aclcheck() has to tell the index of the duplicate entry. */
#include <stdio.h>
#include <cygwin/acl.h>

int main ()
{
  aclent_t a[] = { { USER_OBJ, -1, 7 }, { GROUP_OBJ, -1, 4 }, { USER, 1, 7 }, { USER, 2, 7 }, { USER, 1, 7 }, { CLASS_OBJ, -1, 7 }, { OTHER_OBJ, -1, 5 } };
  aclent_t b[] = { { USER_OBJ, -1, 7 }, { USER, 1, 7 }, { GROUP_OBJ, -1, 4 }, { 0, 0, 0 }, { CLASS_OBJ, -1, 7 }, { OTHER_OBJ, -1, 5 } };
  int w = -5, r;

  setvbuf (stdout, NULL, _IONBF, 0);
  r = aclcheck (a, 7, &w);
  printf ("%s: entry 4 is a duplicate of entry 2: aclcheck() returned %d, which %d (expected: %d, 4)\n", r == DUPLICATE_ERROR && w == 4 ? "ok" : "BUG", r, w, DUPLICATE_ERROR);
  r = aclcheck (b, 6, &w);
  printf ("%s: entry 3 has the invalid type 0: aclcheck() returned %d, which %d (expected: %d, 3)\n", r == ENTRY_ERROR && w == 3 ? "ok" : "BUG", r, w, ENTRY_ERROR);
  return 0;
}
