/* endservent () and setservent () clear the struct that getservent () has
   returned.  Likewise for protocols.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netdb.h>

/* This is how 4.3BSD's getservbyname () worked.  */
static struct servent *
find_service (const char *name)
{
  struct servent *s;
  setservent (0);
  while ((s = getservent ()))
    if (!strcmp (s->s_name, name))
      break;
  endservent ();
  return s;
}

static struct protoent *
find_proto (const char *name)
{
  struct protoent *p;
  setprotoent (0);
  while ((p = getprotoent ()))
    if (!strcmp (p->p_name, name))
      break;
  endprotoent ();
  return p;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct servent *s = find_service ("telnet");
  printf ("%s service after endservent (): name %s, port %d, proto %s, aliases %s, expected: telnet, 23, tcp\n",
	  s->s_name && !strcmp (s->s_name, "telnet") ? "ok" : "BUG", s->s_name ?: "NULL", ntohs (s->s_port),
	  s->s_proto ?: "NULL", s->s_aliases ? "set" : "NULL");
  struct protoent *p = find_proto ("udp");
  printf ("%s protocol after endprotoent (): name %s, number %d, aliases %s, expected: udp, 17\n",
	  p->p_name && !strcmp (p->p_name, "udp") ? "ok" : "BUG", p->p_name ?: "NULL", p->p_proto,
	  p->p_aliases ? "set" : "NULL");
}
