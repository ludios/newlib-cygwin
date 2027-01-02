/* REG_NOTEOL should only concern $.  */
#include "h.h"
int main (void)
{
  START;
  check_after ("C", "foo\\>", E, "foo", "", REG_NOTEOL, 1, "0-3");
  check_after ("C", "foo\\b", E, "foo", "", REG_NOTEOL, 1, "0-3");
}
