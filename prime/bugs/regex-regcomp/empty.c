/* Empty alternatives, which Cygwin accepted until version 3.4, and {0}.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "^(foo|)$", E, "foo", 0, 3);
  check (U, "^(|foo)bar$", E, "bar", 0, 3);
  check (U, "foo|", E, "foo", 0, 3);
  check (U, "", E, "foo", 0, 0);
  check (U, "a{0}", E, "b", 0, 0);
  check (U, "a\\{0\\}", 0, "b", 0, 0);
}
