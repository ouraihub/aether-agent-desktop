#include "aether/markdown/inline.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } \
} while (0)

static void display(const char *source, const char *visible, unsigned style)
{
    AetherMdInline *m = aether_md_inline_parse(source);
    CHECK(m);
    size_t n = 0;
    for (size_t i = 0; source[i]; ++i) {
        unsigned styles;
        if (aether_md_inline_glyph(m, i, &styles)) {
            CHECK(visible[n] && visible[n++] == source[i]);
            CHECK(styles == style);
        }
    }
    CHECK(!visible[n]);
    aether_md_inline_free(m);
}

static void edit(const char *source, size_t first, size_t last,
                 AetherMdStyle style, const char *expected)
{
    AetherMdInline *m = aether_md_inline_parse(source);
    CHECK(m);
    char replacement[256], actual[256];
    AetherMdEdit plan;
    CHECK(aether_md_inline_edit(m, first, last, style,
                                replacement, sizeof(replacement), &plan));
    size_t length = strlen(source);
    int n = snprintf(actual, sizeof(actual), "%.*s%s%s", (int)plan.first,
                     source, replacement, source + plan.last);
    CHECK(n >= 0 && (size_t)n < sizeof(actual) && plan.last <= length);
    if (strcmp(actual, expected)) {
        fprintf(stderr, "source: [%s] actual: [%s] expected: [%s]\n",
                source, actual, expected);
        exit(1);
    }
    CHECK(plan.selection_first < plan.selection_last);
    CHECK(plan.selection_last <= strlen(replacement));
    aether_md_inline_free(m);
}

static void unavailable(const char *source, size_t first, size_t last,
                        AetherMdStyle style)
{
    AetherMdInline *m = aether_md_inline_parse(source);
    CHECK(m);
    AetherMdEdit plan;
    char replacement[256];
    CHECK(!aether_md_inline_edit(m, first, last, style,
                                 replacement, sizeof(replacement), &plan));
    aether_md_inline_free(m);
}

int main(void)
{
    display("***文字***", "文字", AETHER_MD_BOLD | AETHER_MD_ITALIC);
    display("<u>~~==***Hi***==~~</u>", "Hi", AETHER_MD_BOLD | AETHER_MD_ITALIC |
            AETHER_MD_UNDERLINE | AETHER_MD_STRIKE | AETHER_MD_HIGHLIGHT);
    display("`` **x** ` ``", "**x** `", AETHER_MD_CODE);
    display("**`x`**", "x", AETHER_MD_CODE | AETHER_MD_BOLD);
    display("\\*literal\\*", "*literal*", 0);
    display("a_b_c", "a_b_c", 0);
    display("```` a ``` b ````", "a ``` b", AETHER_MD_CODE);
    display("`a\\`", "a\\", AETHER_MD_CODE);
    display("`a ``", "`a ``", 0);
    display("``a` ``", "a` ", AETHER_MD_CODE);
    display("\\`unmatched``", "`unmatched``", 0);
    display("* word*", "* word*", 0);
    display("~x~", "x", AETHER_MD_STRIKE);
    display("中_文_字", "中_文_字", 0);
    display("_（文）_", "（文）", AETHER_MD_ITALIC);
    edit("文字", 0, 6, AETHER_MD_BOLD, "**文字**");
    edit("**文字**", 2, 8, AETHER_MD_ITALIC, "***文字***");
    edit("***文字***", 3, 9, AETHER_MD_BOLD, "*文字*");
    edit("***文字***", 3, 9, AETHER_MD_ITALIC, "**文字**");
    edit("**文字**", 2, 8, AETHER_MD_UNDERLINE, "**<u>文字</u>**");
    edit("~~**x**~~", 4, 5, AETHER_MD_HIGHLIGHT, "~~**==x==**~~");
    edit("**a** + **b**", 0, 13, AETHER_MD_BOLD, "****a** + **b****");
    edit("**a** + **b**", 0, 13, AETHER_MD_CLEAR, "a + b");
    edit("`**x**`", 1, 6, AETHER_MD_CLEAR, "\\*\\*x\\*\\*");
    edit("a`b", 0, 3, AETHER_MD_CODE, "``a`b``");
    edit("`a", 0, 2, AETHER_MD_CODE, "`` `a ``");
    edit("**aa bb**", 5, 7, AETHER_MD_ITALIC, "**aa *bb***");
    edit("***x***", 0, 7, AETHER_MD_HIGHLIGHT, "==***x***==");
    edit("\\*", 1, 2, AETHER_MD_CODE, "`*`");
    unavailable("`abc`", 2, 3, AETHER_MD_BOLD);
    unavailable("**abc**", 2, 5, AETHER_MD_CODE);
    unavailable("**abc**", 3, 4, AETHER_MD_BOLD);
    unavailable("a\nb", 0, 3, AETHER_MD_BOLD);
    unavailable("```\ncode\n```", 4, 8, AETHER_MD_BOLD);
    unavailable("[label](https://a_b)", 9, 14, AETHER_MD_ITALIC);
    unavailable("中", 1, 3, AETHER_MD_BOLD);
    return 0;
}
