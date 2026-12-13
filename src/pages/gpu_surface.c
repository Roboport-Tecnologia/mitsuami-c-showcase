/* A GPU surface, after mitsuami's examples/gpu-surface: a native surface
   the page presents to with its own GPU API, from a thread of its own, at
   the display's pace, while the window's controls run on the UI thread.
   - The scene (gpu_scene.h, scene.wgsl in GLSL) is traced per pixel: a
     cube with glowing, iridescent panels floats before stars, a nebula, a
     sun and a ringed planet.
   - The render thread reads the surface's size from its handle before
     each frame, and follows it.
   - The two threads share the world: input changes it on the UI thread,
     frames move it on and draw it. GPU_SURFACE_LOG=1 prints the frame
     rate.
   - The pointer leaves a trail of ink that swirls, fades and bends the
     view behind it: two half-float textures at half the surface's pixels,
     each drawn from the other. Dragging the cube spins it the way it was
     pushed, as hard as it was pushed, and it keeps spinning.
   - A click elsewhere captures the pointer and the keyboard, as a game or
     a virtual machine's window does: the mouse then looks around, WASD
     flies (Space and Q, E up and down), and the system's shortcuts come
     as keys. Control+Alt lets go. While captured, it looks with the
     mouse's raw moves, before the system's acceleration, where the
     platform has them. The status line shows the last input and the size
     the surface reports.
   - A slider sets how fast it flies. A checkbox puts the window in full
     screen, which the platform's own way out also ends; a menu picks the
     cursor over the surface: the arrow, none, or a cross drawn here.
   It draws with OpenGL where the Rust page draws with wgpu: OpenGL ES 3.0
   through EGL on Linux, on the surface's Wayland handles, or its X11
   ones through XCB, or through Xlib where EGL lacks XCB (GTK's or Qt's:
   the surface says which it has), OpenGL 3.3 core through WGL on
   Windows, and OpenGL 4.1 core through an NSOpenGLContext on macOS.
   The shader writes sRGB itself, where wgpu picks an sRGB target. Where
   the ink can't be half floats (OpenGL ES without
   EXT_color_buffer_float), it's 8 bits, and crossing strokes saturate.
   Windows and macOS are untested: nothing here builds or runs for them
   beyond Windows compiling.
   SHOWCASE_GPU_CHECK=1 prints a drawn pixel and each status.
   Where it can't draw (GTK's Broadway, a build without EGL), the status
   line says why after its input; its input still works.

   The render thread posts back to the UI thread with mimiPostEvent and an
   instance it was handed, as ui_post asks the node for its instance,
   which only the UI thread may. It's told to stop when the page goes, but
   not waited for: once the surface's node is gone the surface is off the
   window, and a swap at the display's pace waits for a frame that never
   comes. What it shares with the page is its own, freed by whichever of
   them lets go last, so it never touches the page's state. */

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define GPU_WGL 1
#elif defined(__APPLE__)
#define _DARWIN_C_SOURCE
#define GPU_NSGL 1
#else
#define _POSIX_C_SOURCE 200809L
#if defined(SHOWCASE_EGL)
#define GPU_EGL 1
#endif
#endif
#if defined(GPU_WGL) || defined(GPU_NSGL) || defined(GPU_EGL)
#define GPU_DRAWS 1
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(GPU_WGL)
#include <mitsuami/mitsuami_rop_win32_surface.h>
#include <windows.h>
#else
#include <time.h>
#endif
#if defined(GPU_NSGL)
#include <dlfcn.h>
#include <mitsuami/mitsuami_rop_appkit_surface.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <pthread.h>
#endif
#if defined(GPU_EGL)
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <X11/Xlib.h>
#include <mitsuami/mitsuami_rop_wayland_surface.h>
#include <mitsuami/mitsuami_rop_xcb_surface.h>
#include <mitsuami/mitsuami_rop_xlib_surface.h>
#include <pthread.h>
#include <wayland-egl.h>
#endif

#include "gpu_scene.h"
#include "pages.h"

/* Tan of half the vertical field of view, 60 degrees. */
#define TAN_HALF_FOV 0.5773503f
/* MimiKeyCode's, from Unidentified to F24. */
#define KEYS (MIMI_KEY_CODE_F24 + 1)

static double seconds(void) {
#if defined(_WIN32)
  LARGE_INTEGER frequency, count;
  QueryPerformanceFrequency(&frequency);
  QueryPerformanceCounter(&count);
  return (double)count.QuadPart / (double)frequency.QuadPart;
#else
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec / 1e9;
#endif
}

/* The world's vectors and rotations, as the Rust page's glam. */

typedef struct {
  float x, y;
} Vec2;

typedef struct {
  float x, y, z;
} Vec3;

typedef struct {
  float x, y, z, w;
} Quat;

static Vec3 v3(float x, float y, float z) { return (Vec3){x, y, z}; }
static Vec3 add(Vec3 a, Vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static Vec3 sub(Vec3 a, Vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static Vec3 scale(Vec3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float length(Vec3 a) { return sqrtf(dot(a, a)); }

static Vec3 cross(Vec3 a, Vec3 b) {
  return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x);
}

static Vec3 lerp(Vec3 a, Vec3 b, float t) {
  return add(a, scale(sub(b, a), t));
}

#if defined(GPU_DRAWS)
/* `a` at length 1, or `fallback` where it has none. */
static Vec3 normalize_or(Vec3 a, Vec3 fallback) {
  float reciprocal = 1 / length(a);
  return isfinite(reciprocal) && reciprocal > 0 ? scale(a, reciprocal)
                                                : fallback;
}

#endif

static Vec3 normalize(Vec3 a) { return scale(a, 1 / length(a)); }

static Quat quat_mul(Quat a, Quat b) {
  return (Quat){a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

static Quat quat_axis_angle(Vec3 axis, float angle) {
  float s = sinf(angle * 0.5f);
  return (Quat){axis.x * s, axis.y * s, axis.z * s, cosf(angle * 0.5f)};
}

#if defined(GPU_DRAWS)
static Quat quat_normalize(Quat q) {
  float n = 1 / sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
  return (Quat){q.x * n, q.y * n, q.z * n, q.w * n};
}
#endif

/* The rotation's matrix, by columns. */
static void quat_columns(Quat q, Vec3 out[3]) {
  float x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z;
  float xx = q.x * x2, xy = q.x * y2, xz = q.x * z2;
  float yy = q.y * y2, yz = q.y * z2, zz = q.z * z2;
  float wx = q.w * x2, wy = q.w * y2, wz = q.w * z2;
  out[0] = v3(1 - (yy + zz), xy + wz, xz - wy);
  out[1] = v3(xy - wz, 1 - (xx + zz), yz + wx);
  out[2] = v3(xz + wy, yz - wx, 1 - (xx + yy));
}

static Vec3 quat_rotate(Quat q, Vec3 v) {
  Vec3 m[3];
  quat_columns(q, m);
  return add(add(scale(m[0], v.x), scale(m[1], v.y)), scale(m[2], v.z));
}

static Quat quat_inverse(Quat q) { return (Quat){-q.x, -q.y, -q.z, q.w}; }

/* The scene, shared by the UI thread's input and the render thread's
   frames, under the shared lock. The cube is 2 across at the origin. */
typedef struct {
  Vec3 eye;
  float yaw, pitch;
  Vec3 velocity;
  /* The cube's rotation, and how fast it turns (radians a second, about
     the vector's axis). */
  Quat spin;
  Vec3 turn;
  /* While the pointer holds the cube: where, when, and where on the cube,
     from its centre. */
  bool grabbed;
  Vec2 grab_at;
  double grab_when;
  Vec3 grab_arm;
  bool hover;
  /* Lights the cube up while hovered or held, easing in and out. */
  float glow;
  bool captured;
  bool held[KEYS];
  /* Once raw moves come, they look, not SURFACE_MOTION. */
  bool raw;
  /* How fast it flies, in units a second. */
  float speed;
  /* The surface's size, in points. */
  Vec2 view;
  /* Where the pointer is, and where the trail has been drawn to. */
  bool pointed, drawn;
  Vec2 pointer, drawn_to;
} World;

static void world_init(World* w) {
  memset(w, 0, sizeof *w);
  w->eye = v3(0, 0, 5);
  /* glam's Quat::from_euler(EulerRot::XYZ, 0.5, 0.7, 0.0). */
  w->spin = quat_mul(quat_axis_angle(v3(1, 0, 0), 0.5f),
                     quat_axis_angle(v3(0, 1, 0), 0.7f));
  w->turn = v3(0.1f, 0.25f, 0.04f);
  w->speed = 6;
  w->view = (Vec2){1, 1};
}

/* Forward, right and up. */
static void basis(const World* w, Vec3* forward, Vec3* right, Vec3* up) {
  *forward = v3(cosf(w->pitch) * sinf(w->yaw), sinf(w->pitch),
                -cosf(w->pitch) * cosf(w->yaw));
  *right = normalize(cross(*forward, v3(0, 1, 0)));
  *up = cross(*right, *forward);
}

/* The ray through a point of the surface, as the shader casts it. */
static Vec3 ray(const World* w, Vec2 at) {
  Vec3 forward, right, up;
  basis(w, &forward, &right, &up);
  float x = (at.x - w->view.x * 0.5f) / (w->view.y * 0.5f);
  float y = (at.y - w->view.y * 0.5f) / (w->view.y * 0.5f);
  return normalize(
      add(forward, scale(sub(scale(right, x), scale(up, y)), TAN_HALF_FOV)));
}

/* Where the ray through a point meets the cube (its corners taken as
   square), into `out`; false where it misses. */
static bool hit(const World* w, Vec2 at, Vec3* out) {
  Vec3 dir = ray(w, at);
  Quat inverse = quat_inverse(w->spin);
  Vec3 origin = quat_rotate(inverse, w->eye), local = quat_rotate(inverse, dir);
  float o[3] = {origin.x, origin.y, origin.z};
  float l[3] = {local.x, local.y, local.z};
  float enter = -INFINITY, leave = INFINITY;
  for (int i = 0; i < 3; i++) {
    float t0 = (-1 - o[i]) / l[i], t1 = (1 - o[i]) / l[i];
    enter = fmaxf(enter, fminf(t0, t1));
    leave = fminf(leave, fmaxf(t0, t1));
  }
  if (!(enter <= leave && enter > 0)) return false;
  *out = add(w->eye, scale(dir, enter));
  return true;
}

static void look(World* w, float dx, float dy) {
  w->yaw += dx * 0.0025f;
  w->pitch = fminf(fmaxf(w->pitch - dy * 0.0025f, -1.5f), 1.5f);
}

static void world_capture(World* w, bool captured) {
  w->captured = captured;
  memset(w->held, 0, sizeof w->held);
  w->grabbed = w->hover = w->pointed = w->drawn = false;
}

static void pointer_moved(World* w, Vec2 at) {
  if (w->captured) return;
  w->pointed = true;
  w->pointer = at;
  Vec3 arm;
  bool on = hit(w, at, &arm);
  w->hover = on;
  if (!w->grabbed) return;
  /* The pointer's move where the cube was held, in the world, over the
     time it took: the push. The cube takes it as a turn about its centre,
     as a push that far off the centre would turn it. */
  double now = seconds();
  float time = fmaxf((float)(now - w->grab_when), 1.0f / 240);
  Vec3 forward, right, up;
  basis(w, &forward, &right, &up);
  float depth = dot(sub(w->grab_arm, w->eye), forward);
  Vec2 moved = {at.x - w->grab_at.x, at.y - w->grab_at.y};
  Vec3 push = scale(sub(scale(right, moved.x), scale(up, moved.y)),
                    2 * TAN_HALF_FOV * depth / w->view.y / time);
  if (!on) arm = w->grab_arm;
  Vec3 turn = scale(cross(arm, push), 1 / dot(arm, arm));
  turn = lerp(w->turn, turn, 0.5f);
  float most = length(turn);
  w->turn = most > 30 ? scale(turn, 30 / most) : turn;
  w->grab_at = at;
  w->grab_when = now;
  w->grab_arm = arm;
}

/* A press on the cube grabs it; false when it missed. */
static bool press(World* w, Vec2 at) {
  Vec3 arm;
  if (!hit(w, at, &arm)) return false;
  w->grabbed = true;
  w->grab_at = at;
  w->grab_when = seconds();
  w->grab_arm = arm;
  return true;
}

#if defined(GPU_DRAWS)
/* The ringed planet, far off: its centre and radius. */
static const Vec3 PLANET = {-40, -12, -90};
static const float PLANET_RADIUS = 14;

static float key(const World* w, MimiKeyCode code) {
  return w->captured && w->held[code] ? 1.0f : 0.0f;
}

/* Moves the world on by `dt` seconds. */
static void step(World* w, float dt) {
  /* Held still, the cube is held back. */
  if (w->grabbed && seconds() - w->grab_when > 0.05)
    w->turn = scale(w->turn, expf(-dt * 8));
  float angle = length(w->turn);
  if (angle > 1e-5f)
    w->spin = quat_normalize(quat_mul(
        quat_axis_angle(scale(w->turn, 1 / angle), angle * dt), w->spin));
  /* Space barely holds it back. */
  w->turn = scale(w->turn, expf(-dt * 0.05f));
  float lit = w->hover || w->grabbed ? 1.0f : 0.0f;
  w->glow += (lit - w->glow) * (1 - expf(-dt * 10));

  Vec3 forward, right, up;
  basis(w, &forward, &right, &up);
  float ahead = key(w, MIMI_KEY_CODE_KEY_W) - key(w, MIMI_KEY_CODE_KEY_S);
  float aside = key(w, MIMI_KEY_CODE_KEY_D) - key(w, MIMI_KEY_CODE_KEY_A);
  float rise = fmaxf(key(w, MIMI_KEY_CODE_SPACE), key(w, MIMI_KEY_CODE_KEY_E)) -
               key(w, MIMI_KEY_CODE_KEY_Q);
  Vec3 wish =
      add(add(scale(forward, ahead), scale(right, aside)), v3(0, rise, 0));
  w->velocity =
      lerp(w->velocity, scale(normalize_or(wish, v3(0, 0, 0)), w->speed),
           1 - expf(-dt * 5));
  w->eye = add(w->eye, scale(w->velocity, dt));
  /* Flying into the cube or the planet only slides past them. */
  const Vec3 centres[] = {{0, 0, 0}, PLANET};
  const float radii[] = {2, PLANET_RADIUS + 0.5f};
  for (int i = 0; i < 2; i++) {
    Vec3 off = sub(w->eye, centres[i]);
    if (length(off) < radii[i])
      w->eye = add(centres[i], scale(normalize_or(off, v3(0, 0, 1)), radii[i]));
  }
}

/* The shader's params for a frame `size` pixels large, `time` seconds in,
   `dt` after the last. */
static void params(World* w, MimiSurfaceSize size, float time, float dt,
                   float out[40]) {
  Vec3 forward, right, up, spin[3];
  basis(w, &forward, &right, &up);
  quat_columns(w->spin, spin);
  /* The trail's newest stretch, in pixels. */
  bool stroke = w->drawn && w->pointed;
  Vec2 from = {0, 0}, to = {0, 0};
  if (stroke) {
    from = (Vec2){w->drawn_to.x * size.scale, w->drawn_to.y * size.scale};
    to = (Vec2){w->pointer.x * size.scale, w->pointer.y * size.scale};
  }
  w->drawn = w->pointed;
  w->drawn_to = w->pointer;
  const float rows[10][4] = {
      {w->eye.x, w->eye.y, w->eye.z, time},
      {right.x, right.y, right.z, TAN_HALF_FOV},
      {up.x, up.y, up.z, dt},
      {forward.x, forward.y, forward.z, stroke ? 1.0f : 0.0f},
      {spin[0].x, spin[0].y, spin[0].z, 0},
      {spin[1].x, spin[1].y, spin[1].z, w->glow},
      {spin[2].x, spin[2].y, spin[2].z, 0},
      {(float)size.width, (float)size.height, size.scale, 0},
      {from.x, from.y, to.x, to.y},
      {PLANET.x, PLANET.y, PLANET.z, PLANET_RADIUS},
  };
  memcpy(out, rows, sizeof rows);
}
#endif

/* What the page shares with its render thread, under `lock`. */
typedef struct {
#if defined(GPU_DRAWS)
#if defined(GPU_WGL)
  SRWLOCK lock;
#else
  pthread_mutex_t lock;
#endif
  /* The page, the thread and its posts on their way, while they hold
     it. */
  int holders;
  bool stop;
  /* Set before the thread starts. */
  MimiInstance instance;
  /* The page's state, until it goes: only the UI thread reads it, as the
     thread's posts arrive. */
  void* state;
  /* What the thread couldn't do, for the status line. */
  char error[160];
  /* Acquired as the surface is ready, released by the last holder. */
  MimiSurface handle;
#endif
#if defined(GPU_EGL)
  EGLenum platform;
  MimiWaylandSurfaceROP wayland;
  MimiXcbSurfaceROP xcb;
  /* For Xlib: the X display's name, to open its own connection on (NULL:
     $DISPLAY's), and the window. */
  char* x_name;
  uint64_t x_window;
#endif
#if defined(GPU_WGL)
  HWND window;
#endif
#if defined(GPU_NSGL)
  /* The NSOpenGLContext the UI thread made on the view, and its CGL
     context, which the render thread draws with. */
  void* context;
  void* cgl;
#endif
  World world;
} Shared;

typedef struct {
  Showcase* app;
  MimiNode surface, status, hint, full_screen;
  MimiBool32 captured, made_full_screen;
  /* Held keys, for Control+Alt, whether captured or not. */
  bool held[KEYS];
  /* What happened last, and why it doesn't draw here, or NULL. */
  char last[160];
  const char* why;
  Shared* shared;
} State;

static void lock(Shared* r) {
#if defined(GPU_WGL)
  AcquireSRWLockExclusive(&r->lock);
#elif defined(GPU_DRAWS)
  pthread_mutex_lock(&r->lock);
#else
  (void)r;
#endif
}

static void unlock(Shared* r) {
#if defined(GPU_WGL)
  ReleaseSRWLockExclusive(&r->lock);
#elif defined(GPU_DRAWS)
  pthread_mutex_unlock(&r->lock);
#else
  (void)r;
#endif
}

#if defined(GPU_NSGL)
/* CGL's, from OpenGL.framework: declared here, as its headers declare
   OpenGL's types this page declares itself. */
typedef struct _CGLContextObject* CGLContextObj;
extern int CGLSetCurrentContext(CGLContextObj context);
extern int CGLLockContext(CGLContextObj context);
extern int CGLUnlockContext(CGLContextObj context);
extern int CGLFlushDrawable(CGLContextObj context);

static void objc_send(void* object, const char* selector) {
  ((void (*)(id, SEL))objc_msgSend)((id)object, sel_registerName(selector));
}
#endif

/* The page, or the thread, lets go of what they share. */
static void let_go(Shared* r) {
#if defined(GPU_DRAWS)
  lock(r);
  bool last = --r->holders == 0;
  unlock(r);
  if (!last) return;
#if defined(GPU_NSGL)
  if (r->context) objc_send(r->context, "release");
#endif
#if defined(GPU_EGL)
  free(r->x_name);
#endif
  mimiReleaseSurface(r->handle);
#if !defined(GPU_WGL)
  pthread_mutex_destroy(&r->lock);
#endif
#endif
  free(r);
}

/* Rust's {} of an f32 (1, 1.5), or its {:?} (1.0, 1.5). */
static void rust_float(char* out, size_t size, float v, bool debug) {
  if (isfinite(v) && v == truncf(v) && fabsf(v) < 1e16f) {
    snprintf(out, size, debug ? "%.1f" : "%.0f", v);
    ui_point(out);
    return;
  }
  for (int digits = 1; digits <= 9; digits++) {
    snprintf(out, size, "%.*g", digits, v);
    /* Read back in the locale it was written in, then given a point. */
    if (strtof(out, NULL) == v) {
      ui_point(out);
      return;
    }
  }
}

static void show_status(State* s) {
  char text[sizeof s->last + 160];
  if (s->why)
    snprintf(text, sizeof text, "%s. %s", s->last, s->why);
  else
    snprintf(text, sizeof text, "%s", s->last);
  mimiSetText(s->status, text);
  if (getenv("SHOWCASE_GPU_CHECK"))
    fprintf(stderr, "showcase: gpu surface: %s\n", text);
}

static void set_status(State* s, const char* text) {
  snprintf(s->last, sizeof s->last, "%s", text);
  show_status(s);
}

#if defined(GPU_DRAWS)

static bool should_stop(Shared* r) {
  lock(r);
  bool stop = r->stop;
  unlock(r);
  return stop;
}

static void error_posted(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Shared* r = user;
  if (r->state) {
    State* s = r->state;
    s->why = r->error;
    show_status(s);
  }
  let_go(r);
}

/* From the render thread: says on the status line, if the page is still
   there when it arrives, what it couldn't do. The post holds what's
   shared until then. None once the page has gone: the instance may be
   gone too. */
static void post_error(Shared* r, const char* text) {
  fprintf(stderr, "showcase: gpu surface: %s\n", text);
  lock(r);
  if (!r->stop) {
    snprintf(r->error, sizeof r->error, "%s", text);
    void* on = ui_on(error_posted, r);
    if (MIMI_SUCCEEDED(mimiPostEvent(r->instance, on)))
      r->holders++;
    else
      free(on);
  }
  unlock(r);
}

static void pause_frame(void) {
#if defined(GPU_WGL)
  Sleep(16);
#else
  struct timespec pause = {0, 16 * 1000 * 1000};
  nanosleep(&pause, NULL);
#endif
}

static MimiSurfaceSize surface_size(Shared* r) {
  MimiSurfaceSize size = {0, 0, 1};
  mimiGetSurfaceSize(r->handle, &size);
  return size;
}

/* OpenGL's types, constants and functions, declared here: the headers
   differ on each platform (GLES3 on Linux, 1.1's on Windows, OpenGL.
   framework's on macOS), and the functions are looked up at run time. */
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned int GLbitfield;
typedef float GLfloat;
typedef char GLchar;
typedef unsigned char GLubyte;
#if defined(_WIN32)
#define GLCALL __stdcall
#else
#define GLCALL
#endif

#define GL_TRIANGLES 0x0004
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_UNSIGNED_BYTE 0x1401
#define GL_HALF_FLOAT 0x140B
#define GL_RGBA 0x1908
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_LINEAR 0x2601
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA8 0x8058
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_RGBA16F 0x881A
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER 0x8D40

typedef struct {
  const GLubyte*(GLCALL* GetString)(GLenum name);
  void(GLCALL* Viewport)(GLint x, GLint y, GLsizei width, GLsizei height);
  void(GLCALL* ClearColor)(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
  void(GLCALL* Clear)(GLbitfield mask);
  GLuint(GLCALL* CreateShader)(GLenum kind);
  void(GLCALL* ShaderSource)(GLuint shader, GLsizei count,
                             const GLchar* const* strings,
                             const GLint* lengths);
  void(GLCALL* CompileShader)(GLuint shader);
  void(GLCALL* GetShaderiv)(GLuint shader, GLenum name, GLint* value);
  void(GLCALL* GetShaderInfoLog)(GLuint shader, GLsizei size, GLsizei* length,
                                 GLchar* log);
  void(GLCALL* DeleteShader)(GLuint shader);
  GLuint(GLCALL* CreateProgram)(void);
  void(GLCALL* AttachShader)(GLuint program, GLuint shader);
  void(GLCALL* LinkProgram)(GLuint program);
  void(GLCALL* GetProgramiv)(GLuint program, GLenum name, GLint* value);
  void(GLCALL* GetProgramInfoLog)(GLuint program, GLsizei size, GLsizei* length,
                                  GLchar* log);
  void(GLCALL* DeleteProgram)(GLuint program);
  void(GLCALL* UseProgram)(GLuint program);
  GLint(GLCALL* GetUniformLocation)(GLuint program, const GLchar* name);
  void(GLCALL* Uniform1i)(GLint location, GLint value);
  void(GLCALL* Uniform4fv)(GLint location, GLsizei count, const GLfloat* value);
  void(GLCALL* GenVertexArrays)(GLsizei count, GLuint* arrays);
  void(GLCALL* BindVertexArray)(GLuint array);
  void(GLCALL* DeleteVertexArrays)(GLsizei count, const GLuint* arrays);
  void(GLCALL* GenTextures)(GLsizei count, GLuint* textures);
  void(GLCALL* BindTexture)(GLenum target, GLuint texture);
  void(GLCALL* TexImage2D)(GLenum target, GLint level, GLint format,
                           GLsizei width, GLsizei height, GLint border,
                           GLenum pixel_format, GLenum type,
                           const void* pixels);
  void(GLCALL* TexParameteri)(GLenum target, GLenum name, GLint value);
  void(GLCALL* DeleteTextures)(GLsizei count, const GLuint* textures);
  void(GLCALL* ActiveTexture)(GLenum unit);
  void(GLCALL* GenFramebuffers)(GLsizei count, GLuint* framebuffers);
  void(GLCALL* BindFramebuffer)(GLenum target, GLuint framebuffer);
  void(GLCALL* FramebufferTexture2D)(GLenum target, GLenum attachment,
                                     GLenum texture_target, GLuint texture,
                                     GLint level);
  GLenum(GLCALL* CheckFramebufferStatus)(GLenum target);
  void(GLCALL* DeleteFramebuffers)(GLsizei count, const GLuint* framebuffers);
  void(GLCALL* DrawArrays)(GLenum mode, GLint first, GLsizei count);
  void(GLCALL* ReadPixels)(GLint x, GLint y, GLsizei width, GLsizei height,
                           GLenum format, GLenum type, void* pixels);
} Gl;

typedef void (*GlProc)(void);

/* The platform's context on the surface, made and used on the render
   thread. */
typedef struct {
#if defined(GPU_EGL)
  EGLDisplay display;
  EGLContext context;
  EGLSurface surface;
  struct wl_egl_window* wayland;
  Display* x;
  Window x_window;
#elif defined(GPU_WGL)
  HDC dc;
  HGLRC context;
  HWND window;
#elif defined(GPU_NSGL)
  CGLContextObj cgl;
#endif
} Context;

#if defined(GPU_EGL)

/* GLSL ES 3.00, at full precision: the ink holds more than lowp's 2. */
static const char glsl_version[] =
    "#version 300 es\n"
    "precision highp float;\n"
    "precision highp int;\n"
    "precision highp sampler2D;\n";

#if !defined(EGL_PLATFORM_XCB_EXT)
#define EGL_PLATFORM_XCB_EXT 0x31DC
#endif

static GlProc gl_proc(const char* name) {
  return (GlProc)eglGetProcAddress(name);
}

static const char* context_make(Shared* r, Context* c, MimiSurfaceSize size) {
  PFNEGLGETPLATFORMDISPLAYEXTPROC get_display =
      (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress(
          "eglGetPlatformDisplayEXT");
  PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC create_surface =
      (PFNEGLCREATEPLATFORMWINDOWSURFACEEXTPROC)eglGetProcAddress(
          "eglCreatePlatformWindowSurfaceEXT");
  if (!get_display || !create_surface) return "EGL has no platform displays";
  void* native_display;
  void* window;
  if (r->platform == EGL_PLATFORM_WAYLAND_KHR) {
    native_display = r->wayland.display;
    c->wayland = wl_egl_window_create(r->wayland.surface, (int)size.width,
                                      (int)size.height);
    window = c->wayland;
  } else if (r->platform == EGL_PLATFORM_XCB_EXT) {
    native_display = r->xcb.connection;
    /* XCB's window is a pointer to its xcb_window_t. */
    window = &r->xcb.window;
  } else {
    /* Xlib's: a connection of its own to the same display, and a pointer
       to the Window. */
    c->x = XOpenDisplay(r->x_name);
    if (!c->x) return "Xlib couldn't open the display";
    native_display = c->x;
    c->x_window = (Window)r->x_window;
    window = &c->x_window;
  }
  c->display = get_display(r->platform, native_display, NULL);
  EGLint major, minor;
  if (c->display == EGL_NO_DISPLAY ||
      !eglInitialize(c->display, &major, &minor))
    return "EGL couldn't start on this display";
  eglBindAPI(EGL_OPENGL_ES_API);
  const EGLint config_attributes[] = {EGL_SURFACE_TYPE,
                                      EGL_WINDOW_BIT,
                                      EGL_RENDERABLE_TYPE,
                                      EGL_OPENGL_ES3_BIT,
                                      EGL_RED_SIZE,
                                      8,
                                      EGL_GREEN_SIZE,
                                      8,
                                      EGL_BLUE_SIZE,
                                      8,
                                      EGL_NONE};
  EGLConfig config;
  EGLint configs = 0;
  if (!eglChooseConfig(c->display, config_attributes, &config, 1, &configs) ||
      configs < 1)
    return "EGL has no OpenGL ES 3 configuration here";
  const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  c->context =
      eglCreateContext(c->display, config, EGL_NO_CONTEXT, context_attributes);
  if (c->context == EGL_NO_CONTEXT)
    return "EGL couldn't make an OpenGL ES 3 context";
  c->surface = create_surface(c->display, config, window, NULL);
  if (c->surface == EGL_NO_SURFACE ||
      !eglMakeCurrent(c->display, c->surface, c->surface, c->context))
    return "EGL couldn't make a surface here";
  eglSwapInterval(c->display, 1);
  return NULL;
}

static void context_resize(Context* c, MimiSurfaceSize size) {
  if (c->wayland)
    wl_egl_window_resize(c->wayland, (int)size.width, (int)size.height, 0, 0);
}

static void context_begin(Context* c) { (void)c; }

static void context_swap(Context* c) { eglSwapBuffers(c->display, c->surface); }

static void context_destroy(Context* c) {
  if (c->display != EGL_NO_DISPLAY) {
    eglMakeCurrent(c->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (c->surface != EGL_NO_SURFACE) eglDestroySurface(c->display, c->surface);
    if (c->context != EGL_NO_CONTEXT) eglDestroyContext(c->display, c->context);
    eglTerminate(c->display);
  }
  if (c->wayland) wl_egl_window_destroy(c->wayland);
  if (c->x) XCloseDisplay(c->x);
}

#elif defined(GPU_WGL)

static const char glsl_version[] = "#version 330 core\n";

#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001

static GlProc gl_proc(const char* name) {
  PROC proc = wglGetProcAddress(name);
  /* OpenGL 1.1's are opengl32.dll's own; some drivers give 1, 2, 3 or -1
     for what they don't have. */
  intptr_t value = (intptr_t)proc;
  if (value == 0 || value == 1 || value == 2 || value == 3 || value == -1)
    proc = GetProcAddress(GetModuleHandleA("opengl32.dll"), name);
  return (GlProc)proc;
}

static const char* context_make(Shared* r, Context* c, MimiSurfaceSize size) {
  (void)size;
  c->window = r->window;
  c->dc = GetDC(c->window);
  if (!c->dc) return "Windows gave no device context for the surface";
  PIXELFORMATDESCRIPTOR format = {
      .nSize = sizeof format,
      .nVersion = 1,
      .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
      .iPixelType = PFD_TYPE_RGBA,
      .cColorBits = 32,
      .cAlphaBits = 8,
      .iLayerType = PFD_MAIN_PLANE};
  int chosen = ChoosePixelFormat(c->dc, &format);
  if (!chosen || !SetPixelFormat(c->dc, chosen, &format))
    return "WGL has no pixel format for the surface";
  /* A context of the old kind, to ask for a core one. */
  HGLRC legacy = wglCreateContext(c->dc);
  if (!legacy || !wglMakeCurrent(c->dc, legacy))
    return "WGL couldn't make a context";
  typedef HGLRC(WINAPI * CreateContextAttribs)(HDC, HGLRC, const int*);
  typedef BOOL(WINAPI * SwapInterval)(int);
  CreateContextAttribs create = (CreateContextAttribs)(GlProc)wglGetProcAddress(
      "wglCreateContextAttribsARB");
  const int attributes[] = {WGL_CONTEXT_MAJOR_VERSION_ARB,
                            3,
                            WGL_CONTEXT_MINOR_VERSION_ARB,
                            3,
                            WGL_CONTEXT_PROFILE_MASK_ARB,
                            WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
                            0};
  c->context = create ? create(c->dc, NULL, attributes) : NULL;
  wglMakeCurrent(NULL, NULL);
  wglDeleteContext(legacy);
  if (!c->context || !wglMakeCurrent(c->dc, c->context))
    return "WGL couldn't make an OpenGL 3.3 core context";
  SwapInterval interval =
      (SwapInterval)(GlProc)wglGetProcAddress("wglSwapIntervalEXT");
  if (interval) interval(1);
  return NULL;
}

/* The window's own size is the framebuffer's. */
static void context_resize(Context* c, MimiSurfaceSize size) {
  (void)c;
  (void)size;
}

static void context_begin(Context* c) { (void)c; }

static void context_swap(Context* c) { SwapBuffers(c->dc); }

static void context_destroy(Context* c) {
  wglMakeCurrent(NULL, NULL);
  if (c->context) wglDeleteContext(c->context);
  if (c->dc) ReleaseDC(c->window, c->dc);
}

#elif defined(GPU_NSGL)

static const char glsl_version[] = "#version 410 core\n";

static GlProc gl_proc(const char* name) {
  void* symbol = dlsym(RTLD_DEFAULT, name);
  GlProc proc;
  memcpy(&proc, &symbol, sizeof proc);
  return proc;
}

/* On the UI thread, as AppKit asks: a 4.1 core context on the view, at
   its pixels, swapping at the display's pace. */
static void* nsgl_make(void* view) {
  Class format_class = objc_getClass("NSOpenGLPixelFormat");
  Class context_class = objc_getClass("NSOpenGLContext");
  if (!format_class || !context_class) return NULL;
  /* NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion4_1Core,
     NSOpenGLPFAColorSize, NSOpenGLPFAAlphaSize, NSOpenGLPFADoubleBuffer,
     NSOpenGLPFAAccelerated. */
  const uint32_t attributes[] = {99, 0x4100, 8, 24, 11, 8, 5, 73, 0};
  id format = ((id (*)(id, SEL))objc_msgSend)((id)format_class,
                                              sel_registerName("alloc"));
  format = ((id (*)(id, SEL, const uint32_t*))objc_msgSend)(
      format, sel_registerName("initWithAttributes:"), attributes);
  if (!format) return NULL;
  id context = ((id (*)(id, SEL))objc_msgSend)((id)context_class,
                                               sel_registerName("alloc"));
  context = ((id (*)(id, SEL, id, id))objc_msgSend)(
      context, sel_registerName("initWithFormat:shareContext:"), format, nil);
  objc_send(format, "release");
  if (!context) return NULL;
  ((void (*)(id, SEL, BOOL))objc_msgSend)(
      (id)view, sel_registerName("setWantsBestResolutionOpenGLSurface:"), YES);
  ((void (*)(id, SEL, id))objc_msgSend)(context, sel_registerName("setView:"),
                                        (id)view);
  /* NSOpenGLContextParameterSwapInterval. */
  const int one = 1;
  ((void (*)(id, SEL, const int*, long))objc_msgSend)(
      context, sel_registerName("setValues:forParameter:"), &one, 222);
  return context;
}

static const char* context_make(Shared* r, Context* c, MimiSurfaceSize size) {
  (void)size;
  c->cgl = r->cgl;
  if (CGLSetCurrentContext(c->cgl) != 0)
    return "CGL couldn't make the context current";
  return NULL;
}

/* The UI thread updates the context as the view resizes. */
static void context_resize(Context* c, MimiSurfaceSize size) {
  (void)c;
  (void)size;
}

static void context_begin(Context* c) { CGLLockContext(c->cgl); }

static void context_swap(Context* c) {
  CGLFlushDrawable(c->cgl);
  CGLUnlockContext(c->cgl);
}

static void context_destroy(Context* c) {
  (void)c;
  CGLSetCurrentContext(NULL);
}

#endif

static bool gl_load(void* slot, const char* name) {
  GlProc proc = gl_proc(name);
  if (!proc) fprintf(stderr, "showcase: gpu surface: no %s\n", name);
  memcpy(slot, &proc, sizeof proc);
  return proc != NULL;
}

static bool gl_load_all(Gl* gl) {
  bool ok = true;
#define LOAD(f) ok = gl_load(&gl->f, "gl" #f) && ok
  LOAD(GetString);
  LOAD(Viewport);
  LOAD(ClearColor);
  LOAD(Clear);
  LOAD(CreateShader);
  LOAD(ShaderSource);
  LOAD(CompileShader);
  LOAD(GetShaderiv);
  LOAD(GetShaderInfoLog);
  LOAD(DeleteShader);
  LOAD(CreateProgram);
  LOAD(AttachShader);
  LOAD(LinkProgram);
  LOAD(GetProgramiv);
  LOAD(GetProgramInfoLog);
  LOAD(DeleteProgram);
  LOAD(UseProgram);
  LOAD(GetUniformLocation);
  LOAD(Uniform1i);
  LOAD(Uniform4fv);
  LOAD(GenVertexArrays);
  LOAD(BindVertexArray);
  LOAD(DeleteVertexArrays);
  LOAD(GenTextures);
  LOAD(BindTexture);
  LOAD(TexImage2D);
  LOAD(TexParameteri);
  LOAD(DeleteTextures);
  LOAD(ActiveTexture);
  LOAD(GenFramebuffers);
  LOAD(BindFramebuffer);
  LOAD(FramebufferTexture2D);
  LOAD(CheckFramebufferStatus);
  LOAD(DeleteFramebuffers);
  LOAD(DrawArrays);
  LOAD(ReadPixels);
#undef LOAD
  return ok;
}

static GLuint compile(const Gl* gl, GLenum kind, const char* pass) {
  const GLchar* sources[2 + UI_LEN(gpu_scene_fragment)];
  GLsizei count = 0;
  sources[count++] = glsl_version;
  if (kind == GL_VERTEX_SHADER) {
    sources[count++] = gpu_scene_vertex;
  } else {
    sources[count++] = pass;
    for (size_t i = 0; i < UI_LEN(gpu_scene_fragment); i++)
      sources[count++] = gpu_scene_fragment[i];
  }
  GLuint shader = gl->CreateShader(kind);
  gl->ShaderSource(shader, count, sources, NULL);
  gl->CompileShader(shader);
  GLint compiled = 0;
  gl->GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
  if (!compiled) {
    char log[2048] = "";
    gl->GetShaderInfoLog(shader, sizeof log, NULL, log);
    fprintf(stderr, "showcase: gpu surface: %s", log);
    gl->DeleteShader(shader);
    return 0;
  }
  return shader;
}

/* A pass's program, and where its params go. */
typedef struct {
  GLuint program;
  GLint params[10];
} Pass;

static const char* const param_names[10] = {
    "params.eye",    "params.right", "params.up",    "params.forward",
    "params.spin0",  "params.spin1", "params.spin2", "params.size",
    "params.stroke", "params.planet"};

static bool pass_make(const Gl* gl, Pass* p, const char* define) {
  GLuint vertex = compile(gl, GL_VERTEX_SHADER, NULL);
  GLuint fragment = compile(gl, GL_FRAGMENT_SHADER, define);
  if (!vertex || !fragment) return false;
  p->program = gl->CreateProgram();
  gl->AttachShader(p->program, vertex);
  gl->AttachShader(p->program, fragment);
  gl->LinkProgram(p->program);
  gl->DeleteShader(vertex);
  gl->DeleteShader(fragment);
  GLint linked = 0;
  gl->GetProgramiv(p->program, GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[2048] = "";
    gl->GetProgramInfoLog(p->program, sizeof log, NULL, log);
    fprintf(stderr, "showcase: gpu surface: %s", log);
    return false;
  }
  gl->UseProgram(p->program);
  gl->Uniform1i(gl->GetUniformLocation(p->program, "ink"), 0);
  for (int i = 0; i < 10; i++)
    p->params[i] = gl->GetUniformLocation(p->program, param_names[i]);
  return true;
}

static void pass_draw(const Gl* gl, const Pass* p, const float values[40],
                      GLuint ink) {
  gl->UseProgram(p->program);
  for (int i = 0; i < 10; i++) gl->Uniform4fv(p->params[i], 1, values + i * 4);
  gl->ActiveTexture(GL_TEXTURE0);
  gl->BindTexture(GL_TEXTURE_2D, ink);
  gl->DrawArrays(GL_TRIANGLES, 0, 3);
}

/* The trail's two textures, each drawn to from the other, at half the
   surface's pixels. */
typedef struct {
  MimiSurfaceSize size;
  GLsizei width, height;
  GLuint textures[2], framebuffers[2];
} Trail;

static void trail_free(const Gl* gl, Trail* t) {
  if (t->textures[0]) gl->DeleteTextures(2, t->textures);
  if (t->framebuffers[0]) gl->DeleteFramebuffers(2, t->framebuffers);
  memset(t, 0, sizeof *t);
}

/* Half floats where they can be drawn to; false where they can't. */
static bool trail_make(const Gl* gl, Trail* t, MimiSurfaceSize size,
                       bool half) {
  trail_free(gl, t);
  t->size = size;
  t->width = (GLsizei)((size.width + 1) / 2);
  t->height = (GLsizei)((size.height + 1) / 2);
  gl->GenTextures(2, t->textures);
  gl->GenFramebuffers(2, t->framebuffers);
  bool complete = true;
  for (int i = 0; i < 2; i++) {
    gl->BindTexture(GL_TEXTURE_2D, t->textures[i]);
    gl->TexImage2D(GL_TEXTURE_2D, 0, half ? GL_RGBA16F : GL_RGBA8, t->width,
                   t->height, 0, GL_RGBA,
                   half ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE, NULL);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl->BindFramebuffer(GL_FRAMEBUFFER, t->framebuffers[i]);
    gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_2D, t->textures[i], 0);
    complete = complete && gl->CheckFramebufferStatus(GL_FRAMEBUFFER) ==
                               GL_FRAMEBUFFER_COMPLETE;
    /* No ink yet. */
    gl->Viewport(0, 0, t->width, t->height);
    gl->ClearColor(0, 0, 0, 1);
    gl->Clear(GL_COLOR_BUFFER_BIT);
  }
  gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
  return complete;
}

static bool same_size(MimiSurfaceSize a, MimiSurfaceSize b) {
  return a.width == b.width && a.height == b.height && a.scale == b.scale;
}

/* Draws on the surface, a frame at a time at the display's pace, until
   the page goes. */
static void draw(Shared* r) {
  /* Its first size comes after it's ready: a surface made at none would
     be a pixel until its first resize shows, a frame or two later. */
  MimiSurfaceSize size = surface_size(r);
  while ((size.width < 1 || size.height < 1) && !should_stop(r)) {
    pause_frame();
    size = surface_size(r);
  }
  if (should_stop(r)) return;
  Context context;
  memset(&context, 0, sizeof context);
  Gl gl;
  Pass trail_pass = {0}, scene_pass = {0};
  Trail trail;
  memset(&trail, 0, sizeof trail);
  GLuint vertex_array = 0;
  const char* error = context_make(r, &context, size);
  if (!error && !gl_load_all(&gl)) error = "OpenGL lacks a function it needs";
  if (!error && (!pass_make(&gl, &trail_pass, "#define TRAIL\n") ||
                 !pass_make(&gl, &scene_pass, "#define SCENE\n")))
    error = "OpenGL couldn't build the scene's shaders";
  if (error) {
    post_error(r, error);
    context_destroy(&context);
    return;
  }
  const char* log = getenv("GPU_SURFACE_LOG");
  if (log)
    fprintf(stderr, "showcase: gpu surface: %s, %s\n",
            (const char*)gl.GetString(GL_RENDERER),
            (const char*)gl.GetString(GL_VERSION));
  /* A core context draws only with a vertex array bound, even one with
     nothing in it. */
  gl.GenVertexArrays(1, &vertex_array);
  gl.BindVertexArray(vertex_array);

  bool check = getenv("SHOWCASE_GPU_CHECK") != NULL, checked = false;
  bool half = true;
  MimiSurfaceSize configured = {0, 0, 0};
  int newest = 0;
  double start = seconds(), last = start, since = start;
  unsigned frames = 0;
  while (!should_stop(r)) {
    size = surface_size(r);
    if (size.width < 1 || size.height < 1) {
      pause_frame();
      continue;
    }
    context_begin(&context);
    if (!same_size(size, configured)) {
      context_resize(&context, size);
      configured = size;
    }
    if (!same_size(trail.size, size) && !trail_make(&gl, &trail, size, half)) {
      half = false;
      fprintf(stderr,
              "showcase: gpu surface: no half floats to draw to: the ink is "
              "8 bits\n");
      trail_make(&gl, &trail, size, half);
    }
    double now = seconds();
    /* A long pause (hidden, or dragged) doesn't jump the world on. */
    float dt = fminf((float)(now - last), 0.1f);
    last = now;
    float values[40];
    lock(r);
    step(&r->world, dt);
    params(&r->world, size, (float)(now - start), dt, values);
    unlock(r);
    newest = 1 - newest;
    gl.BindFramebuffer(GL_FRAMEBUFFER, trail.framebuffers[newest]);
    gl.Viewport(0, 0, trail.width, trail.height);
    pass_draw(&gl, &trail_pass, values, trail.textures[1 - newest]);
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    gl.Viewport(0, 0, (GLsizei)size.width, (GLsizei)size.height);
    pass_draw(&gl, &scene_pass, values, trail.textures[newest]);
    /* The first frame: a hidden window gets few at the display's pace. */
    if (check && !checked) {
      checked = true;
      unsigned char pixel[4] = {0};
      gl.ReadPixels((GLint)size.width / 2, (GLint)size.height / 2, 1, 1,
                    GL_RGBA, GL_UNSIGNED_BYTE, pixel);
      fprintf(stderr,
              "showcase: gpu surface drew %ux%u, its middle #%02x%02x%02x\n",
              (unsigned)size.width, (unsigned)size.height, pixel[0], pixel[1],
              pixel[2]);
    }
    context_swap(&context);
    if (log && ++frames == 120) {
      char scale_text[32];
      rust_float(scale_text, sizeof scale_text, size.scale, false);
      double end = seconds();
      char rate[32];
      snprintf(rate, sizeof rate, "%.1f", frames / (end - since));
      fprintf(stderr, "%u \xC3\x97 %u @%sx: %s frames a second\n",
              (unsigned)size.width, (unsigned)size.height, scale_text,
              ui_point(rate));
      frames = 0;
      since = end;
    }
  }
  trail_free(&gl, &trail);
  gl.DeleteVertexArrays(1, &vertex_array);
  gl.DeleteProgram(trail_pass.program);
  gl.DeleteProgram(scene_pass.program);
  context_destroy(&context);
}

/* The render thread: draws until the page goes, then lets go. */
#if defined(GPU_WGL)
static DWORD WINAPI render(void* user) {
  draw(user);
  let_go(user);
  return 0;
}
#else
static void* render(void* user) {
  draw(user);
  let_go(user);
  return NULL;
}
#endif

#if defined(GPU_EGL)
/* Whether EGL's client extensions name `name`. */
static bool egl_has(const char* name) {
  const char* all = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
  size_t n = strlen(name);
  for (const char* at = all; at && (at = strstr(at, name)); at += n)
    if ((at == all || at[-1] == ' ') && (at[n] == ' ' || at[n] == '\0'))
      return true;
  return false;
}

/* The surface's handles, for EGL: Wayland's, XCB's or Xlib's, as the
   surface says it has; why it can't draw, or NULL. */
static const char* egl_handles(Shared* r, MimiNode node) {
  ui_check(mimiAcquireSurface(node, &r->handle), "acquire the surface");
  MimiSurfacePlatform platform = MIMI_SURFACE_PLATFORM_UNKNOWN;
  ui_check(mimiGetSurfacePlatform(r->handle, &platform), "surface platform");
  if (platform == MIMI_SURFACE_PLATFORM_WAYLAND) {
    PFN_mimiGetWaylandSurfaceROP wayland =
        (PFN_mimiGetWaylandSurfaceROP)ui_proc(node, "mimiGetWaylandSurfaceROP");
    if (!wayland) return "This library has no Wayland surfaces";
    r->platform = EGL_PLATFORM_WAYLAND_KHR;
    r->wayland.type = MIMI_TYPE_WAYLAND_SURFACE_ROP;
    ui_check(wayland(r->handle, &r->wayland), "Wayland handles");
    return NULL;
  }
  bool xlib =
      egl_has("EGL_KHR_platform_x11") || egl_has("EGL_EXT_platform_x11");
  if (platform == MIMI_SURFACE_PLATFORM_XCB) {
    PFN_mimiGetXcbSurfaceROP xcb =
        (PFN_mimiGetXcbSurfaceROP)ui_proc(node, "mimiGetXcbSurfaceROP");
    if (!xcb) return "This library has no XCB surfaces";
    r->xcb.type = MIMI_TYPE_XCB_SURFACE_ROP;
    ui_check(xcb(r->handle, &r->xcb), "XCB handles");
    if (egl_has("EGL_EXT_platform_xcb")) {
      r->platform = EGL_PLATFORM_XCB_EXT;
      return NULL;
    }
    if (!xlib) return "EGL here draws on neither XCB nor Xlib";
    /* The same window, through Xlib, on the display XCB's connection
       is to: $DISPLAY's. */
    r->platform = EGL_PLATFORM_X11_KHR;
    r->x_window = r->xcb.window;
    return NULL;
  }
  if (platform == MIMI_SURFACE_PLATFORM_XLIB) {
    PFN_mimiGetXlibSurfaceROP get =
        (PFN_mimiGetXlibSurfaceROP)ui_proc(node, "mimiGetXlibSurfaceROP");
    if (!get) return "This library has no Xlib surfaces";
    if (!xlib) return "EGL here doesn't draw on Xlib";
    MimiXlibSurfaceROP handles = {.type = MIMI_TYPE_XLIB_SURFACE_ROP};
    ui_check(get(r->handle, &handles), "Xlib handles");
    /* The render thread opens its own connection to the same display:
       the platform's isn't its to use from another thread. */
    const char* name = XDisplayString((Display*)handles.display);
    r->x_name = name ? strdup(name) : NULL;
    r->platform = EGL_PLATFORM_X11_KHR;
    r->x_window = handles.window;
    return NULL;
  }
  return "This surface's platform has nothing for EGL to draw on";
}
#endif

/* The surface's handles, for the platform the build is for; why it can't
   draw, or NULL. */
static const char* handles(Shared* r, MimiNode node) {
#if defined(GPU_EGL)
  return egl_handles(r, node);
#elif defined(GPU_WGL)
  PFN_mimiGetWin32SurfaceROP win32 =
      (PFN_mimiGetWin32SurfaceROP)ui_proc(node, "mimiGetWin32SurfaceROP");
  if (!win32) return "This library has no Win32 surfaces";
  ui_check(mimiAcquireSurface(node, &r->handle), "acquire the surface");
  MimiWin32SurfaceROP handles = {.type = MIMI_TYPE_WIN32_SURFACE_ROP};
  ui_check(win32(r->handle, &handles), "Win32 handles");
  r->window = handles.hwnd;
  return NULL;
#elif defined(GPU_NSGL)
  PFN_mimiGetAppKitSurfaceROP appkit =
      (PFN_mimiGetAppKitSurfaceROP)ui_proc(node, "mimiGetAppKitSurfaceROP");
  if (!appkit) return "This library has no AppKit surfaces";
  ui_check(mimiAcquireSurface(node, &r->handle), "acquire the surface");
  MimiAppKitSurfaceROP handles = {.type = MIMI_TYPE_APP_KIT_SURFACE_ROP};
  ui_check(appkit(r->handle, &handles), "AppKit handles");
  r->context = nsgl_make(handles.view);
  if (!r->context) return "AppKit couldn't make an OpenGL 4.1 context";
  r->cgl = ((void* (*)(id, SEL))objc_msgSend)(
      (id)r->context, sel_registerName("CGLContextObj"));
  return NULL;
#endif
}

static void start(State* s, MimiNode node) {
  Shared* r = s->shared;
  s->why = handles(r, node);
  if (s->why) {
    show_status(s);
    return;
  }
  r->instance = ui_instance(node);
  r->state = s;
  /* Before it starts: it may be done before this returns. */
  lock(r);
  r->holders++;
  unlock(r);
#if defined(GPU_WGL)
  HANDLE thread = CreateThread(NULL, 0, render, r, 0, NULL);
  bool started = thread != NULL;
  if (started) CloseHandle(thread);
#else
  pthread_t thread;
  bool started = pthread_create(&thread, NULL, render, r) == 0;
  if (started) pthread_detach(thread);
#endif
  if (!started) {
    lock(r);
    r->holders--;
    unlock(r);
    s->why = "The render thread couldn't start";
    show_status(s);
  }
}

#endif

/* A pointer button as Rust's MouseButton debug-prints it. */
static void button_name(const MimiEventDataSurfaceButton* button, char* out,
                        size_t size) {
  static const char* const names[] = {"Primary", "Secondary", "Middle", "Back",
                                      "Forward"};
  if (button->button >= MIMI_MOUSE_BUTTON_PRIMARY &&
      button->button <= MIMI_MOUSE_BUTTON_FORWARD)
    snprintf(out, size, "%s",
             names[button->button - MIMI_MOUSE_BUTTON_PRIMARY]);
  else
    snprintf(out, size, "Other(%u)", (unsigned)button->otherButton);
}

static void capture(State* s, MimiBool32 on) {
  s->captured = on;
  mimiSetPointerLock(s->surface, on);
  mimiSetKeyboardGrab(s->surface, on);
  mimiSetText(s->hint,
              on ? "WASD flies, the mouse looks; Control+Option lets go"
                 : "Drag the cube to spin it; click space to fly");
  lock(s->shared);
  world_capture(&s->shared->world, on);
  unlock(s->shared);
}

static void key_event(State* s, const MimiEventDataSurfaceKey* key) {
  World* w = &s->shared->world;
  bool known = key->keyCode >= 0 && key->keyCode < KEYS;
  if (known) s->held[key->keyCode] = key->pressed;
  lock(s->shared);
  if (known) w->held[key->keyCode] = key->pressed;
  unlock(s->shared);
  bool control = s->held[MIMI_KEY_CODE_CONTROL_LEFT] ||
                 s->held[MIMI_KEY_CODE_CONTROL_RIGHT];
  bool alt =
      s->held[MIMI_KEY_CODE_ALT_LEFT] || s->held[MIMI_KEY_CODE_ALT_RIGHT];
  if (control && alt && s->captured) capture(s, MIMI_FALSE);
  char name[MIMI_MAX_KEY_CODE_STRING_SIZE], text[64];
  ui_check(mimiKeyCodeToString(key->keyCode, name), "key name");
  snprintf(text, sizeof text, "%s %s", name,
           key->repeat    ? "repeats"
           : key->pressed ? "down"
                          : "up");
  set_status(s, text);
}

static void button_event(State* s, const MimiEventDataSurfaceButton* button) {
  char name[32], text[64];
  button_name(button, name, sizeof name);
  snprintf(text, sizeof text, "%s %s", name, button->pressed ? "down" : "up");
  set_status(s, text);
  Vec2 at = {button->position.x, button->position.y};
  World* w = &s->shared->world;
  lock(s->shared);
  bool missed = false;
  if (button->pressed && !w->captured &&
      button->button == MIMI_MOUSE_BUTTON_PRIMARY)
    missed = !press(w, at);
  else if (!button->pressed)
    w->grabbed = false;
  unlock(s->shared);
  if (missed) capture(s, MIMI_TRUE);
}

static void scroll_event(State* s, const MimiEventDataSurfaceScroll* scroll) {
  char x[32], y[32], text[96];
  rust_float(x, sizeof x, scroll->delta.x, true);
  rust_float(y, sizeof y, scroll->delta.y, true);
  snprintf(text, sizeof text, "%s { x: %s, y: %s }",
           scroll->unit == MIMI_SCROLL_UNIT_POINTS ? "Points" : "Lines", x, y);
  set_status(s, text);
}

/* The surface's input, as the Rust page takes it. */
static void input_event(State* s, const MimiEventDataBaseHeader* event) {
  const MimiEventDataSurfaceKey* key = mimiEventAsSurfaceKey(event);
  const MimiEventDataSurfacePointerMoved* moved =
      mimiEventAsSurfacePointerMoved(event);
  const MimiEventDataSurfaceButton* button = mimiEventAsSurfaceButton(event);
  const MimiEventDataSurfaceMotion* motion = mimiEventAsSurfaceMotion(event);
  const MimiEventDataSurfaceRawMotion* raw = mimiEventAsSurfaceRawMotion(event);
  const MimiEventDataSurfaceScroll* scroll = mimiEventAsSurfaceScroll(event);
  World* w = &s->shared->world;
  if (moved) {
    lock(s->shared);
    pointer_moved(w, (Vec2){moved->position.x, moved->position.y});
    unlock(s->shared);
  } else if (motion) {
    lock(s->shared);
    if (!w->raw) look(w, motion->delta.x, motion->delta.y);
    unlock(s->shared);
  } else if (raw) {
    lock(s->shared);
    w->raw = true;
    look(w, raw->delta.x, raw->delta.y);
    unlock(s->shared);
    char text[96];
    snprintf(text, sizeof text, "Raw motion %+.0f %+.0f", raw->delta.x,
             raw->delta.y);
    set_status(s, text);
  } else if (button) {
    button_event(s, button);
  } else if (key) {
    key_event(s, key);
  } else if (scroll) {
    scroll_event(s, scroll);
  } else if (mimiEventAsSurfacePointerLeft(event)) {
    lock(s->shared);
    w->pointed = false;
    w->hover = false;
    unlock(s->shared);
  }
}

static void surface_event(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  State* s = user;
  const MimiEventDataSurfaceResized* resized = mimiEventAsSurfaceResized(event);
  if (mimiEventAsSurfaceReady(event)) {
#if defined(GPU_DRAWS)
    start(s, node);
#else
    (void)node;
    s->why = "This build found no EGL to draw with";
    show_status(s);
#endif
  } else if (resized) {
    MimiSurfaceSize size = resized->size;
    float scale = size.scale > 0 ? size.scale : 1;
    lock(s->shared);
    s->shared->world.view = (Vec2){size.width / scale, size.height / scale};
    unlock(s->shared);
#if defined(GPU_NSGL)
    /* AppKit's context follows its view on the UI thread, while the
       render thread is between frames. */
    if (s->shared->cgl) {
      CGLLockContext(s->shared->cgl);
      objc_send(s->shared->context, "update");
      CGLUnlockContext(s->shared->cgl);
    }
#endif
    char scale_text[32], text[96];
    rust_float(scale_text, sizeof scale_text, size.scale, false);
    snprintf(text, sizeof text, "%u \xC3\x97 %u pixels at %sx",
             (unsigned)size.width, (unsigned)size.height, scale_text);
    set_status(s, text);
  } else if (mimiEventAsPointerLockEnded(event) ||
             mimiEventAsKeyboardGrabEnded(event)) {
    /* The platform let go: so does the page. */
    if (s->captured) capture(s, MIMI_FALSE);
  } else {
    input_event(s, event);
  }
}

/* A 17 x 17 cross, black on white, pointing with its middle. */
static void cross_cursor(State* s) {
  enum { SIDE = 17 };
  uint8_t rgba[SIDE * SIDE * 4];
  memset(rgba, 0, sizeof rgba);
  static const int around[5][3] = {
      {-1, 0, 255}, {1, 0, 255}, {0, -1, 255}, {0, 1, 255}, {0, 0, 0}};
  for (int i = 0; i < SIDE; i++) {
    const int lines[2][2] = {{i, SIDE / 2}, {SIDE / 2, i}};
    for (int l = 0; l < 2; l++) {
      for (int k = 0; k < 5; k++) {
        int x = lines[l][0] + around[k][0], y = lines[l][1] + around[k][1];
        uint8_t shade = (uint8_t)around[k][2];
        if (x < 0 || x >= SIDE || y < 0 || y >= SIDE) continue;
        uint8_t* at = rgba + (y * SIDE + x) * 4;
        /* The black line wins over its neighbours' white edge. */
        if (at[3] == 0 || shade == 0) {
          at[0] = at[1] = at[2] = shade;
          at[3] = 255;
        }
      }
    }
  }
  MimiImagePixels pixels = {.type = MIMI_TYPE_IMAGE_PIXELS,
                            .width = SIDE,
                            .height = SIDE,
                            .rowPitch = SIDE * 4,
                            .scale = 1,
                            .data = rgba};
  float middle = SIDE / 2 + 0.5f;
  mimiSetCursorImage(s->surface, &pixels, (MimiOffset2Df){middle, middle});
}

static void cursor_chosen(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  if (chosen->index == 2)
    cross_cursor(s);
  else
    mimiSetCursor(s->surface, chosen->index == 1 ? MIMI_CURSOR_HIDDEN
                                                 : MIMI_CURSOR_DEFAULT);
}

static void speed_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  lock(s->shared);
  s->shared->world.speed = (float)changed->value;
  unlock(s->shared);
}

static void full_screen_toggled(void* user, MimiNode node,
                                const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  s->made_full_screen = s->made_full_screen || toggled->checked;
  mimiSetFullScreen(showcase_window(s->app), toggled->checked);
}

/* The window's events: the platform's own way out unchecks the box. */
static void window_event(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataWindowFullScreenChanged* changed =
      mimiEventAsWindowFullScreenChanged(event);
  if (changed) mimiSetChecked(s->full_screen, changed->fullScreen);
}

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  Shared* r = s->shared;
  /* The thread, if any, stops at its next frame. */
#if defined(GPU_DRAWS)
  lock(r);
  r->stop = true;
  r->state = NULL;
  unlock(r);
#endif
#if defined(GPU_NSGL)
  /* Off the view, which goes with the node, between frames. */
  if (r->cgl) {
    CGLLockContext(r->cgl);
    objc_send(r->context, "clearDrawable");
    CGLUnlockContext(r->cgl);
  }
#endif
  let_go(r);
  if (s->made_full_screen)
    mimiSetFullScreen(showcase_window(s->app), MIMI_FALSE);
}

void page_gpu_surface(Showcase* app, MimiNode parent) {
  State* s = ui_new(sizeof *s);
  s->app = app;
  Shared* r = s->shared = ui_new(sizeof *r);
#if defined(GPU_WGL)
  InitializeSRWLock(&r->lock);
#elif defined(GPU_DRAWS)
  pthread_mutex_init(&r->lock, NULL);
#endif
#if defined(GPU_DRAWS)
  r->holders = 1;
#endif
  world_init(&r->world);
  /* Edge to edge, as tall as the window lets it. */
  MimiNode page = ui_page(parent, s, gone);
  mimiSetGap(page, UI_PT(0));
  mimiSetPadding(page, mimiEdgesAll(UI_PT(0)));
  mimiSetGrow(page, 1);
  s->surface = mimiGpuSurface(page, ui_on(surface_event, s), .grow = 1,
                              .minWidth = UI_PT(320), .minHeight = UI_PT(240));
  mimiSetA11yLabel(s->surface, "A cube in space");
  mimiSetTakesInput(s->surface, MIMI_TRUE);

  MimiNode row = mimiRow(page, .padding = mimiEdgesAll(UI_SP(MD)),
                         .gap = UI_SP(MD), .alignItems = MIMI_ALIGN_CENTER);
  s->status = mimiText(row, "");
  set_status(s, "Waiting for the surface");
  s->hint = mimiText(row, "Drag the cube to spin it; click space to fly");
  MimiNode speed = mimiSlider(row, ui_on(speed_changed, s), .grow = 1);
  mimiSetLabel(speed, "Flying speed");
  ui_check(mimiSetNumberRange(speed, 1, 20, 0), "range");
  mimiSetValueNumber(speed, 6);
  static const char* const cursors[] = {"Arrow", "None", "Cross"};
  MimiNode cursor = mimiSelect(row, ui_on(cursor_chosen, s));
  mimiSetLabel(cursor, "Cursor");
  mimiSetOptions(cursor, UI_LEN(cursors), cursors);
  mimiSetSelected(cursor, 0);
  s->full_screen =
      mimiCheckbox(row, "Full screen", ui_on(full_screen_toggled, s));
  showcase_listen(app, window_event, s);
}
