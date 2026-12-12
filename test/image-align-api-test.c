/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <string.h>
#include <libfymd4c.h>

/* The image.align of a theme is read back; without it the image is left. */
int main(void)
{
    static const struct {
        const char *style;
        enum fymd_image_align want;
    } cases[] = {
        { "elements:\n  em: {on: \"\", off: \"\"}\n", FYMD_IMG_LEFT },
        { "image:\n  align: left\n", FYMD_IMG_LEFT },
        { "image:\n  align: center\n", FYMD_IMG_CENTER },
        { "image:\n  align: right\n", FYMD_IMG_RIGHT },
        { "image:\n  align: nonsense\n", FYMD_IMG_LEFT },
    };
    struct fymd_renderer_cfg cfg;
    struct fymd_renderer *r;
    size_t i;
    int failed = 0;

    for(i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        memset(&cfg, 0, sizeof(cfg));
        cfg.width = 80;
        cfg.style = cases[i].style;
        r = fymd_renderer_create(&cfg);
        if(r == NULL)
            return 1;
        if(fymd_renderer_get_image_align(r) != cases[i].want) {
            fprintf(stderr, "case %zu: got %d, want %d\n", i,
                    (int) fymd_renderer_get_image_align(r),
                    (int) cases[i].want);
            failed = 1;
        }
        fymd_renderer_destroy(r);
    }
    if(fymd_renderer_get_image_align(NULL) != FYMD_IMG_LEFT)
        failed = 1;
    return failed;
}
