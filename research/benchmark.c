/* Measurement driver for the unmodified course renderer. */
#include "frame.h"
#include <inttypes.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CASES = 20, ROUNDS = 10, WIDTH = 640, HEIGHT = 360 };
typedef struct { Scene scene; World world; int objects, lights; uint64_t hash; } Case;
static Case cases[CASES];
static const int object_counts[] = {8, 16, 32, 64, 128};
static const int light_counts[] = {1, 2, 4, 8};
static uint32_t random_state = UINT32_C(0x5eed1234);

static uint32_t next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static uint64_t pixels_hash(const Frame *frame)
{
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < (size_t)frame->width * (size_t)frame->height; ++i) {
        uint32_t value = frame->pixels[i];
        for (int k = 0; k < 4; ++k) { h ^= (value >> (8 * k)) & 255; h *= UINT64_C(1099511628211); }
    }
    return h;
}

static void add_item(Scene *scene, Model model, Vec3 position, Vec3 scale)
{
    if (!scene_add_object(scene, model)) abort();
    Object *object = &scene->objects[scene->object_count - 1];
    object->position = position;
    object->scale = scale;
    object->finish = FINISH_MATTE;
    object->color = 0xB67A51;
}

static void make_scene(Scene *scene, int count, int lights)
{
    scene_init(scene);
    add_item(scene, MODEL_STAGE, vec(0, 3.55, 0), vec(1, 1, 1));
    add_item(scene, MODEL_BACKDROP, vec(0, 7.37, 0), vec(1, 1, 1));
    add_item(scene, MODEL_WING, vec(-5.3, 4, 0), vec(1, 1, 1));
    add_item(scene, MODEL_WING, vec(5.3, 4, 0), vec(1, 1, 1));
    for (int i = 0; i < count - 4; ++i)
        add_item(scene, MODEL_PANEL, vec(-5.4 + (i % 16) * 0.72, 0.8 + (i / 16) * 0.78, 0),
                 vec(0.35, 0.55, 0.42));
    for (int i = 0; i < lights; ++i) {
        if (!scene_add_light(scene)) abort();
        Spotlight *light = &scene->lights[scene->light_count - 1];
        light->position = vec(-5.0 + i * (10.0 / 7.0), -0.8, 6.5);
        light->direction = sub(vec(0, 3.5, 0.5), light->position);
        light->intensity = 15;
        light->inner = 35;
        light->outer = 55;
        light->color = 0xFFFFFF;
    }
    scene->camera = (Camera){vec(6, -14, 8), vec(0, 3.5, 0.9), 33};
}

static Frame *calculate(const World *world, const Scene *scene, int width, int height)
{
    RenderRequest request = {.scene = *scene, .width = width, .height = height, .serial = 1};
    return frame_render(world, &request, NULL);
}

static int prepare(ModelLibrary *library)
{
    if (!models_init(library)) return 0;
    int k = 0;
    for (size_t n = 0; n < sizeof(object_counts) / sizeof(*object_counts); ++n)
        for (size_t l = 0; l < sizeof(light_counts) / sizeof(*light_counts); ++l) {
            Case *c = &cases[k++];
            c->objects = object_counts[n]; c->lights = light_counts[l];
            make_scene(&c->scene, c->objects, c->lights);
            if (!world_prepare(&c->world, library, &c->scene) || c->world.count != (size_t)c->objects * 12) return 0;
        }
    return 1;
}

static void metadata(void)
{
    SYSTEM_INFO system; GetSystemInfo(&system);
    MEMORYSTATUSEX memory = {.dwLength = sizeof(memory)}; GlobalMemoryStatusEx(&memory);
    SYSTEM_POWER_STATUS power; GetSystemPowerStatus(&power);
    LARGE_INTEGER frequency; QueryPerformanceFrequency(&frequency);
    FILE *f = fopen("runtime.json", "w");
    if (!f) abort();
    fprintf(f, "{\"compiler\":\"%s\",\"logical_processors\":%lu,\"ram_bytes\":%llu,"
            "\"ac_line_status\":%u,\"qpc_frequency\":%lld,\"width\":%d,\"height\":%d,"
            "\"rounds\":%d,\"warmups_per_case\":1,\"shuffle_seed\":1592594996}\n",
            __VERSION__, (unsigned long)system.dwNumberOfProcessors, (unsigned long long)memory.ullTotalPhys,
            (unsigned)power.ACLineStatus, (long long)frequency.QuadPart, WIDTH, HEIGHT, ROUNDS);
    fclose(f);
}

static int checks(ModelLibrary *library)
{
    FILE *f = fopen("functional.csv", "w"); if (!f) return 3;
    fprintf(f, "check,result,detail\n");
    Scene scene; scene_init(&scene); World world = {0};
    if (!world_prepare(&world, library, &scene)) return 3;
    Frame *empty = calculate(&world, &scene, 80, 45); if (!empty) return 3;
    uint32_t expected = rgb_screen(scene.background);
    int uniform = 1;
    for (int i = 0; i < 80 * 45; ++i) if (empty->pixels[i] != expected) uniform = 0;
    fprintf(f, "empty_scene,%s,all_pixels_match_background\n", uniform ? "PASS" : "FAIL");
    frame_free(empty); world_free(&world);
    scene_demo(&scene);
    Object invalid = scene.objects[6]; invalid.scale.x = 0;
    fprintf(f, "zero_scale,%s,rejected\n", !geometry_valid(library, &invalid) ? "PASS" : "FAIL");
    Camera camera = scene.camera; camera.target = camera.eye;
    fprintf(f, "coincident_camera,%s,rejected\n", !camera_valid(camera) ? "PASS" : "FAIL");
    if (!world_prepare(&world, library, &scene)) return 3;
    Frame *a = calculate(&world, &scene, 320, 180); if (!a) return 3;
    Frame *same = calculate(&world, &scene, 320, 180); if (!same) return 3;
    fprintf(f, "repeat_render,%s,pixel_buffers_identical\n", pixels_hash(a) == pixels_hash(same) ? "PASS" : "FAIL");
    frame_free(same);
    HRESULT saved = png_save(a, L"demo.png");
    fprintf(f, "png_export,%s,size_320x180\n", SUCCEEDED(saved) ? "PASS" : "FAIL");
    scene.light_count = 0;
    Frame *dark = calculate(&world, &scene, 320, 180); if (!dark) return 3;
    fprintf(f, "light_change,%s,pixel_buffer_changes\n", pixels_hash(a) != pixels_hash(dark) ? "PASS" : "FAIL");
    frame_free(dark); scene_demo(&scene);
    scene.objects[12].finish = FINISH_MATTE;
    Frame *matte = calculate(&world, &scene, 320, 180); if (!matte) return 3;
    fprintf(f, "transparent_to_matte,%s,pixel_buffer_changes\n", pixels_hash(a) != pixels_hash(matte) ? "PASS" : "FAIL");
    frame_free(matte); frame_free(a); world_free(&world);
    fclose(f); puts("Functional checks completed."); return 0;
}

int main(int argc, char **argv)
{
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) return 3;
    setvbuf(stdout, NULL, _IOLBF, 0);
    ModelLibrary library;
    if (!prepare(&library)) { fputs("Scene preparation failed\n", stderr); return 3; }
    metadata();
    int pilot = argc > 1 && strcmp(argv[1], "--pilot") == 0;
    int check = argc > 1 && strcmp(argv[1], "--checks") == 0;
    if (check) return checks(&library);
    if (!SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED)) return 3;
    if (pilot) {
        for (int k = 0; k < CASES; k += CASES - 1) {
            Case *c = &cases[k]; Frame *frame = calculate(&c->world, &c->scene, WIDTH, HEIGHT);
            if (!frame) return 3;
            printf("pilot objects=%d lights=%d triangles=%zu ms=%.6f hash=%016" PRIx64 "\n",
                   c->objects, c->lights, c->world.count, frame->milliseconds, pixels_hash(frame));
            if (k == CASES - 1 && FAILED(png_save(frame, L"research-scene.png"))) return 3;
            frame_free(frame);
        }
        return 0;
    }
    for (int k = 0; k < CASES; ++k) {
        Case *c = &cases[k]; Frame *frame = calculate(&c->world, &c->scene, WIDTH, HEIGHT);
        if (!frame) return 3;
        c->hash = pixels_hash(frame);
        printf("warmup %d/%d objects=%d lights=%d ms=%.3f\n", k + 1, CASES, c->objects, c->lights, frame->milliseconds);
        frame_free(frame);
    }
    FILE *f = fopen("raw.csv", "w"); if (!f) return 3;
    fprintf(f, "round,order,objects,lights,triangles,milliseconds,pixel_hash,ac_before,ac_after\n");
    for (int round = 1; round <= ROUNDS; ++round) {
        int order[CASES]; for (int i = 0; i < CASES; ++i) order[i] = i;
        for (int i = CASES - 1; i > 0; --i) { int j = (int)(next_random() % (uint32_t)(i + 1)); int t = order[i]; order[i] = order[j]; order[j] = t; }
        for (int i = 0; i < CASES; ++i) {
            SYSTEM_POWER_STATUS before = {0}, after = {0};
            if (!GetSystemPowerStatus(&before)) return 3;
            Case *c = &cases[order[i]]; Frame *frame = calculate(&c->world, &c->scene, WIDTH, HEIGHT);
            if (!GetSystemPowerStatus(&after)) return 3;
            if (!frame || pixels_hash(frame) != c->hash) { fputs("Rendering/determinism failure\n", stderr); return 4; }
            fprintf(f, "%d,%d,%d,%d,%zu,%.9f,%016" PRIx64 ",%u,%u\n", round, i + 1, c->objects, c->lights,
                    c->world.count, frame->milliseconds, c->hash, (unsigned)before.ACLineStatus,
                    (unsigned)after.ACLineStatus); fflush(f);
            printf("round=%d/%d case=%d/%d objects=%d lights=%d ms=%.3f\n", round, ROUNDS, i + 1, CASES,
                   c->objects, c->lights, frame->milliseconds);
            frame_free(frame);
        }
    }
    fclose(f);
    for (int i = 0; i < CASES; ++i) world_free(&cases[i].world);
    models_free(&library); SetThreadExecutionState(ES_CONTINUOUS);
    CoUninitialize(); puts("Completed 200 timed frames."); return 0;
}
