/* English/Japanese message selection for Human68k. GPL-3.0-or-later. */
#include "libintl.h"
#include <stdlib.h>
#include <string.h>

struct translation { const char *id, *text; };
#include "ja_messages.h"
static int japanese = -1;

static const char *setting(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? value : NULL;
}

/* Recognize a language prefix with an optional territory/codeset/modifier. */
static int language_is(const char *value, size_t length, const char *language)
{
    size_t n = strlen(language);
    return length >= n && !memcmp(value, language, n) &&
           (length == n || value[n] == '_' || value[n] == '.' || value[n] == '@');
}

static void select_language(void)
{
    const char *locale = setting("LC_ALL");
    const char *list;
    if (!locale) locale = setting("LC_MESSAGES");
    if (!locale) locale = setting("LANG");
    japanese = 0;
    /* As in gettext, LANGUAGE does not override the C/POSIX locale.
       Read the environment ourselves: Newlib lacks a Japanese locale. */
    if (!locale || language_is(locale, strlen(locale), "C") ||
                   language_is(locale, strlen(locale), "POSIX")) return;
    list = setting("LANGUAGE");
    if (!list) list = locale;
    while (*list) {
        const char *end = strchr(list, ':');
        size_t length = end ? (size_t)(end - list) : strlen(list);
        if (language_is(list, length, "ja")) { japanese = 1; return; }
        if (language_is(list, length, "en") ||
            language_is(list, length, "C") || language_is(list, length, "POSIX")) return;
        if (!end) return;
        list = end + 1;
    }
}

char *x68_textdomain(const char *domain)
{
    (void)domain;
    select_language();
    return "nano";
}

char *x68_bindtextdomain(const char *domain, const char *directory)
{
    (void)domain;
    (void)directory;
    return "."; /* The catalog is linked into nano.x. */
}

char *x68_gettext(const char *message)
{
    size_t low = 0, high = sizeof(ja_messages) / sizeof(ja_messages[0]);
    if (japanese < 0) select_language();
    if (!japanese) return (char *)message;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        int order = strcmp(message, ja_messages[middle].id);
        if (!order) return (char *)ja_messages[middle].text;
        if (order < 0) high = middle;
        else low = middle + 1;
    }
    return (char *)message;
}

char *x68_ngettext(const char *singular, const char *plural, unsigned long count)
{
    char *translated = x68_gettext(singular);
    /* Japanese has one plural form, independent of count. */
    if (japanese && strcmp(translated, singular)) return translated;
    return (char *)(count == 1 ? singular : plural);
}
