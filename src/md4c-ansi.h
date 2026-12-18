/*
 * MD4C: Markdown parser for C
 * (http://github.com/unjs/md4c)
 *
 * Copyright (c) 2026 Pooya Parsa <pooya@pi0.io>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#ifndef MD4C_ANSI_H
#define MD4C_ANSI_H

#include "md4c.h"
#include <libfyaml/libfyaml-generic.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* Default parser flags for the ANSI renderer: the standard md4c extensions the
 * renderer knows how to display. (md4c has no MD_DIALECT_ALL, and its
 * MD_DIALECT_GITHUB pulls in footnotes/admonitions we don't render yet.) */
#define MD4C_ANSI_PARSER_FLAGS                                          \
    (MD_FLAG_PERMISSIVEAUTOLINKS | MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH | \
     MD_FLAG_TASKLISTS | MD_FLAG_LATEXMATHSPANS | MD_FLAG_WIKILINKS |    \
     MD_FLAG_UNDERLINE)

/* If set, debug output from md_parse() is sent to stderr. */
#define MD_ANSI_FLAG_DEBUG 0x0001
#define MD_ANSI_FLAG_SKIP_UTF8_BOM 0x0002
#define MD_ANSI_FLAG_NO_COLOR 0x0004
#define MD_ANSI_FLAG_CODE_META 0x0008
#define MD_ANSI_FLAG_SHOW_URLS 0x0010
/* Size tables to their content (grow up to the width, then shrink to fit)
 * instead of always expanding columns to fill the full width. */
#define MD_ANSI_FLAG_TABLE_FIT_CONTENT 0x0020
#define MD_ANSI_FLAG_HEAL 0x0100
/* Passthrough of ANSI escape sequences embedded in the input text. With neither
 * bit set (the default) they are stripped; KEEP passes them through unchanged;
 * SAFE passes only SGR (colour/attribute) sequences and strips the rest (cursor
 * moves, screen clears, OSC, ...). KEEP takes precedence if both are set. */
#define MD_ANSI_FLAG_SGR_KEEP 0x0200
#define MD_ANSI_FLAG_SGR_SAFE 0x0400
/* Render the whole document as a "card": every line is padded to the full width
 * with the theme background (like the fenced-code bubble, but document-wide). */
#define MD_ANSI_FLAG_REVERSE 0x0800
/* Suppress the footer rule of a fenced code block that is the last block of the
 * document and was closed at end-of-input rather than by a real closing fence.
 * Used by the streaming layer for non-final renders: while a code block is still
 * being received its bottom decoration would otherwise flap around (and garble
 * once the render reaches the terminal's bottom row). The footer is drawn only
 * at finish, when the block is truly closed. */
#define MD_ANSI_FLAG_STREAM_OPEN_CODE 0x1000
/* UI Markdown: act on the fy-* tags (layout, clickable regions, roles and
 * glyphs). Without it the tags are raw HTML and render as nothing. */
#define MD_ANSI_FLAG_UI 0x2000
/* Keep the vfill and scroll row markers in the output for md_ui_vertical(). */
#define MD_ANSI_FLAG_UI_ROWS 0x4000
/* With MD_ANSI_FLAG_TABLE_FIT_CONTENT, a table narrower than the width stands
 * in the middle of the room it leaves, or at its right. RIGHT wins over
 * CENTER. */
#define MD_ANSI_FLAG_TABLE_CENTER 0x8000
#define MD_ANSI_FLAG_TABLE_RIGHT 0x10000
/* Mark the rows of a fenced block with zero-width OSC 7733 marks: "fence" at
 * the start of its header row, "/fence" at the start of the row after its
 * footer (see FYMD_RF_ROW_MARKS). */
#define MD_ANSI_FLAG_ROW_MARKS 0x20000

/* Presentation flags for md_ansi_fenced_styled(). */
#define MD_ANSI_FENCE_STYLE     0x01
#define MD_ANSI_FENCE_HIGHLIGHT 0x02

    /* Render Markdown into ANSI terminal output.
     *
     * Produces text with ANSI escape codes for terminal display (bold, italic,
     * colors, etc.).
     *
     * Params input and input_size specify the Markdown input.
     * Callback process_output() gets called with chunks of ANSI output.
     * Param userdata is just propagated back to process_output() callback.
     * Param parser_flags are flags from md4c.h propagated to md_parse().
     * Param renderer_flags is bitmask of MD_ANSI_FLAG_xxxx.
     *
     * Returns -1 on error (if md_parse() fails.)
     * Returns 0 on success.
     */
    int md_ansi(const MD_CHAR *input, MD_SIZE input_size,
                void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                void *userdata, unsigned parser_flags, unsigned renderer_flags);

/* Table width modes for md_ansi_ex(). */
#define MD_ANSI_WIDTH_AUTO (-1) /* detect from $COLUMNS / terminal, else 80 */
#define MD_ANSI_WIDTH_INF 0     /* unlimited: size tables to content, no wrap */

    /* Like md_ansi(), but with an explicit table layout width.
     *
     * Param width controls table fit-to-width:
     *   > 0                  use this fixed width (columns).
     *   MD_ANSI_WIDTH_INF(0) unlimited width: tables are sized to content and
     *                        never shrunk/truncated.
     *   MD_ANSI_WIDTH_AUTO   auto-detect from $COLUMNS or the terminal
     *                        (falls back to 80).
     *
     * md_ansi() is equivalent to md_ansi_ex() with width = MD_ANSI_WIDTH_AUTO.
     */
    int md_ansi_ex(const MD_CHAR *input, MD_SIZE input_size,
                   void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                   void *userdata, unsigned parser_flags, unsigned renderer_flags,
                   int width);

    /* As md_ansi_ex(), but using an explicit styling context. Pass NULL to use
     * the built-in default style (built and freed for the call). Callers that
     * render repeatedly (e.g. the streaming front-end) should build one
     * MD_ANSI_STYLE and pass it here to avoid re-parsing the config each time. */
    struct MD_ANSI_STYLE;
    struct fyts_ctx;
    typedef const char *(*MD_ANSI_MARGIN_FN)(void *userdata, size_t row);
    int md_ansi_ex_styled(const MD_CHAR *input, MD_SIZE input_size,
                          void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                          void *userdata, unsigned parser_flags, unsigned renderer_flags,
                          int width, const struct MD_ANSI_STYLE *style,
			  size_t *output_rows);
    int md_ansi_ex_styled_ctx(const MD_CHAR *input, MD_SIZE input_size,
                          void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                          void *userdata, unsigned parser_flags, unsigned renderer_flags,
                          int width, const struct MD_ANSI_STYLE *style,
                          struct fyts_ctx **fyts_ctx,
			  size_t *output_rows);
    int md_ansi_ex_styled_margins(const MD_CHAR *input, MD_SIZE input_size,
                          void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                          void *userdata, unsigned parser_flags, unsigned renderer_flags,
                          int width, const struct MD_ANSI_STYLE *style,
                          MD_ANSI_MARGIN_FN margin_fn, void *margin_userdata,
			  size_t *output_rows);
    /* As md_ansi_ex_styled_margins(), but with a retained libfyts context.
     * A caller that renders repeatedly must pass one, so that the compiled
     * highlight query survives instead of being rebuilt for every fenced
     * block of every render. */
    int md_ansi_ex_styled_margins_ctx(const MD_CHAR *input, MD_SIZE input_size,
                          void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                          void *userdata, unsigned parser_flags, unsigned renderer_flags,
                          int width, const struct MD_ANSI_STYLE *style,
                          MD_ANSI_MARGIN_FN margin_fn, void *margin_userdata,
                          struct fyts_ctx **fyts_ctx, size_t *output_rows);
    /* As md_ansi_ex_styled_margins_ctx(), collecting the clickable regions of
     * a MD_ANSI_FLAG_UI render into @ui (NULL collects none). */
    struct MD_ANSI_UI;
    int md_ansi_ex_styled_ui(const MD_CHAR *input, MD_SIZE input_size,
                          void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                          void *userdata, unsigned parser_flags, unsigned renderer_flags,
                          int width, const struct MD_ANSI_STYLE *style,
                          MD_ANSI_MARGIN_FN margin_fn, void *margin_userdata,
                          struct fyts_ctx **fyts_ctx, size_t *output_rows,
                          struct MD_ANSI_UI *ui);

    /* Render raw text through the fenced-code pipeline without Markdown
     * parsing. STYLE enables the existing rules/margin/plain-code styling;
     * HIGHLIGHT requests libfyts highlighting when language is supported. */
    int md_ansi_fenced_styled(const MD_CHAR *input, MD_SIZE input_size,
                              const char *language, fy_generic template_vars,
                              size_t lines, size_t plain_lines,
                              size_t hidden_lines,
                              unsigned fence_flags,
                              void (*process_output)(const MD_CHAR *, MD_SIZE, void *),
                              void *userdata, unsigned renderer_flags, int width,
                              const struct MD_ANSI_STYLE *style,
                              struct fyts_ctx **fyts_ctx);

    /* Resolve the auto layout width: from $COLUMNS, then the terminal
     * (TIOCGWINSZ), else 80. This is what MD_ANSI_WIDTH_AUTO uses internally;
     * exposed so callers (e.g. the streaming front-end) can pin a concrete
     * width once instead of re-detecting it per render. */
    int md_ansi_detect_width(void);

#ifdef __cplusplus
} /* extern "C" { */
#endif

#endif /* MD4C_ANSI_H */
