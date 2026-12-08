#define COBJMACROS
#include "frame.h"

#include <objbase.h>
#include <process.h>
#include <stdlib.h>
#include <wchar.h>
#include <wincodec.h>

typedef struct {
    const RenderView *view;
    Frame *frame;
    volatile LONG next_row, allocation_failed, coincident_light;
    volatile LONG *expected;
} FrameRows;

static LONG atomic_read(volatile LONG *value)
{
    return InterlockedCompareExchange(value, 0, 0);
}

static unsigned __stdcall render_worker(void *arg)
{
    FrameRows *rows = arg;
    RayScratch scratch;
    if (!ray_scratch_init(&scratch, rows->view->world)) {
        InterlockedExchange(&rows->allocation_failed, 1);
        return 0;
    }
    Frame *frame = rows->frame;
    while (!rows->expected || atomic_read(rows->expected) == frame->serial) {
        LONG y = InterlockedIncrement(&rows->next_row) - 1;
        if (y >= frame->height) break;
        render_row(rows->view, &scratch, frame->pixels + (size_t)y * frame->width,
                   frame->width, frame->height, (int)y);
    }
    if (scratch.coincident_light) InterlockedExchange(&rows->coincident_light, 1);
    ray_scratch_free(&scratch);
    return 0;
}

Frame *frame_render(const World *world, const RenderRequest *request, volatile LONG *expected)
{
    if (request->width < 1 || request->height < 1 ||
        (size_t)request->width > SIZE_MAX / sizeof(uint32_t) / (size_t)request->height)
        return NULL;
    Frame *frame = calloc(1, sizeof(*frame));
    if (!frame) return NULL;
    frame->width = request->width;
    frame->height = request->height;
    frame->serial = request->serial;
    frame->pixels = malloc((size_t)frame->width * frame->height * sizeof(*frame->pixels));
    if (!frame->pixels) {
        frame_free(frame);
        return NULL;
    }

    LARGE_INTEGER start, end, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    RenderView view = {0};
    render_view_init(&view, world, &request->scene);
    FrameRows rows = {.view = &view, .frame = frame, .expected = expected};
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    HANDLE workers[11];
    unsigned launched = 0;
    for (unsigned i = 1; i < system.dwNumberOfProcessors &&
         i <= sizeof(workers) / sizeof(*workers) && i < (unsigned)frame->height; ++i) {
        HANDLE worker = (HANDLE)_beginthreadex(NULL, 0, render_worker, &rows, 0, NULL);
        if (worker) workers[launched++] = worker;
    }
    render_worker(&rows);
    if (launched) WaitForMultipleObjects(launched, workers, TRUE, INFINITE);
    for (unsigned i = 0; i < launched; ++i) CloseHandle(workers[i]);
    QueryPerformanceCounter(&end);

    if (rows.allocation_failed || (expected && atomic_read(expected) != frame->serial)) {
        frame_free(frame);
        return NULL;
    }
    frame->coincident_light = rows.coincident_light != 0;
    frame->milliseconds = 1000.0 * (double)(end.QuadPart - start.QuadPart) /
                          (double)frequency.QuadPart;
    return frame;
}

void frame_free(Frame *frame)
{
    if (!frame) return;
    free(frame->pixels);
    free(frame);
}

static unsigned __stdcall queue_worker(void *arg)
{
    RenderQueue *queue = arg;
    World world = {0};
    uint64_t revision = UINT64_MAX;
    LONG previous = 0;
    for (;;) {
        WaitForSingleObject(queue->wake, INFINITE);
        if (atomic_read(&queue->stopping)) break;
        EnterCriticalSection(&queue->mutex);
        RenderRequest request = queue->latest;
        LeaveCriticalSection(&queue->mutex);
        if (request.serial == previous) continue;
        previous = request.serial;
        Frame *frame = NULL;
        if (request.scene.geometry_revision == revision ||
            world_prepare(&world, queue->library, &request.scene)) {
            revision = request.scene.geometry_revision;
            frame = frame_render(&world, &request, &queue->serial);
        }
        bool current = atomic_read(&queue->serial) == request.serial;
        if (!current || !PostMessageW(queue->receiver, WM_FRAME_READY,
                                     (WPARAM)request.serial, (LPARAM)frame))
            frame_free(frame);
    }
    world_free(&world);
    return 0;
}

bool render_queue_start(RenderQueue *queue, HWND receiver, const ModelLibrary *library)
{
    *queue = (RenderQueue){.receiver = receiver, .library = library};
    InitializeCriticalSection(&queue->mutex);
    queue->wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (queue->wake)
        queue->thread = (HANDLE)_beginthreadex(NULL, 0, queue_worker, queue, 0, NULL);
    if (queue->thread) return true;
    if (queue->wake) CloseHandle(queue->wake);
    DeleteCriticalSection(&queue->mutex);
    return false;
}

LONG render_queue_submit(RenderQueue *queue, const Scene *scene, int width, int height)
{
    EnterCriticalSection(&queue->mutex);
    LONG current = InterlockedIncrement(&queue->serial);
    queue->latest = (RenderRequest){*scene, width, height, current};
    LeaveCriticalSection(&queue->mutex);
    SetEvent(queue->wake);
    return current;
}

void render_queue_stop(RenderQueue *queue)
{
    InterlockedExchange(&queue->stopping, 1);
    InterlockedIncrement(&queue->serial);
    SetEvent(queue->wake);
    WaitForSingleObject(queue->thread, INFINITE);
    CloseHandle(queue->thread);
    CloseHandle(queue->wake);
    DeleteCriticalSection(&queue->mutex);
    MSG message;
    while (PeekMessageW(&message, queue->receiver, WM_FRAME_READY, WM_FRAME_READY, PM_REMOVE))
        frame_free((Frame *)message.lParam);
}

static HRESULT encode_png(const Frame *frame, const wchar_t *path)
{
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapEncoder *encoder = NULL;
    IWICBitmapFrameEncode *bitmap = NULL;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    UINT stride = (UINT)frame->width * 3;
    BYTE *row = malloc(stride);
    if (!row) return E_OUTOFMEMORY;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                 &IID_IWICImagingFactory, (void **)&factory);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateStream(factory, &stream);
    if (SUCCEEDED(hr)) hr = IWICStream_InitializeFromFilename(stream, path, GENERIC_WRITE);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateEncoder(factory, &GUID_ContainerFormatPng,
                                                            NULL, &encoder);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Initialize(encoder, (IStream *)stream,
                                                        WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_CreateNewFrame(encoder, &bitmap, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Initialize(bitmap, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetSize(bitmap, (UINT)frame->width,
                                                         (UINT)frame->height);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetPixelFormat(bitmap, &format);
    if (SUCCEEDED(hr) && !IsEqualGUID(&format, &GUID_WICPixelFormat24bppBGR))
        hr = WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT;
    for (int y = 0; SUCCEEDED(hr) && y < frame->height; ++y) {
        const uint32_t *pixels = frame->pixels + (size_t)y * frame->width;
        for (int x = 0; x < frame->width; ++x) {
            row[3 * x] = (BYTE)pixels[x];
            row[3 * x + 1] = (BYTE)(pixels[x] >> 8);
            row[3 * x + 2] = (BYTE)(pixels[x] >> 16);
        }
        hr = IWICBitmapFrameEncode_WritePixels(bitmap, 1, stride, stride, row);
    }
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Commit(bitmap);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Commit(encoder);
    if (bitmap) IWICBitmapFrameEncode_Release(bitmap);
    if (encoder) IWICBitmapEncoder_Release(encoder);
    if (stream) IWICStream_Release(stream);
    if (factory) IWICImagingFactory_Release(factory);
    free(row);
    return hr;
}

HRESULT png_save(const Frame *frame, const wchar_t *path)
{
    GUID id;
    HRESULT hr = CoCreateGuid(&id);
    if (FAILED(hr)) return hr;
    wchar_t suffix[40];
    if (!StringFromGUID2(&id, suffix, (int)(sizeof(suffix) / sizeof(*suffix)))) return E_FAIL;
    size_t capacity = wcslen(path) + wcslen(suffix) + 1;
    wchar_t *temporary = malloc(capacity * sizeof(*temporary));
    if (!temporary) return E_OUTOFMEMORY;
    wcscpy(temporary, path);
    wcscat(temporary, suffix);
    hr = encode_png(frame, temporary);
    if (SUCCEEDED(hr) && !MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        hr = HRESULT_FROM_WIN32(GetLastError());
    if (FAILED(hr)) DeleteFileW(temporary);
    free(temporary);
    return hr;
}
