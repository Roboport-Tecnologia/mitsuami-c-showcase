/* A GPU surface, after mitsuami's examples/gpu-surface: a native surface
   the page presents to with its own GPU API, from a thread of its own, at
   the display's pace, while the window's controls run on the UI thread.
   - The render thread reads the surface's size from its handle before each
     frame, and follows it.
   - A checkbox puts the window in full screen, which the platform's own way
     out also ends.
   - The status line shows the size the surface reports, the frame rate
     and the last input.
   - The glow follows the pointer. A click captures the pointer and the
     keyboard, as a game or a virtual machine's window does: the mouse then
     pans the scene, and keys the system would take come as keys.
     Control+Alt lets go.
   - A select picks the cursor over the surface: the arrow, none, or a
     cross drawn here.
   Here the scene is a shader that's simple to write in C, drawn with EGL
   and OpenGL ES on Wayland or X11, where the Rust page traces a cube, stars
   and a planet with wgpu, and flies through them. Elsewhere (macOS,
   Windows), and without EGL, the page only says so; its input still works.
   SHOWCASE_GPU_CHECK=1 prints a drawn pixel. */

#if defined(SHOWCASE_EGL)
#define _POSIX_C_SOURCE 200809L
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <X11/Xlib.h>
#include <pthread.h>
#include <time.h>
#include <wayland-egl.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

static struct {
    uint32_t surface, status, full_screen;
    char size[96];
    char input[96];
    bool captured;
    /* Shared with the render thread, under `lock`: where the pointer is
       (0 to 1 across the surface), and how far the scene is panned. */
    float pointer_x, pointer_y, pan_x, pan_y;
#if defined(SHOWCASE_EGL)
    uint64_t handle;
    pthread_t thread;
    bool running;
    pthread_mutex_t lock;
    bool stop;
    double fps;
#endif
} gpu;

static void show_status(void *user)
{
    (void)user;
    char text[256];
#if defined(SHOWCASE_EGL)
    pthread_mutex_lock(&gpu.lock);
    double fps = gpu.fps;
    pthread_mutex_unlock(&gpu.lock);
    snprintf(text, sizeof text, "%s, %.0f frames a second; %s", gpu.size, fps, gpu.input);
#else
    snprintf(text, sizeof text, "%s; %s", gpu.size, gpu.input);
#endif
    if (gpu.status)
        ui_set_text(gpu.status, MITSUAMI_TEXT_PROP_TEXT, text);
    if (getenv("SHOWCASE_GPU_CHECK"))
        fprintf(stderr, "showcase: gpu surface: %s\n", text);
}

#if defined(SHOWCASE_EGL)

static const char vertex_source[] = "attribute vec2 at;\n"
                                    "varying vec2 uv;\n"
                                    "void main() { uv = at * 0.5 + 0.5; gl_Position = vec4(at, 0.0, 1.0); }\n";

/* Bands of colour that drift and turn, with a glow that follows a circle. */
static const char fragment_source[] =
    "precision mediump float;\n"
    "varying vec2 uv;\n"
    "uniform float t;\n"
    "uniform vec2 size;\n"
    "uniform vec2 pointer;\n"
    "uniform vec2 pan;\n"
    "void main() {\n"
    "  vec2 aspect = vec2(size.x / size.y, 1.0);\n"
    "  vec2 p = (uv - 0.5) * aspect + pan;\n"
    "  float v = sin(p.x * 8.0 + t) + sin(p.y * 6.0 - t * 1.3) + sin((p.x + p.y) * 5.0 + t * 0.7);\n"
    "  vec2 c = (pointer - 0.5) * aspect + pan;\n"
    "  float glow = 0.04 / length(p - c);\n"
    "  vec3 col = 0.5 + 0.5 * cos(v + vec3(0.0, 2.1, 4.2));\n"
    "  gl_FragColor = vec4(col * 0.6 + glow, 1.0);\n"
    "}\n";

static bool should_stop(void)
{
    pthread_mutex_lock(&gpu.lock);
    bool stop = gpu.stop;
    pthread_mutex_unlock(&gpu.lock);
    return stop;
}

static GLuint compile(GLenum kind, const char *source)
{
    GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    return shader;
}

static double seconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

/* The render thread: EGL on the surface's native window, a frame at a
   time at the display's pace, until the page goes. */
static void *render(void *user)
{
    uint64_t handle = (uint64_t)(uintptr_t)user;
    MitsuamiSurfaceHandles native;
    if (!mitsuami_surface_handles(handle, &native) || (native.platform != 1 && native.platform != 2)) {
        snprintf(gpu.size, sizeof gpu.size, "No Wayland or X11 surface to draw on here");
        mitsuami_post(show_status, NULL);
        return NULL;
    }
    /* Its first size comes after it's ready: a surface made at none would
       be a pixel until its first resize shows, a frame or two later. */
    float size[3] = {0, 0, 1};
    for (mitsuami_surface_size(handle, size); (size[0] < 1 || size[1] < 1) && !should_stop();
         mitsuami_surface_size(handle, size)) {
        struct timespec pause = {0, 10 * 1000 * 1000};
        nanosleep(&pause, NULL);
    }
    if (should_stop())
        return NULL;
    EGLenum platform = native.platform == 1 ? EGL_PLATFORM_WAYLAND_KHR : EGL_PLATFORM_X11_KHR;
    PFNEGLGETPLATFORMDISPLAYEXTPROC get_display =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay display = get_display ? get_display(platform, native.display, NULL) : EGL_NO_DISPLAY;
    EGLint major, minor;
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, &major, &minor)) {
        snprintf(gpu.size, sizeof gpu.size, "EGL couldn't start on this display");
        mitsuami_post(show_status, NULL);
        return NULL;
    }
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint config_attributes[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                                        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint configs = 0;
    eglChooseConfig(display, config_attributes, &config, 1, &configs);
    const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attributes);
    struct wl_egl_window *wayland_window = NULL;
    EGLNativeWindowType window;
    int width = (int)size[0] > 0 ? (int)size[0] : 1, height = (int)size[1] > 0 ? (int)size[1] : 1;
    if (native.platform == 1) {
        wayland_window = wl_egl_window_create(native.window, width, height);
        window = (EGLNativeWindowType)wayland_window;
    } else {
        window = (EGLNativeWindowType)native.window_id;
    }
    EGLSurface surface = eglCreateWindowSurface(display, config, window, NULL);
    if (!configs || context == EGL_NO_CONTEXT || surface == EGL_NO_SURFACE ||
        !eglMakeCurrent(display, surface, surface, context)) {
        snprintf(gpu.size, sizeof gpu.size, "EGL couldn't make a surface here");
        mitsuami_post(show_status, NULL);
        return NULL;
    }
    eglSwapInterval(display, 1);

    GLuint program = glCreateProgram();
    glAttachShader(program, compile(GL_VERTEX_SHADER, vertex_source));
    glAttachShader(program, compile(GL_FRAGMENT_SHADER, fragment_source));
    glBindAttribLocation(program, 0, "at");
    glLinkProgram(program);
    glUseProgram(program);
    GLint t = glGetUniformLocation(program, "t"), size_at = glGetUniformLocation(program, "size");
    GLint pointer_at = glGetUniformLocation(program, "pointer"), pan_at = glGetUniformLocation(program, "pan");
    /* One triangle over the whole surface. */
    static const GLfloat triangle[] = {-1, -1, 3, -1, -1, 3};
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, triangle);
    glEnableVertexAttribArray(0);

    bool check = getenv("SHOWCASE_GPU_CHECK") != NULL;
    double start = seconds(), counted = start;
    unsigned frames = 0, total = 0;
    while (!should_stop()) {
        /* The size, before each frame, from the handle. */
        mitsuami_surface_size(handle, size);
        if ((int)size[0] != width || (int)size[1] != height) {
            width = (int)size[0] > 0 ? (int)size[0] : 1;
            height = (int)size[1] > 0 ? (int)size[1] : 1;
            if (wayland_window)
                wl_egl_window_resize(wayland_window, width, height, 0, 0);
        }
        glViewport(0, 0, width, height);
        glUniform1f(t, (GLfloat)(seconds() - start));
        glUniform2f(size_at, (GLfloat)width, (GLfloat)height);
        pthread_mutex_lock(&gpu.lock);
        /* GL's rows count up from the bottom. */
        glUniform2f(pointer_at, gpu.pointer_x, 1.0f - gpu.pointer_y);
        glUniform2f(pan_at, gpu.pan_x, -gpu.pan_y);
        pthread_mutex_unlock(&gpu.lock);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        /* The first frame: a hidden window gets few at the display's pace. */
        if (check && ++total == 1) {
            /* The buffer's own size: a resize shows at a swap. */
            EGLint drawn_width = 0, drawn_height = 0;
            eglQuerySurface(display, surface, EGL_WIDTH, &drawn_width);
            eglQuerySurface(display, surface, EGL_HEIGHT, &drawn_height);
            unsigned char pixel[4] = {0};
            glReadPixels(drawn_width / 2, drawn_height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            fprintf(stderr, "showcase: gpu surface drew %dx%d, its middle #%02x%02x%02x\n", drawn_width,
                    drawn_height, pixel[0], pixel[1], pixel[2]);
        }
        eglSwapBuffers(display, surface);
        frames++;
        double now = seconds();
        if (now - counted >= 1) {
            pthread_mutex_lock(&gpu.lock);
            gpu.fps = frames / (now - counted);
            pthread_mutex_unlock(&gpu.lock);
            mitsuami_post(show_status, NULL);
            frames = 0;
            counted = now;
        }
    }
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display, surface);
    if (wayland_window)
        wl_egl_window_destroy(wayland_window);
    eglDestroyContext(display, context);
    eglTerminate(display);
    return NULL;
}

/* The thread stops before the handle goes: the native surface lives until
   then. A swap at the display's pace waits while the window is hidden;
   the page is left from a window that shows, which gets its frames. */
static void stop(void)
{
    if (gpu.running) {
        pthread_mutex_lock(&gpu.lock);
        gpu.stop = true;
        pthread_mutex_unlock(&gpu.lock);
        pthread_join(gpu.thread, NULL);
        gpu.running = false;
    }
    if (gpu.handle)
        mitsuami_surface_release(gpu.handle);
    gpu.handle = 0;
    gpu.status = 0;
}

#else

static void stop(void)
{
    gpu.status = 0;
}

#endif

static void capture(bool on);
static void input_event(const MitsuamiSurfaceInput *input);

static void surface_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_SURFACE_READY) {
#if defined(SHOWCASE_EGL)
        gpu.handle = event->index;
        gpu.stop = false;
        gpu.running = pthread_create(&gpu.thread, NULL, render, (void *)(uintptr_t)gpu.handle) == 0;
#else
        mitsuami_surface_release(event->index);
        snprintf(gpu.size, sizeof gpu.size, "This page draws with EGL, on Linux");
        show_status(NULL);
#endif
    } else if (event->kind == MITSUAMI_EVENT_KIND_SURFACE_INPUT) {
        input_event(event->surface_input);
    } else if (event->kind == MITSUAMI_EVENT_KIND_POINTER_LOCK_ENDED ||
               event->kind == MITSUAMI_EVENT_KIND_KEYBOARD_GRAB_ENDED) {
        /* The platform let go: so does the page. */
        if (gpu.captured)
            capture(false);
    } else if (event->kind == MITSUAMI_EVENT_KIND_SURFACE_RESIZED) {
        snprintf(gpu.size, sizeof gpu.size, "%.0f \xC3\x97 %.0f px at %g\xC3\x97", event->x, event->y, event->number);
        show_status(NULL);
    }
}

static void lock(void)
{
#if defined(SHOWCASE_EGL)
    pthread_mutex_lock(&gpu.lock);
#endif
}

static void unlock(void)
{
#if defined(SHOWCASE_EGL)
    pthread_mutex_unlock(&gpu.lock);
#endif
}

static void capture(bool on)
{
    gpu.captured = on;
    ui_set_bool(gpu.surface, MITSUAMI_BOOL_PROP_POINTER_LOCK, on);
    ui_set_bool(gpu.surface, MITSUAMI_BOOL_PROP_KEYBOARD_GRAB, on);
}

static void input_event(const MitsuamiSurfaceInput *input)
{
    char code[32];
    snprintf(code, sizeof code, "%.*s", (int)input->code.len, input->code.len ? (const char *)input->code.ptr : "");
    switch (input->kind) {
    case 0: /* a key */
        snprintf(gpu.input, sizeof gpu.input, "%s %s", code, input->pressed ? "down" : "up");
        /* Control+Alt lets go, as a virtual machine's window does. */
        if (gpu.captured && (input->modifiers & 6) == 6)
            capture(false);
        break;
    case 4: { /* the pointer moved */
        float size[3] = {1, 1, 1};
#if defined(SHOWCASE_EGL)
        if (gpu.handle)
            mitsuami_surface_size(gpu.handle, size);
#endif
        float scale = size[2] > 0 ? size[2] : 1;
        lock();
        gpu.pointer_x = size[0] > 0 ? input->x * scale / size[0] : 0.5f;
        gpu.pointer_y = size[1] > 0 ? input->y * scale / size[1] : 0.5f;
        unlock();
        return;
    }
    case 6: /* a button */
        snprintf(gpu.input, sizeof gpu.input, "button %u %s", input->button, input->pressed ? "down" : "up");
        if (input->pressed && !gpu.captured)
            capture(true);
        break;
    case 8: /* the locked pointer moved */
        lock();
        gpu.pan_x += input->x / 400.0f;
        gpu.pan_y += input->y / 400.0f;
        unlock();
        snprintf(gpu.input, sizeof gpu.input, "looking %+.0f, %+.0f", input->x, input->y);
        break;
    case 7:
        snprintf(gpu.input, sizeof gpu.input, "scroll %.1f, %.1f", input->x, input->y);
        break;
    default:
        return;
    }
    show_status(NULL);
}

/* A cross, drawn here, as a game draws its own crosshair. */
static void cross_cursor(void)
{
    enum { SIDE = 15 };
    static uint8_t pixels[SIDE * SIDE * 4];
    memset(pixels, 0, sizeof pixels);
    for (int i = 0; i < SIDE; i++) {
        uint8_t *across = pixels + (SIDE / 2 * SIDE + i) * 4, *down = pixels + (i * SIDE + SIDE / 2) * 4;
        across[0] = across[1] = across[2] = across[3] = 255;
        down[0] = down[1] = down[2] = down[3] = 255;
    }
    ui_check(mitsuami_set_cursor_image(gpu.surface, SIDE, SIDE, 1, pixels, sizeof pixels, SIDE / 2, SIDE / 2),
             "cursor");
}

static void cursor_chosen(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    if (event->index == 2)
        cross_cursor();
    else
        ui_set_enum(gpu.surface, MITSUAMI_ENUM_PROP_CURSOR, (uint32_t)event->index);
}

static void full_screen(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0 && event->kind == MITSUAMI_EVENT_KIND_CHANGED)
        ui_set_bool(showcase_window(), MITSUAMI_BOOL_PROP_FULL_SCREEN, event->flag);
    /* The platform's own way out unchecks it. */
    if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_FULL_SCREEN_CHANGED && gpu.full_screen)
        ui_set_bool(gpu.full_screen, MITSUAMI_BOOL_PROP_CHECKED, event->flag);
}

static void leave(void)
{
    stop();
    gpu.full_screen = 0;
    ui_set_bool(showcase_window(), MITSUAMI_BOOL_PROP_FULL_SCREEN, false);
}

uint32_t page_gpu_surface(void)
{
#if defined(SHOWCASE_EGL)
    static bool lock_made;
    if (!lock_made)
        pthread_mutex_init(&gpu.lock, NULL);
    lock_made = true;
    gpu.fps = 0;
#endif
    snprintf(gpu.size, sizeof gpu.size, "Waiting for the surface");
    snprintf(gpu.input, sizeof gpu.input, "click it to capture the pointer");
    gpu.captured = false;
    gpu.pointer_x = gpu.pointer_y = 0.5f;
    gpu.pan_x = gpu.pan_y = 0;
    showcase_on_leave(leave);
    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_min_size(page, mitsuami_auto(), mitsuami_px(540)), "min size");
    gpu.surface = ui_create(MITSUAMI_KIND_GPU_SURFACE);
    ui_set_text(gpu.surface, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Scene");
    ui_check(mitsuami_set_grow(gpu.surface, 1), "grow");
    ui_check(mitsuami_set_min_size(gpu.surface, mitsuami_px(320), mitsuami_px(240)), "min size");
    ui_set_bool(gpu.surface, MITSUAMI_BOOL_PROP_TAKES_INPUT, true);
    ui_on(gpu.surface, surface_event, NULL);
    gpu.status = ui_caption("");
    show_status(NULL);
    gpu.full_screen = ui_labelled(MITSUAMI_KIND_CHECKBOX, "Full screen");
    ui_on(gpu.full_screen, full_screen, (void *)0);
    ui_on(showcase_window(), full_screen, (void *)1);
    uint32_t row = ui_row(SP_MD);
    ui_check(mitsuami_set_grow(gpu.status, 1), "grow");
    static const char *const cursors[] = {"Arrow", "None", "Cross"};
    uint32_t cursor = ui_select("Cursor", cursors, 3, 0);
    ui_on(cursor, cursor_chosen, NULL);
    ui_add(row, gpu.status, cursor, gpu.full_screen, 0);
    ui_add(page, gpu.surface, row, 0);
    return page;
}
