/* Image, as mitsuami's examples/image.rs:
   - images from pixels (at 1× and at 2×) and from a file, at their own
     size;
   - live pixels: an image the app draws again as a slider moves, as a
     preview does;
   - a playground: fit a picture into a frame of another shape.
   - a raw platform setting: GTK's content-fit cover. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

extern const unsigned char blue_red_png[];
extern const size_t blue_red_png_len;

/* A checkerboard of `square`-pixel squares, in `out`. */
static void checkerboard(uint8_t *out, uint32_t width, uint32_t height, uint32_t square, const uint8_t a[4],
                         const uint8_t b[4])
{
    for (uint32_t y = 0; y < height; y++)
        for (uint32_t x = 0; x < width; x++)
            memcpy(out + (y * width + x) * 4, (x / square + y / square) % 2 == 0 ? a : b, 4);
}

/* Rings around the middle, `phase` turning them. */
static void rings(uint8_t *out, uint32_t size, double phase)
{
    double middle = size / 2.0;
    for (uint32_t y = 0; y < size; y++)
        for (uint32_t x = 0; x < size; x++) {
            double distance = sqrt((x - middle) * (x - middle) + (y - middle) * (y - middle));
            double wave = (sin(distance / 6.0 - phase) + 1.0) / 2.0;
            uint8_t *p = out + (y * size + x) * 4;
            p[0] = (uint8_t)(40.0 + 200.0 * wave);
            p[1] = 80;
            p[2] = (uint8_t)(240.0 - 200.0 * wave);
            p[3] = 255;
        }
}

static uint32_t image(const char *label, const uint8_t *rgba, uint32_t width, uint32_t height, float scale)
{
    uint32_t id = ui_labelled(MITSUAMI_KIND_IMAGE, label);
    ui_check(mitsuami_set_image(id, width, height, scale, rgba, (size_t)width * height * 4), "image");
    return id;
}

/* The built-in PNG, written out where only this user can plant a file at
   its name: the cache folder on Linux, whose temporary folder is shared. */
static const char *png_file(void)
{
    static char path[1024];
#if defined(_WIN32)
    const char *folder = getenv("TEMP");
#elif defined(__APPLE__)
    const char *folder = getenv("TMPDIR");
#else
    const char *cache = getenv("XDG_CACHE_HOME"), *home = getenv("HOME");
    char folder_buf[900];
    if (cache && cache[0] == '/')
        snprintf(folder_buf, sizeof folder_buf, "%s", cache);
    else
        snprintf(folder_buf, sizeof folder_buf, "%s/.cache", home ? home : "");
    const char *folder = folder_buf;
#endif
    snprintf(path, sizeof path, "%s/mitsuami-example-blue-red-20x10.png", folder ? folder : ".");
    FILE *file = fopen(path, "wb");
    if (file) {
        fwrite(blue_red_png, 1, blue_red_png_len, file);
        fclose(file);
    }
    return path;
}

static uint32_t captioned(uint32_t picture, const char *caption)
{
    uint32_t column = ui_column(SP_XS);
    ui_check(mitsuami_set_align_items(column, 1), "align");
    ui_add(column, picture, ui_caption(caption), 0);
    return column;
}

static uint8_t board[64 * 64 * 4];

static uint32_t gallery(void)
{
    static const uint8_t blue[4] = {40, 90, 200, 255}, light[4] = {240, 240, 240, 255};
    checkerboard(board, 64, 64, 8, blue, light);
    uint32_t section = ui_section("At their own size");
    uint32_t row = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(row, 2), "align");
    uint32_t file = ui_labelled(MITSUAMI_KIND_IMAGE, "A PNG file");
    ui_check(mitsuami_set_image_file(file, mitsuami_str(png_file())), "image file");
    /* Half the points, each pixel its own on a 2× display. */
    ui_add(row, captioned(image("Pixels at 1\xC3\x97", board, 64, 64, 1), "64 px at 1\xC3\x97"),
           captioned(image("Pixels at 2\xC3\x97", board, 64, 64, 2), "64 px at 2\xC3\x97"),
           captioned(file, "A PNG file"), 0);
    ui_add(section, row, 0);
    return section;
}

static uint32_t rings_image;
static uint8_t ring_pixels[96 * 96 * 4];

static void phase_changed(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    rings(ring_pixels, 96, event->number / 10.0);
    ui_check(mitsuami_set_image(rings_image, 96, 96, 1, ring_pixels, sizeof ring_pixels), "image");
}

/* Pixels the app makes again whenever what they show changes. */
static uint32_t live(void)
{
    uint32_t section = ui_section("Live pixels");
    rings(ring_pixels, 96, 0);
    rings_image = image("Rings", ring_pixels, 96, 96, 1);
    uint32_t phase = ui_labelled(MITSUAMI_KIND_SLIDER, "Phase");
    ui_check(mitsuami_set_range(phase, 0, 100, 0), "range");
    ui_check(mitsuami_set_grow(phase, 1), "grow");
    ui_on(phase, phase_changed, NULL);
    uint32_t row = ui_row(SP_MD);
    ui_add(row, rings_image, phase, 0);
    ui_add(section, row, 0);
    return section;
}

static uint32_t fitted;
static uint8_t red_board[64 * 64 * 4];

static void fit_changed(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
        ui_set_enum(fitted, MITSUAMI_ENUM_PROP_IMAGE_FIT, (uint32_t)event->index);
}

/* A picture in a wide frame, fitted as chosen. */
static uint32_t playground(void)
{
    static const char *const fits[] = {"Contain", "Stretch"};
    static const uint8_t red[4] = {200, 60, 60, 255}, light[4] = {240, 240, 240, 255};
    checkerboard(red_board, 64, 64, 8, red, light);
    uint32_t section = ui_section("Try it");
    uint32_t fit = ui_select("Fit", fits, 2, 0);
    ui_on(fit, fit_changed, NULL);
    uint32_t row = ui_row(SP_MD);
    ui_add(row, ui_text("Fit"), fit, 0);
    fitted = image("Fitted", red_board, 64, 64, 1);
    ui_check(mitsuami_set_size(fitted, mitsuami_px(240), mitsuami_px(80)), "size");
    ui_add(section, row, fitted, 0);
    return section;
}

static uint32_t platform_option(void)
{
    static uint8_t board[24 * 12 * 4];
    const uint8_t dark[4] = {30, 30, 30, 255}, yellow[4] = {250, 200, 40, 255};
    checkerboard(board, 24, 12, 4, dark, yellow);
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = image("Tweaked", board, 24, 12, 1);
    ui_check(mitsuami_set_size(tweaked, mitsuami_px(192), mitsuami_px(64)), "size");
    /* GTK_CONTENT_FIT_COVER */
    bool gtk = ui_gtk_set_enum(tweaked, "gtk_picture_set_content_fit", 2);
    ui_add(section, tweaked,
           ui_caption(gtk ? "GTK: content-fit cover fills the frame, cropping what doesn't fit." : "This port sets it on GTK only."),
           0);
    return section;
}

uint32_t page_image(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), live(), playground(), platform_option(), 0);
    return page;
}
