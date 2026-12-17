#ifndef SCENE_H
#define SCENE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCENE_MAX_OBJECTS 128
#define SCENE_MAX_LIGHTS 32
#define DEGREES 0.01745329251994329577

typedef struct {
    double x, y, z;
} Vec3;

static inline Vec3 vec(double x, double y, double z)
{
    Vec3 value = { x, y, z };
    return value;
}

static inline Vec3 add(Vec3 a, Vec3 b)
{
    return vec(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vec3 sub(Vec3 a, Vec3 b)
{
    return vec(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vec3 mul(Vec3 a, double s)
{
    return vec(a.x * s, a.y * s, a.z * s);
}

static inline Vec3 product(Vec3 a, Vec3 b)
{
    return vec(a.x * b.x, a.y * b.y, a.z * b.z);
}

static inline double dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline Vec3 cross(Vec3 a, Vec3 b)
{
    return vec(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

bool unit_vector(Vec3 value, Vec3 *out);
Vec3 rgb_linear(uint32_t rgb);
uint32_t rgb_screen(Vec3 linear);

typedef enum {
    MODEL_STAGE,
    MODEL_BACKDROP,
    MODEL_WING,
    MODEL_PLATFORM,
    MODEL_STAIRS,
    MODEL_COLUMN,
    MODEL_PANEL,
    MODEL_MIC,
    MODEL_COUNT
} Model;

typedef enum { FINISH_MATTE, FINISH_GLOSS, FINISH_GLASS, FINISH_COUNT } Finish;
typedef struct {
    double kd, ks, shine, alpha;
} Material;

typedef struct {
    unsigned vertex[3];
    unsigned material_slot;
} Face;

typedef struct {
    Vec3 *vertices;
    Face *faces;
    size_t vertex_count, face_count;
} Mesh;

typedef struct {
    Mesh meshes[MODEL_COUNT];
} ModelLibrary;

typedef struct {
    Vec3 position, rotation, scale;
    Model model;
    Finish finish;
    uint32_t color;
    unsigned id;
    bool editable_finish;
} Object;

typedef struct {
    Vec3 position, direction;
    double intensity, inner, outer;
    uint32_t color;
    unsigned id;
} Spotlight;

typedef struct {
    Vec3 eye, target;
    double vertical_fov;
} Camera;

typedef struct {
    Object objects[SCENE_MAX_OBJECTS];
    Spotlight lights[SCENE_MAX_LIGHTS];
    size_t object_count, light_count;
    unsigned next_object_id, next_light_id;
    uint64_t geometry_revision;
    Camera camera;
    Vec3 background;
    double ambient;
} Scene;

extern const Material material_presets[FINISH_COUNT];
extern const wchar_t *const model_names[MODEL_COUNT];
extern const wchar_t *const finish_names[FINISH_COUNT];

bool models_init(ModelLibrary *library);
void models_free(ModelLibrary *library);
void scene_init(Scene *scene);
void scene_demo(Scene *scene);
Camera camera_default(void);
bool camera_valid(Camera camera);
bool scene_add_object(Scene *scene, Model model);
bool scene_add_light(Scene *scene);
void scene_remove_object(Scene *scene, size_t index);
void scene_remove_light(Scene *scene, size_t index);

#ifdef __cplusplus
}
#endif

#endif
