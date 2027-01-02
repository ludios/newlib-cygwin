/* \w doesn't match an underscore.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "\\w+", E, "foo_bar", 0, 7);
  check (U, "\\w*", 0, "foo_bar", 0, 7);
  check (U, "\\W", E, "foo_bar", -1, -1);
}
