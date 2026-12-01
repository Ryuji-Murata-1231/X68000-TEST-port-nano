/* Exercise the actual catalog and locale selector on the host. GPL-3.0-or-later. */
#include "libintl.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void environment(const char *name, const char *value)
{
#ifdef _WIN32
    assert(_putenv_s(name, value ? value : "") == 0);
#else
    if (value) assert(setenv(name, value, 1) == 0);
    else assert(unsetenv(name) == 0);
#endif
}

static void select(const char *lang, const char *messages, const char *all,
                   const char *languages, int japanese)
{
    environment("LANG", lang);
    environment("LC_MESSAGES", messages);
    environment("LC_ALL", all);
    environment("LANGUAGE", languages);
    textdomain("nano");
    assert(!strcmp(gettext("Help"), japanese ? "\203\167\203\213\203\166" : "Help"));
}

int main(void)
{
    char result[80];
    select(NULL, NULL, NULL, NULL, 0);
    select("ja_JP", NULL, NULL, NULL, 1);
    select("ja_JP.SJIS", NULL, NULL, NULL, 1);
    select("ja_JP.CP932", NULL, NULL, NULL, 1);
    select("ja_JP.UTF-8", NULL, NULL, NULL, 1);
    select("ja", NULL, NULL, NULL, 1);
    select("jafoo", NULL, NULL, NULL, 0);
    select("en_US", "ja_JP", NULL, NULL, 1);
    select("ja_JP", "en_US", "ja_JP", NULL, 1);
    select("ja_JP", "ja_JP", "en_US", NULL, 0);
    select("ja_JP", NULL, NULL, "en:ja", 0);
    select("en_US", NULL, NULL, "de:ja:en", 1);
    select("en_US", NULL, NULL, "de:en:ja", 0);
    select("ja_JP", NULL, "C", "ja", 0);
    select("ja_JP", NULL, "POSIX", "ja", 0);
    select("C.UTF-8", NULL, NULL, "ja", 0);
    select(NULL, NULL, NULL, "ja", 0);
    select("ja_JP", "", "", "", 1);
    assert(!strcmp(gettext("Untranslated message"), "Untranslated message"));
    assert(!strcmp(gettext(""), ""));
    assert(!strcmp(gettext("Exit"), "\217\111\227\271"));
    /* Japanese uses the same translated form for zero, one, and many. */
    assert(!strcmp(ngettext("Read %zu line", "Read %zu lines", 0),
                   ngettext("Read %zu line", "Read %zu lines", 1)));
    snprintf(result, sizeof(result), ngettext("Read %zu line", "Read %zu lines", 25), (size_t)25);
    assert(!strcmp(result, "25 \215\163\202\360\223\307\202\335\215\236\202\335\202\334\202\265\202\275"));
    select("en_US", NULL, NULL, NULL, 0);
    assert(!strcmp(ngettext("line", "lines", 1), "line"));
    assert(!strcmp(ngettext("line", "lines", 0), "lines"));
    assert(!strcmp(ngettext("line", "lines", 2), "lines"));
    puts("PASS i18n: locale precedence, language lists, CP932, plural forms, fallback");
    return 0;
}
