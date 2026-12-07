/*
 * A row of a diff block is as wide as the render width, a marker column
 * included. The highlighted payload of an added or removed row once took the
 * whole width and the marker came on top, so long rows were a column wider
 * than the padded short ones.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libfymd4c.h>

#define WIDTH 40

/* The columns of @row without its SGR escapes; every glyph counts one. */
static size_t
visible_cols(const char *row, size_t len)
{
    size_t i, cols = 0;

    for(i = 0; i < len; i++) {
        if(row[i] == '\033' && i + 1 < len && row[i + 1] == '[') {
            i += 2;
            while(i < len && !(row[i] >= '@' && row[i] <= '~'))
                i++;
        } else if(((unsigned char) row[i] & 0xc0) != 0x80) {
            cols++;
        }
    }
    return cols;
}

int
main(void)
{
    static const char diff[] =
        "diff --git a/x.c b/x.c\n"
        "--- a/x.c\n"
        "+++ b/x.c\n"
        "@@ -1,2 +1,2 @@\n"
        "-int short_removed;\n"
        "+int short_added;\n"
        "-int a_removed_row_that_is_much_longer_than_the_width = 1;\n"
        "+int an_added_row_that_is_much_longer_than_the_width = 2;\n";
    struct fymd_renderer_cfg cfg;
    struct fymd_renderer *r;
    struct fymd_fenced_block_opts opts;
    char *out = NULL;
    size_t out_len = 0, start, i, cols, band = 0;
    int failed = 0;

    memset(&cfg, 0, sizeof(cfg));
    cfg.flags = FYMD_RF_DEFAULT;
    cfg.width = WIDTH;
    r = fymd_renderer_create(&cfg);
    if(r == NULL)
        return 1;
    memset(&opts, 0, sizeof(opts));
    opts.language = "diff";
    opts.flags = FYMD_FBF_DEFAULT;
    if(fymd_render_fenced_block(r, diff, sizeof(diff) - 1, &opts, &out,
                                &out_len) != 0) {
        fymd_renderer_destroy(r);
        return 1;
    }
    for(start = 0, i = 0; i < out_len; i++) {
        if(out[i] != '\n')
            continue;
        cols = visible_cols(out + start, i - start);
        if(cols > WIDTH) {
            fprintf(stderr, "row of %zu columns in a width of %d\n", cols,
                    WIDTH);
            failed = 1;
        }
        /* The rows of the changed lines are padded: they must agree. */
        if(memmem(out + start, i - start, "short_added", 11) != NULL ||
           memmem(out + start, i - start, "an_added_row", 12) != NULL) {
            if(band != 0 && cols != band) {
                fprintf(stderr, "added rows of %zu and %zu columns\n", band,
                        cols);
                failed = 1;
            }
            band = cols;
        }
        start = i + 1;
    }
    if(band == 0)
        failed = 1;
    fymd_free(out);
    fymd_renderer_destroy(r);
    if(failed)
        fprintf(stderr, "diff width test failed\n");
    return failed;
}
