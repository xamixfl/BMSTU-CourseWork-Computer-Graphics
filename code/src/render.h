#ifndef RENDER_H
#define RENDER_H

#include "scene.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    Vec3 origin, direction;
} Ray;

typedef struct {
    Vec3 vertex, edge1, edge2, normal, area_normal;
    double determinant_epsilon;
    unsigned object, material_slot, indices[3];
} WorldTriangle;

typedef struct {
    WorldTriangle *triangles;
    size_t count;
} World;

typedef struct {
    Material properties;
    Vec3 diffuse;
} Surface;

typedef struct {
    Vec3 position, direction, color;
    double intensity, inner_cos, outer_cos;
} RenderLight;

typedef struct {
    const World *world;
    Surface surfaces[SCENE_MAX_OBJECTS][2];
    RenderLight lights[SCENE_MAX_LIGHTS];
    size_t light_count;
    Vec3 eye, forward, right, up, background;
    double half_height, ambient;
} RenderView;

typedef struct {
    double distance;
    size_t triangle;
    bool on_edge;
} Hit;

typedef struct {
    Hit *primary, *shadow;
    bool coincident_light;
} RayScratch;

bool geometry_valid(const ModelLibrary *library, const Object *object);
bool world_prepare(World *world, const ModelLibrary *library, const Scene *scene);
void world_free(World *world);
void render_view_init(RenderView *view, const World *world, const Scene *scene);
bool ray_scratch_init(RayScratch *scratch, const World *world);
void ray_scratch_free(RayScratch *scratch);
void render_row(const RenderView *view, RayScratch *scratch, uint32_t *pixels, int width,
                int height, int y);
bool scene_pick(const ModelLibrary *library, const Scene *scene, double u, double v,
                double aspect, size_t *object);

#ifdef __cplusplus
}
#endif

#endif
