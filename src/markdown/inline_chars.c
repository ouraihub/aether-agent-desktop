#include "inline_private.h"

#include <string.h>

bool aether_md_unicode_punct(uint32_t cp)
{
    static const uint32_t ranges[][2] = {
#include "inline_unicode.inc"
    };
    size_t lo = 0, hi = sizeof(ranges) / sizeof(ranges[0]);
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (cp > ranges[mid][1]) {
            lo = mid + 1;
        } else if (cp < ranges[mid][0]) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

static bool blank(char ch)
{
    return ch == ' ' || ch == '\t';
}

size_t aether_md_prose_start(const char *s, size_t first, size_t last)
{
    size_t at = first;
    while (at < last && blank(s[at])) {
        ++at;
    }
    if (at - first >= 4 || (at > first && memchr(s + first, '\t', at - first))) {
        return last;
    }
    while (at + 1 < last && s[at] == '>' && blank(s[at + 1])) {
        at += 2;
    }
    size_t end = at;
    while (end < last && s[end] == '#' && end - at < 6) {
        ++end;
    }
    if (end > at && end < last && blank(s[end])) {
        return end + 1;
    }
    if (at + 1 < last && strchr("-*+", s[at]) && blank(s[at + 1])) {
        at += 2;
    } else {
        end = at;
        while (end < last && s[end] >= '0' && s[end] <= '9' && end - at < 9) {
            ++end;
        }
        if (end > at && end + 1 < last && strchr(".)", s[end]) && blank(s[end + 1])) {
            at = end + 2;
        }
    }
    if (last - at >= 4 && s[at] == '[' && strchr(" xX", s[at + 1]) &&
        s[at + 2] == ']' && blank(s[at + 3])) {
        at += 4;
    }
    return at;
}
