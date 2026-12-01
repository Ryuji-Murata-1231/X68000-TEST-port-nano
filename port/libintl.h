/* Nano's gettext interface, backed by an embedded CP932 Japanese catalog.
 * This is a Human68k-specific subset, not a general libintl. GPL-3.0-or-later. */
#ifndef X68_NANO_LIBINTL_H
#define X68_NANO_LIBINTL_H
#define gettext x68_gettext
#define ngettext x68_ngettext
#define textdomain x68_textdomain
#define bindtextdomain x68_bindtextdomain
char *x68_gettext(const char *message);
char *x68_ngettext(const char *singular, const char *plural, unsigned long count);
char *x68_textdomain(const char *domain);
char *x68_bindtextdomain(const char *domain, const char *directory);
#endif
