/* A backslash before an ordinary letter.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "\\d", E, "d", 0, 1);
  check (U, "C:\\home", E, "C:home", 0, 6);
  check (U, "a\\nb", 0, "anb", 0, 3);
}
