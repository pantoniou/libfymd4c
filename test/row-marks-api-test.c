/*
 * FYMD_RF_ROW_MARKS: a fenced block carries a "fence" mark first on its header
 * row and a "/fence" mark first on the row after its footer, and nothing
 * carries a mark without the flag.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libfymd4c.h>

#define FENCE  "\033]7733;fence;python;h\007"
#define FENCE_C "\033]7733;fence;c;h\007"
#define ENDF   "\033]7733;/fence;f\007"

static char *
render(const char *md, unsigned int flags, size_t *len)
{
    struct fymd_renderer_cfg cfg;
    struct fymd_renderer *r;
    char *out;

    memset(&cfg, 0, sizeof(cfg));
    cfg.flags = FYMD_RF_NO_COLOR | flags;
    cfg.width = 40;
    r = fymd_renderer_create(&cfg);
    if(r == NULL)
        return NULL;
    out = fymd_render_to_string(r, md, strlen(md));
    *len = out ? strlen(out) : 0;
    fymd_renderer_destroy(r);
    return out;
}

/* How many times @needle stands in @s, and whether each stands at the start
 * of a row. */
static int
count(const char *s, const char *needle, int *at_row_start)
{
    size_t n = strlen(needle);
    int c = 0;
    const char *p = s;

    *at_row_start = 1;
    while((p = strstr(p, needle)) != NULL) {
        if(p != s && p[-1] != '\n')
            *at_row_start = 0;
        c++;
        p += n;
    }
    return c;
}

int
main(void)
{
    static const char md[] =
        "text\n\n```python\nx = 1\n```\n\nafter\n\n```c\nint y;\n```\n";
    char *with, *without;
    size_t wl = 0, nl = 0;
    int failed = 0, start;

    with = render(md, FYMD_RF_ROW_MARKS, &wl);
    without = render(md, 0, &nl);
    if(with == NULL || without == NULL)
        return 1;

    if(strstr(without, "\033]7733") != NULL) {
        fprintf(stderr, "marks without the flag\n");
        failed = 1;
    }
    if(count(with, FENCE, &start) != 1 || !start) {
        fprintf(stderr, "no python fence mark at a row start:\n%s\n", with);
        failed = 1;
    }
    if(count(with, FENCE_C, &start) != 1 || !start) {
        fprintf(stderr, "no c fence mark at a row start\n");
        failed = 1;
    }
    if(count(with, ENDF, &start) != 2 || !start) {
        fprintf(stderr, "no end marks at row starts:\n%s\n", with);
        failed = 1;
    }
    /* The marks take no column: the text is the same with them stripped. */
    {
        char *a = malloc(wl + 1), *b = a;
        const char *p = with;

        while(*p) {
            if(!strncmp(p, "\033]7733;", 7)) {
                while(*p && *p != '\007')
                    p++;
                if(*p)
                    p++;
                continue;
            }
            *b++ = *p++;
        }
        *b = '\0';
        if(strcmp(a, without) != 0) {
            fprintf(stderr, "text differs once the marks are stripped\n");
            failed = 1;
        }
        free(a);
    }
    fymd_free(with);
    fymd_free(without);
    return failed;
}
