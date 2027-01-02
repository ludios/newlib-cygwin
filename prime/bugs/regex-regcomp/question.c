/* \? at the start of a basic regex: the match starts one character too late.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "-\\?[0-9]\\+", 0, "x = -5", 4, 6);
  check (U, "a\\?b", 0, "ab", 0, 2);
  check (U, "-\\{0,1\\}[0-9]\\+", 0, "x = -5", 4, 6);
  check (U, "-?[0-9]+", E, "x = -5", 4, 6);
}
