/* Ranges: the collating order decides whether they are valid, but code points
   decide what they match.  */
#include "re.h"
int main (void)
{
  START;
  check (U, "[+-.]", E, ",", 0, 1);
  check (U, "[+-/]", E, ".", 0, 1);
  check (U, "[<-[]", E, "=", 0, 1);
  check (U, "[a-Z]", E, "b", 0, 1);
  check (U, "[а-Я]", E, "б", 0, 2);
}
