/* \> or \b before a $.  */
#include "h.h"
int main (void)
{
  START;
  check ("C", "foo\\>$", E, "foo", 1, "0-3");
  check ("C", "^foo\\>$", 0, "foo", 1, "0-3");
  check (U, "\\bfoo\\b$", E, "a foo", 1, "2-5");
  check ("C", "foo\\>( |$)", E, "foo", 1, "0-3");
  check ("C", "\\b^foo", E, "foo", 1, "0-3");
}
