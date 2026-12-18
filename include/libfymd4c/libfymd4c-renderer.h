/*
 * libfymd4c-renderer.h - opaque Markdown -> ANSI renderer
 *
 * Copyright (c) 2026 Pantelis Antoniou <pantelis.antoniou@konsulko.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef LIBFYMD4C_RENDERER_H
#define LIBFYMD4C_RENDERER_H

#include <stddef.h>

#include <libfyaml/libfyaml-generic.h>

#include "libfymd4c-util.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * libfymd4c renders Markdown into ANSI terminal output. A single opaque
 * fymd_renderer handle, built from a fymd_renderer_cfg, drives both:
 *
 *   - one-shot rendering of a whole document (fymd_render /
 *     fymd_render_to_string), and
 *   - progressive, self-healing streaming of a document that arrives in
 *     chunks (fymd_render_push / fymd_render_finish), suitable for live
 *     terminal output of an LLM's token stream.
 *
 * Fenced code blocks are syntax-highlighted (tree-sitter, via libfyts) when
 * the build supports it. Styling (colors, glyphs, light/dark background) is
 * driven by a YAML config carried in the cfg; pass NULL for the built-in
 * default theme.
 */

/* Opaque renderer handle. */
struct fymd_renderer;

/* Document background, for themes that ship light/dark variants. AUTO consults
 * $COLORFGBG and falls back to dark. */
enum fymd_background {
    FYMD_BG_AUTO = 0,
    FYMD_BG_DARK,
    FYMD_BG_LIGHT
};

/* Renderer behaviour flags (bitmask). */
enum fymd_cfg_flags {
    FYMD_RF_NO_COLOR     = FYMD_BIT(0), /* emit no SGR color sequences */
    FYMD_RF_SHOW_URLS    = FYMD_BIT(1), /* show link targets inline */
    FYMD_RF_TABLE_FIT    = FYMD_BIT(2), /* size tables to content, not to width */
    FYMD_RF_HEAL         = FYMD_BIT(3), /* close dangling markers in the active tail */
    FYMD_RF_REVERSE      = FYMD_BIT(4), /* render the whole document as a card
                                           (theme background filled to width) */
    FYMD_RF_NO_CODE_HL   = FYMD_BIT(5), /* disable fenced-code syntax highlighting */
    FYMD_RF_NO_DIFF      = FYMD_BIT(6), /* render ```diff blocks as plain code
                                           instead of a GitHub-like diff view */
    FYMD_RF_NO_DIFF_LINES = FYMD_BIT(7),/* no line-number gutter in diff blocks */
    FYMD_RF_NO_DIFF_HL   = FYMD_BIT(8), /* do not highlight diff content as the
                                           language of the patched file */
    FYMD_RF_CODE_MARKER  = FYMD_BIT(9), /* switch the styling's fenced-block
                                           first-row marker on for this render */
    FYMD_RF_NO_CODE_MARKER = FYMD_BIT(10), /* ... or off, whatever it configures */
    FYMD_RF_UI           = FYMD_BIT(11), /* UI Markdown: act on the fy-* tags */
    FYMD_RF_TABLE_CENTER = FYMD_BIT(12), /* with TABLE_FIT, a table narrower
                                           than the width stands in the middle */
    FYMD_RF_TABLE_RIGHT  = FYMD_BIT(13), /* ... or at the right; RIGHT wins */
    FYMD_RF_ROW_MARKS    = FYMD_BIT(14)  /* mark the rows of a fenced block, for
                                           a program that keeps the rendered
                                           rows and needs to find the block
                                           again (see below) */
};

/*
 * Row marks. With FYMD_RF_ROW_MARKS a fenced block carries two zero-width
 * marks, each an OSC sequence of the form ESC ] 7733 ; KIND [; ARG] BEL:
 *
 *   fence;LANG;H  first on the first row of the block; LANG is the language
 *                 of the info string, or empty; H is "h" when that row is a
 *                 header, "-" when the block has none
 *   /fence;F      first on the row after the block, where it ends. It belongs
 *                 to the row before it, the last of the block; F is "f" when
 *                 that row is a footer, "-" when the block has none
 *
 * A mark whose KIND starts with '/' ends what a mark of that KIND began; it is
 * written at the start of a row and belongs to the row before. The marks stay
 * in the text: a program that does not know them strips the sequences.
 * Whenever a block is drawn by a block renderer, or the footer of a stream's
 * open fence is deferred, the end mark is not written.
 */
#define FYMD_ROW_MARK_OSC "7733"


/* Sensible default flags: heal the in-progress tail. */
#define FYMD_RF_DEFAULT (FYMD_RF_HEAL)

/* Policy for ANSI escape sequences embedded in the input text (as opposed to
 * the SGR the renderer emits itself). Untrusted Markdown may smuggle escapes
 * that move the cursor or clear the screen, so the default is to strip them. */
enum fymd_sgr_input {
    FYMD_SGR_STRIP = 0, /* default: remove input escape sequences entirely */
    FYMD_SGR_KEEP,      /* pass input escape sequences through unchanged */
    FYMD_SGR_SAFE       /* keep only SGR (colour/attribute) sequences; strip the
                           rest (cursor moves, screen clears, OSC, ...) */
};

/* Table border override, applied on top of the selected theme's table.border. */
enum fymd_table_border {
    FYMD_TB_THEME = 0,  /* default: use the theme's table.border */
    FYMD_TB_GRID,       /* force grid borders */
    FYMD_TB_NONE        /* force borderless (no separators/vertical glyphs) */
};

/*
 * Where a program that draws images, which the renderer itself cannot, puts
 * one in the line that is left of it. The theme's image.align sets it.
 */
enum fymd_image_align {
    FYMD_IMG_LEFT = 0,
    FYMD_IMG_CENTER,
    FYMD_IMG_RIGHT
};

/* Resolved style pairs applications may reuse for surrounding UI chrome. */
enum fymd_style_element {
    FYMD_STYLE_HEADING = 0,
    FYMD_STYLE_STRONG,
    FYMD_STYLE_BLOCKQUOTE,
    FYMD_STYLE_RULE,
    FYMD_STYLE_REVERSE,
    FYMD_STYLE_INDICATOR_PENDING,
    FYMD_STYLE_INDICATOR_SUCCESS,
    FYMD_STYLE_INDICATOR_FAILURE
};

enum fymd_indicator_state {
    FYMD_INDICATOR_PENDING = 0,
    FYMD_INDICATOR_SUCCESS,
    FYMD_INDICATOR_FAILURE
};

/* Layout width sentinels (match the columns argument otherwise). */
#define FYMD_WIDTH_AUTO (-1) /* detect from $COLUMNS / terminal, else 80 */
#define FYMD_WIDTH_INF  0    /* unlimited: size tables to content, no wrap */

/* Renderer configuration. Pass NULL to fymd_renderer_create() for all
 * defaults. String fields are copied; the caller need not keep them alive. */
struct fymd_renderer_cfg {
    /* Styling source, highest precedence first. style_generic wins over
     * style_path, which wins over style, which wins over theme. */
    fy_generic style_generic;   /* a parsed libfyaml mapping (config schema), or
                                   leave zero-initialized / fy_invalid to skip */
    const char *style;          /* inline YAML config, NUL-terminated, or NULL */
    const char *style_path;     /* YAML config file path (overrides `style`) */
    const char *theme;          /* embedded theme name, or NULL for default */
    enum fymd_cfg_flags flags;  /* FYMD_RF_* bitmask */
    int width;                  /* FYMD_WIDTH_AUTO / FYMD_WIDTH_INF / columns */
    int max_active_lines;       /* >0: cap the progressive active region (rows) */
    unsigned parser_flags;      /* md4c MD_FLAG_*; 0 => renderer's default set */
    enum fymd_background background;
    enum fymd_sgr_input sgr_input; /* input-escape policy; default FYMD_SGR_STRIP */
    const char *code_theme;     /* libfyts styling name/path; NULL => theme default */
    const char *code_marker;    /* override the styling's first-row marker
                                   string (e.g. "\u23bf  "); NULL keeps it.
                                   Setting it also switches the marker on,
                                   unless FYMD_RF_NO_CODE_MARKER is given */
    enum fymd_table_border table_border; /* override theme table.border; default THEME */
    void *userdata;             /* opaque, propagated to fymd_renderer_get_cfg() */
};

/* Optional viewport applied after ANSI rendering. The limit is measured in
 * rendered terminal rows (so wrapping and blank rows count). */
enum fymd_line_limit_mode {
    FYMD_LLM_NONE = 0,
    FYMD_LLM_SCROLL,       /* retain the newest max_lines rows */
    FYMD_LLM_HEAD_TAIL     /* head rows, omission separator, tail rows */
};

enum fymd_line_split {
    FYMD_LLS_HEAD_COUNT = 0, /* head_lines is explicit; tail gets the remainder */
    FYMD_LLS_BALANCED        /* split max_lines - 1, extra row goes to the tail */
};

struct fymd_line_limit_opts {
    enum fymd_line_limit_mode mode;
    size_t max_lines;
    enum fymd_line_split split;
    size_t head_lines;          /* used only with FYMD_LLS_HEAD_COUNT */
    const char *separator_format; /* one %d; %% is accepted; NULL => default */
};

/* Raw fenced-block presentation flags. */
enum fymd_fenced_block_flags {
    FYMD_FBF_STYLE     = FYMD_BIT(0), /* rules, code margin and theme styling */
    FYMD_FBF_HIGHLIGHT = FYMD_BIT(1)  /* highlight a supported language */
};

#define FYMD_FBF_DEFAULT (FYMD_FBF_STYLE | FYMD_FBF_HIGHLIGHT)

struct fymd_fenced_block_opts {
    const char *language;              /* NUL-terminated; NULL/empty => plain */
    enum fymd_fenced_block_flags flags;
    fy_generic template_vars;          /* borrowed {key} substitution mapping;
                                        * renderer also supplies {lines},
                                        * {plain-lines}, and {hidden-lines} */
};

/* Progressive line-diff update produced by fymd_render_push().
 *
 * Apply to a virtual terminal as: move the cursor up `backtrack` lines, clear
 * to end of screen, then print `content`. `freeze` is informational: that many
 * lines at the top of the active region are now permanent. `content` points
 * into renderer-owned memory, valid only until the next call on the renderer. */
struct fymd_update {
    size_t backtrack;
    const char *content;
    size_t content_len;
    size_t freeze;
};

/* Optional two-cell document-margin override for a one-shot render. Called
 * before each physical output row is laid out, including wrapped continuation
 * rows. Return a borrowed SGR-capable string occupying exactly two terminal
 * cells, or NULL for the normal two-space margin. */
typedef const char *(*fymd_margin_fn)(void *userdata, size_t row);

/* Create a renderer. Pass NULL cfg for all defaults. Returns NULL on bad
 * config (e.g. unparseable style) or allocation failure. */
struct fymd_renderer *fymd_renderer_create(const struct fymd_renderer_cfg *cfg) FYMD_EXPORT;

/* Destroy a renderer and free everything it owns (including any live stream). */
void fymd_renderer_destroy(struct fymd_renderer *r) FYMD_EXPORT;

/* The configuration the renderer was created with (string fields are the
 * renderer's owned copies). Returns NULL if r is NULL. */
const struct fymd_renderer_cfg *fymd_renderer_get_cfg(struct fymd_renderer *r) FYMD_EXPORT;

/* Embedded theme catalogue. Names are static strings owned by the library. */
size_t fymd_theme_count(void) FYMD_EXPORT;
const char *fymd_theme_name(size_t index) FYMD_EXPORT;

/* Select an embedded theme. NULL/empty selects "default". This replaces any
 * inline/file style and is rejected after progressive streaming has begun. */
int fymd_renderer_set_theme(struct fymd_renderer *r, const char *name) FYMD_EXPORT;

/* Output of a block renderer: @len bytes of @data, rows separated by '\n'. */
typedef void (*fymd_block_emit_fn)(void *emit_ctx, const char *data, size_t len);

/* Facts about the render that a block renderer draws into. */
enum fymd_block_flags {
    FYMD_BF_NO_COLOR = FYMD_BIT(0)     /* the render has no colour */
};

/* Draw the body of a fenced block of a Markdown document. @lang is the
 * language of the info string, @text and @len the body, and @width the
 * columns a row may use (0 means unlimited). Emit the rows through @emit and
 * return 0, or return -1 to render the block as code; the output of a declined
 * call is discarded. The call is not progressive: it is made for a closed
 * fence only. It is never made for a diff block, for fymd_render_fenced(), or
 * for a fence that a stream has not closed yet, which renders as code until
 * it closes. */
typedef int (*fymd_block_render_fn)(void *userdata, const char *lang,
        const char *text, size_t len, int width, enum fymd_block_flags flags,
        fymd_block_emit_fn emit, void *emit_ctx);

/* Register @fn for fenced blocks whose language is exactly @lang (1 to 63
 * bytes; copied). A later call for the same language replaces the renderer and
 * a NULL @fn removes it. fymd_renderer_set_theme() keeps the renderers.
 * Rejected while a progressive stream exists. Returns 0 on success, -1
 * otherwise. */
int fymd_renderer_set_block_renderer(struct fymd_renderer *r, const char *lang,
        fymd_block_render_fn fn, void *userdata) FYMD_EXPORT;

struct fypal_ctx;

/* Style the document through the roles of a libfypalette context. Each element
 * whose role the palette defines (md.heading, md.code, md.link, diff.add, ...)
 * takes the escapes of the role, and the other elements keep the theme.
 * Fenced code is highlighted through the code.* roles when libfyts supports a
 * palette. The palette is borrowed and must outlive its use by the renderer.
 * The escapes are copied, so call again after the palette changes variant or
 * capabilities. NULL returns to the theme; fymd_renderer_set_theme() keeps the
 * palette. Rejected while a progressive stream exists, and when the library is
 * built without libfypalette. Returns 0 on success, -1 otherwise. */
int fymd_renderer_set_palette(struct fymd_renderer *r,
                              struct fypal_ctx *palette) FYMD_EXPORT;

enum fymd_palette_flags {
    FYMD_PF_ASCII = FYMD_BIT(0), /* the ASCII form of each palette glyph */
};

/* fymd_renderer_set_palette() that also chooses the form of the glyphs. The
 * palette gives the renderer its glyphs as well as its colours: the list
 * bullet, the task marks, the quote and card bars, the table grid and the
 * indicator frames. Its gutter.cols parameter sets the document margin. A
 * glyph or a parameter that the palette does not define keeps the theme
 * value. fymd_renderer_set_palette() is this call with no flags. */
int fymd_renderer_set_palette_flags(struct fymd_renderer *r,
                                    struct fypal_ctx *palette,
                                    enum fymd_palette_flags flags) FYMD_EXPORT;

/* The active theme's resolved reverse-card escape pair.
 * Returns 0 on success, -1 if r or its *style is NULL */
int fymd_renderer_get_reverse_pair(struct fymd_renderer *r,
                                   const char **on, const char **off) FYMD_EXPORT;
int fymd_renderer_get_style_pair(struct fymd_renderer *r,
        enum fymd_style_element element,
        const char **on, const char **off) FYMD_EXPORT;
/* The image.align of the theme of @r, or of its palette when that has the
 * image.align parameter; FYMD_IMG_LEFT when @r is NULL. */
enum fymd_image_align fymd_renderer_get_image_align(struct fymd_renderer *r)
        FYMD_EXPORT;
int fymd_renderer_get_indicator(struct fymd_renderer *r,
        enum fymd_indicator_state state, size_t frame,
        const char **glyph, const char **on, const char **off,
        unsigned int *interval_ms) FYMD_EXPORT;

/* Configure a rendered-row viewport. The options and format string are copied.
 * Pass NULL, FYMD_LLM_NONE, or max_lines == 0 to disable it. This cannot be
 * changed while a progressive stream exists; call fymd_render_reset() first.
 * Returns 0 on success, -1 for invalid options or a live stream. */
int fymd_renderer_set_line_limit(struct fymd_renderer *r,
        const struct fymd_line_limit_opts *opts) FYMD_EXPORT;

/* One-shot render of a whole Markdown document. On success *out receives a
 * heap-allocated, NUL-terminated ANSI string (free with fymd_free()) and
 * *out_len its length (excluding the NUL). Returns 0 on success, -1 on error. */
int fymd_render(struct fymd_renderer *r, const char *md, size_t len,
                char **out, size_t *out_len) FYMD_EXPORT;

/* One-shot render with a per-physical-row document-margin callback. A NULL
 * callback is exactly equivalent to fymd_render(). The callback is out-of-band:
 * it does not alter the Markdown source or the renderer's persistent config. */
int fymd_render_with_margins(struct fymd_renderer *r,
        const char *md, size_t len, fymd_margin_fn margin_fn,
        void *margin_userdata, char **out, size_t *out_len) FYMD_EXPORT;

/* UI Markdown.
 *
 * A render with FYMD_RF_UI acts on these tags, which are raw HTML elsewhere
 * and render as nothing without the flag:
 *
 *   <fy-fill/>                   flexible blank space: the columns a row or a
 *                                table cell leaves over go to its fills
 *   <fy-act id="ID">label</fy-act>
 *                                a clickable label; its rows and columns are
 *                                reported as regions
 *   <fy-role name="ROLE">text</fy-role>
 *                                text in a palette role
 *   <fy-glyph name="NAME" fallback="TEXT"/>
 *                                a palette glyph, or the fallback text
 *   <fy-mark id="ID"/>
 *                                a position, reported as a region of no
 *                                columns
 *   <fy-space n="N"/>
 *                                N blanks that the start of a row keeps
 *   <fy-slot id="ID" width="N"/>
 *                                N cells that another component draws
 *
 * and, each on a line of its own:
 *
 *   <fy-columns widths="20,*,30%" gap="2"> <fy-col> ... </fy-col> ... </fy-columns>
 *                                blocks side by side
 *   <fy-vfill/>                  flexible blank rows, with a height
 *   <fy-scroll anchor="top|bottom"> ... </fy-scroll>
 *                                a body that gives up rows, with a height
 *   <fy-grid rows="2,fit,*" cols="20,*" gap="3" sep=" | " height="N">
 *     <fy-cell row="0" col="0" rowspan="2" colspan="1"> ... </fy-cell>
 *   </fy-grid>                   cells in explicit tracks, with spans
 *   <fy-tight> ... </fy-tight>
 *                                blocks on adjacent rows, with no blank row
 *                                between them
 *   <fy-drop order="N"> ... </fy-drop>
 *                                a body that goes whole, lowest order first,
 *                                when the page is too tall
 *   <fy-slot id="ID" height="N|*"/>
 *                                rows that another component draws, at the
 *                                width of the page or of the column
 *
 * Give model output the flag only when the model may draw such chrome. */

enum fymd_region_kind {
    FYMD_REGION_ACT = 0,   /* the label of an fy-act: clickable, one row */
    FYMD_REGION_SLOT,      /* an fy-slot: cells that another component draws */
    FYMD_REGION_MARK       /* an fy-mark: a position of one row, no columns */
};

/* A region of the last one-shot render. An fy-act label that wraps has one
 * region for each row. A slot region has the rows and columns that its
 * component draws into; an elastic slot that got no rows has a height of 0. */
struct fymd_region {
    const char *id;
    size_t row;
    int col;
    int width;
    int height;
    enum fymd_region_kind kind;
};

/* Draw the content of an fy-slot of @width columns. @height is the rows of
 * the slot, or 0 when the slot takes the rows that are emitted. An inline slot
 * has a height of 1 and uses its first row. Emit the rows through @emit and
 * return 0, or return -1 to leave the slot blank. The component can render
 * Markdown into the slot with a renderer of its own; the renderer that calls
 * it rejects a render while it renders. The content is clipped to the slot. An
 * elastic slot (height="*") gets its rows only from the vertical layout, so it
 * is not drawn here: draw it from its region after the render. */
typedef int (*fymd_slot_render_fn)(void *userdata, const char *id, int width,
        int height, enum fymd_block_flags flags, fymd_block_emit_fn emit,
        void *emit_ctx);

/* Register the renderer of every fy-slot, or NULL for blank slots.
 * fymd_renderer_set_theme() keeps it. Rejected while a progressive stream
 * exists. Returns 0 on success, -1 otherwise. */
int fymd_renderer_set_slot_renderer(struct fymd_renderer *r,
        fymd_slot_render_fn fn, void *userdata) FYMD_EXPORT;

/* Lay out a FYMD_RF_UI render in @rows rows: the rows left over go to the
 * fy-vfill rows, and an fy-scroll body gives up the rows that do not fit, from
 * the end away from its anchor. 0 turns the vertical layout off. A stream does
 * not take the vertical layout. Returns 0, or -1 for a negative @rows. */
int fymd_renderer_set_height(struct fymd_renderer *r, int rows) FYMD_EXPORT;

/* The regions of the last fymd_render() or fymd_render_with_margins(), in
 * output order. The array and its ids are valid until the next call on the
 * renderer. A render with a line limit reports no regions. Returns 0 / -1. */
int fymd_renderer_get_regions(struct fymd_renderer *r,
        const struct fymd_region **regions, size_t *count) FYMD_EXPORT;

/* The id of the region at @row and @col of the last render, or NULL. */
const char *fymd_renderer_region_at(struct fymd_renderer *r, size_t row,
        int col) FYMD_EXPORT;

/* Measure the terminal rows produced by a one-shot render. This uses the
 * renderer's Markdown layout, width, styling, and rendered-row limit. */
int fymd_measure_rows(struct fymd_renderer *r, const char *md, size_t len,
                      size_t *rows) FYMD_EXPORT;

/* Measure the rows a fymd_render_with_margins() render would produce. A margin
 * changes the indent width, hence prose wrapping, hence the row count, so
 * measure with the same callback the render will use. A NULL callback is
 * exactly equivalent to fymd_measure_rows(). */
int fymd_measure_rows_with_margins(struct fymd_renderer *r,
        const char *md, size_t len, fymd_margin_fn margin_fn,
        void *margin_userdata, size_t *rows) FYMD_EXPORT;

/* Convenience wrapper around fymd_render(): returns a heap-allocated,
 * NUL-terminated string (free with fymd_free()), or NULL on error. */
char *fymd_render_to_string(struct fymd_renderer *r, const char *md, size_t len) FYMD_EXPORT;

/* Render raw text through the fenced-code renderer without interpreting it as
 * Markdown. Pass NULL opts for FYMD_FBF_DEFAULT with no language. STYLE uses
 * the current theme's fence rules, margin and plain-code styling; without it,
 * only the code content is emitted. The returned buffer follows fymd_render()
 * ownership rules and is also subject to the renderer's rendered-row limit.
 * Each {key} in themed decoration templates is replaced from template_vars;
 * the map is borrowed only for the duration of this call. */
int fymd_render_fenced_block(struct fymd_renderer *r,
        const char *text, size_t len,
        const struct fymd_fenced_block_opts *opts,
        char **out, size_t *out_len) FYMD_EXPORT;

/* Feed the next chunk of a streamed document and get a progressive update for
 * the active region. The renderer holds one live stream; the first push starts
 * it. Returns 0 on success, -1 on error. */
int fymd_render_push(struct fymd_renderer *r, const char *chunk, size_t len,
                     struct fymd_update *upd) FYMD_EXPORT;

/* Final flush of the live stream: *out / *out_len receive the output following
 * the last committed prefix (healed per FYMD_RF_HEAL). The pointer is
 * renderer-owned and valid until the next call on the renderer. Call
 * fymd_render_reset() before starting another stream. Returns 0 / -1. */
int fymd_render_finish(struct fymd_renderer *r, const char **out, size_t *out_len) FYMD_EXPORT;

/* Drop any live stream state so the renderer can start a fresh stream (or be
 * reused for one-shot rendering). Keeps the style/config. */
void fymd_render_reset(struct fymd_renderer *r) FYMD_EXPORT;

/* Free a buffer returned by fymd_render() / fymd_render_to_string(). */
void fymd_free(void *p) FYMD_EXPORT;

/* Resolve the auto layout width (from $COLUMNS, then the terminal, else 80). */
int fymd_detect_width(void) FYMD_EXPORT;

#ifdef __cplusplus
}
#endif

#endif /* LIBFYMD4C_RENDERER_H */
