/* REG_ICASE and an inverted bracket expression with a range or class that has
   non-ASCII letters.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "[^а-я]", E | I, "Б", -1, -1);
  check (U, "[^а-я]", E | I, "б", -1, -1);
  check (U, "[^[:upper:]]", E | I, "é", -1, -1);
  check (U, "[^a-z]", E | I, "B", -1, -1);
}
