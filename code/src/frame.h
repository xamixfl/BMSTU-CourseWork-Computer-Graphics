#ifndef FRAME_H
#define FRAME_H

#include "render.h"
#include <windows.h>

typedef struct {
    uint32_t *pixels;
    int width, height;
    LONG serial;
    double milliseconds;
    bool coincident_light;
} Frame;

typedef struct {
    Scene scene;
    int width, height;
    LONG serial;
} RenderRequest;

#define WM_FRAME_READY (WM_APP + 1)

typedef struct {
    HWND receiver;
    const ModelLibrary *library;
    HANDLE wake, thread;
    CRITICAL_SECTION mutex;
    volatile LONG serial;
    volatile LONG stopping;
    RenderRequest latest;
} RenderQueue;

bool render_queue_start(RenderQueue *queue, HWND receiver, const ModelLibrary *library);
LONG render_queue_submit(RenderQueue *queue, const Scene *scene, int width, int height);
void render_queue_stop(RenderQueue *queue);
Frame *frame_render(const World *world, const RenderRequest *request, volatile LONG *expected);
void frame_free(Frame *frame);
HRESULT png_save(const Frame *frame, const wchar_t *path);

#endif
