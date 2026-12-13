#include <stddef.h>
#include <stdio.h>

static const wchar_t wide[] = L"Ä" "β" L"🍐";
static const unsigned short units[] = u"Äβ🍐";
static const unsigned int points[] = U"Äβ🍐";
static const unsigned char bytes[] = "\u00C4" "\u03b2" "\U0001F350" "\xc4";
_Static_assert(sizeof(wide) / sizeof(*wide) == 4, "wide characters");
_Static_assert(sizeof(points) / sizeof(*points) == 4, "Unicode scalar values");
_Static_assert(sizeof(units) / sizeof(*units) == 5, "surrogate pair");
_Static_assert(sizeof(bytes) == 10, "UTF-8 and a single numeric escape");
_Static_assert(L'Ä' == 196 && u'β' == 946 && U'🍐' == 0x1f350, "wide character constants");
_Static_assert(_Generic(U"x", unsigned int *: 1, default: 0), "char32_t literal");

int main(void)
{
    for (int i = 0; i < 4; ++i) printf("%x %x\n", (unsigned)wide[i], points[i]);
    for (int i = 0; i < 5; ++i) printf("%x ", units[i]);
    for (int i = 0; i < 10; ++i) printf("%x ", bytes[i]);
    printf("%d\n", '\xff');
}
