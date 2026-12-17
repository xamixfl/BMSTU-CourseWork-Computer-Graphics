#include "render.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

typedef struct {
    Vec3 x, y, z;
} Basis;

static Basis rotation_basis(Vec3 angles)
{
    double x = fmod(angles.x, 360.0) * DEGREES;
    double y = fmod(angles.y, 360.0) * DEGREES;
    double z = fmod(angles.z, 360.0) * DEGREES;

    double sx = sin(x), sy = sin(y), sz = sin(z);
    double cx = cos(x), cy = cos(y), cz = cos(z);

    return (Basis){ vec(cy * cz, cy * sz, -sy),
                    vec(sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy),
                    vec(cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy) };
}

static bool finite_vector(Vec3 value)
{
    return isfinite(value.x) && isfinite(value.y) && isfinite(value.z);
}

static bool prepare_object(const ModelLibrary *library, const Object *object,
                           unsigned object_index, WorldTriangle *output)
{
    const Mesh *mesh = &library->meshes[object->model];
    Vec3 transformed[256];
    Basis basis = rotation_basis(object->rotation);

    if (mesh->vertex_count > sizeof(transformed) / sizeof(*transformed))
        return false;

    for (size_t i = 0; i < mesh->vertex_count; ++i) {
        Vec3 local = product(mesh->vertices[i], object->scale);
        transformed[i] =
            add(object->position,
                add(mul(basis.x, local.x), add(mul(basis.y, local.y), mul(basis.z, local.z))));
        if (!finite_vector(transformed[i]))
            return false;
    }

    for (size_t i = 0; i < mesh->face_count; ++i) {
        Face face = mesh->faces[i];
        Vec3 a = transformed[face.vertex[0]];
        Vec3 edge1 = sub(transformed[face.vertex[1]], a);
        Vec3 edge2 = sub(transformed[face.vertex[2]], a);

        Vec3 area_normal = cross(edge1, edge2), normal;

        double epsilon = 64.0 * DBL_EPSILON * sqrt(dot(edge1, edge1)) * sqrt(dot(edge2, edge2));
        if (!isfinite(epsilon) || epsilon <= 0.0 || !unit_vector(area_normal, &normal)
            || dot(area_normal, normal) <= epsilon)
            return false;

        if (output) {
            output[i] = (WorldTriangle){ a,
                                         edge1,
                                         edge2,
                                         normal,
                                         area_normal,
                                         epsilon,
                                         object_index,
                                         face.material_slot,
                                         { face.vertex[0], face.vertex[1], face.vertex[2] } };
        }
    }

    return true;
}

bool geometry_valid(const ModelLibrary *library, const Object *object)
{
    return object->scale.x > 0 && object->scale.y > 0 && object->scale.z > 0
           && prepare_object(library, object, 0, NULL);
}

bool world_prepare(World *world, const ModelLibrary *library, const Scene *scene)
{
    size_t count = 0;
    for (size_t i = 0; i < scene->object_count; ++i)
        count += library->meshes[scene->objects[i].model].face_count;

    World new_world = { count ? malloc(count * sizeof(WorldTriangle)) : NULL, count };
    if (count && !new_world.triangles)
        return false;

    size_t offset = 0;
    for (size_t i = 0; i < scene->object_count; ++i) {
        const Object *object = &scene->objects[i];
        if (!prepare_object(library, object, (unsigned)i, new_world.triangles + offset)) {
            world_free(&new_world);
            return false;
        }
        offset += library->meshes[object->model].face_count;
    }

    world_free(world);
    *world = new_world;
    return true;
}

void world_free(World *world)
{
    free(world->triangles);
    *world = (World){ 0 };
}

void render_view_init(RenderView *view, const World *world, const Scene *scene)
{
    view->world = world;

    for (size_t i = 0; i < scene->object_count; ++i) {
        const Object *object = &scene->objects[i];
        view->surfaces[i][0] =
            (Surface){ material_presets[object->finish], rgb_linear(object->color) };
        view->surfaces[i][1] =
            (Surface){ material_presets[FINISH_GLOSS], rgb_linear(0x9BAABE) };
    }

    view->light_count = scene->light_count;
    for (size_t i = 0; i < scene->light_count; ++i) {
        const Spotlight *light = &scene->lights[i];
        Vec3 direction = { 0 };
        unit_vector(light->direction, &direction);
        view->lights[i] = (RenderLight){ light->position,
                                         direction,
                                         rgb_linear(light->color),
                                         light->intensity,
                                         cos(light->inner * DEGREES),
                                         cos(light->outer * DEGREES) };
    }

    view->eye = scene->camera.eye;
    unit_vector(sub(scene->camera.target, view->eye), &view->forward);
    unit_vector(cross(view->forward, vec(0, 0, 1)), &view->right);
    view->up = cross(view->right, view->forward);
    view->half_height = tan(scene->camera.vertical_fov * DEGREES / 2.0);

    view->background = scene->background;
    view->ambient = scene->ambient;
}

bool ray_scratch_init(RayScratch *scratch, const World *world)
{
    *scratch = (RayScratch){ 0 };
    if (!world->count)
        return true;

    scratch->primary = malloc(2 * world->count * sizeof(Hit));
    if (!scratch->primary)
        return false;
    scratch->shadow = scratch->primary + world->count;
    return true;
}

void ray_scratch_free(RayScratch *scratch)
{
    free(scratch->primary);
    *scratch = (RayScratch){ 0 };
}

static Ray camera_ray(const RenderView *view, double u, double v, double aspect)
{
    Vec3 direction = add(
        view->forward,
        add(
            mul(view->right, (2.0 * u - 1.0) * aspect * view->half_height),
            mul(view->up, (1.0 - 2.0 * v) * view->half_height)
        )
    );

    Ray ray = { view->eye, { 0, 0, 0 } };
    unit_vector(direction, &ray.direction);
    return ray;
}

static bool intersect(Ray ray, const WorldTriangle *triangle, double minimum, double maximum,
                      Hit *hit)
{
    double det = -dot(triangle->area_normal, ray.direction);
    if (fabs(det) <= triangle->determinant_epsilon)
        return false;

    Vec3 offset = sub(ray.origin, triangle->vertex);
    double reciprocal = 1.0 / det;
    double t = dot(offset, triangle->area_normal) * reciprocal;
    if (!(t > minimum && t <= maximum))
        return false;

    Vec3 h = cross(ray.direction, triangle->edge2);
    double u = dot(offset, h) * reciprocal;
    const double edge_epsilon = 32.0 * DBL_EPSILON;
    if (!(u >= -edge_epsilon && u <= 1.0 + edge_epsilon))
        return false;

    double v = dot(ray.direction, cross(offset, triangle->edge1)) * reciprocal;
    if (!(v >= -edge_epsilon && u + v <= 1.0 + edge_epsilon))
        return false;

    hit->distance = t;
    hit->on_edge = u <= edge_epsilon || v <= edge_epsilon || 1.0 - u - v <= edge_epsilon;
    return true;
}

static const Surface *surface_at(const RenderView *view, size_t index)
{
    const WorldTriangle *triangle = &view->world->triangles[index];
    return &view->surfaces[triangle->object][triangle->material_slot];
}

static int compare_hits(const void *left, const void *right)
{
    const Hit *a = left, *b = right;
    if (a->distance < b->distance)
        return -1;
    if (a->distance > b->distance)
        return 1;
    return (a->triangle > b->triangle) - (a->triangle < b->triangle);
}

static bool has_shared_vertex(const WorldTriangle *a, const WorldTriangle *b)
{
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
            if (a->indices[i] == b->indices[j])
                return true;
    return false;
}

static bool duplicate_hit(const World *world, const Hit *hits, size_t index)
{
    if (!hits[index].on_edge)
        return false;

    const WorldTriangle *a = &world->triangles[hits[index].triangle];
    double tolerance = 64.0 * DBL_EPSILON * fmax(1.0, fabs(hits[index].distance));

    for (size_t i = index; i > 0; --i) {
        const Hit *b_hit = &hits[i - 1];
        if (hits[index].distance - b_hit->distance > tolerance)
            break;
        const WorldTriangle *b = &world->triangles[b_hit->triangle];
        if (b_hit->on_edge && a->object == b->object && has_shared_vertex(a, b))
            return true;
    }
    return false;
}

static double light_visibility(const RenderView *view, RayScratch *scratch, Vec3 point,
                               Vec3 geometric_normal, Vec3 light_position)
{

    const double epsilon = 1e-5;
    Vec3 to_light = sub(light_position, point);
    double shift = dot(geometric_normal, to_light) >= 0.0 ? epsilon : -epsilon;
    Ray ray = { add(point, mul(geometric_normal, shift)), { 0, 0, 0 } };

    Vec3 segment = sub(light_position, ray.origin);
    double length = sqrt(dot(segment, segment));
    if (length <= epsilon || dot(segment, to_light) <= 0.0)
        return 1.0;
    ray.direction = mul(segment, 1.0 / length);

    double maximum = nextafter(length, 0.0);
    size_t count = 0;

    for (size_t i = 0; i < view->world->count; ++i) {
        const Surface *surface = surface_at(view, i);
        if (surface->properties.alpha == 0.0)
            continue;

        Hit hit = { .triangle = i };
        if (!intersect(ray, &view->world->triangles[i], 0.0, maximum, &hit))
            continue;
        if (surface->properties.alpha == 1.0)
            return 0.0;

        scratch->shadow[count++] = hit;
    }

    if (count > 1)
        qsort(scratch->shadow, count, sizeof(Hit), compare_hits);

    double transmission = 1.0;
    for (size_t i = 0; i < count; ++i) {
        if (!duplicate_hit(view->world, scratch->shadow, i))
            transmission *= 1.0 - surface_at(view, scratch->shadow[i].triangle)->properties.alpha;
    }

    return transmission;
}

static Vec3 phong(const RenderView *view, RayScratch *scratch, Ray ray, Hit hit)
{
    const WorldTriangle *triangle = &view->world->triangles[hit.triangle];
    const Surface *surface = surface_at(view, hit.triangle);

    Vec3 point = add(ray.origin, mul(ray.direction, hit.distance));
    Vec3 toward_eye = mul(ray.direction, -1.0);
    Vec3 normal = dot(triangle->normal, toward_eye) >= 0.0 ? triangle->normal
                                                           : mul(triangle->normal, -1.0);

    Vec3 color = mul(surface->diffuse, view->ambient);

    for (size_t i = 0; i < view->light_count; ++i) {
        const RenderLight *light = &view->lights[i];
        if (light->intensity == 0.0)
            continue;

        Vec3 offset = sub(light->position, point);
        double distance2 = dot(offset, offset);
        if (distance2 <= 1e-24) {
            scratch->coincident_light = true;
            continue;
        }
        if (!isfinite(distance2))
            continue;

        Vec3 l = mul(offset, 1.0 / sqrt(distance2));
        double diffuse = dot(normal, l);
        double cone_cos = -dot(light->direction, l);
        if (diffuse <= 0.0 || cone_cos <= light->outer_cos)
            continue;

        double cone = 1.0;
        if (cone_cos < light->inner_cos) {
            double s = (cone_cos - light->outer_cos) / (light->inner_cos - light->outer_cos);
            cone = s * s * (3.0 - 2.0 * s);
        }

        double visibility =
            light_visibility(view, scratch, point, triangle->normal, light->position);
        if (visibility == 0.0)
            continue;

        Vec3 reflection = sub(mul(normal, 2.0 * diffuse), l);
        double specular =
            surface->properties.ks > 0.0
                ? surface->properties.ks
                      * pow(fmax(0.0, dot(reflection, toward_eye)), surface->properties.shine)
                : 0.0;

        Vec3 reflected = add(mul(surface->diffuse, surface->properties.kd * diffuse),
                             vec(specular, specular, specular));

        double strength = fmin(1e300, (visibility * cone / distance2) * light->intensity);
        color = add(color, mul(product(light->color, reflected), strength));
    }

    return color;
}

static Vec3 trace(const RenderView *view, RayScratch *scratch, Ray ray)
{
    size_t count = 0;
    Hit opaque = { .distance = DBL_MAX };
    bool found_opaque = false;

    for (size_t i = 0; i < view->world->count; ++i) {
        double alpha = surface_at(view, i)->properties.alpha;
        if (alpha == 0.0)
            continue;

        Hit hit = { .triangle = i };
        if (!intersect(ray, &view->world->triangles[i], 0.0, opaque.distance, &hit))
            continue;

        if (alpha < 1.0) {
            scratch->primary[count++] = hit;
        } else if (!found_opaque || hit.distance < opaque.distance) {
            opaque = hit;
            found_opaque = true;
        }
    }

    if (found_opaque)
        scratch->primary[count++] = opaque;
    if (count > 1)
        qsort(scratch->primary, count, sizeof(Hit), compare_hits);

    Vec3 color = vec(0, 0, 0);
    double remaining = 1.0;

    for (size_t i = 0; i < count && remaining > 0.0; ++i) {
        if (duplicate_hit(view->world, scratch->primary, i))
            continue;

        Hit hit = scratch->primary[i];
        double alpha = surface_at(view, hit.triangle)->properties.alpha;
        color = add(color, mul(phong(view, scratch, ray, hit), remaining * alpha));
        remaining *= 1.0 - alpha;
    }

    return add(color, mul(view->background, remaining));
}

void render_row(const RenderView *view, RayScratch *scratch, uint32_t *pixels, int width,
                int height, int y)
{

    double v = (y + 0.5) / height;
    double aspect = (double)width / height;

    for (int x = 0; x < width; ++x) {
        Ray ray = camera_ray(view, (x + 0.5) / width, v, aspect);
        pixels[x] = rgb_screen(trace(view, scratch, ray));
    }
}

bool scene_pick(const ModelLibrary *library, const Scene *scene, double u, double v,
                double aspect, size_t *object)
{
    World world = { 0 };
    if (!world_prepare(&world, library, scene))
        return false;

    RenderView view = { 0 };
    render_view_init(&view, &world, scene);
    Ray ray = camera_ray(&view, u, v, aspect);

    double nearest = DBL_MAX;
    for (size_t i = 0; i < world.count; ++i) {
        Hit hit;
        if (surface_at(&view, i)->properties.alpha > 0.0
            && intersect(ray, &world.triangles[i], 0.0, nearest, &hit)
            && hit.distance < nearest) {
            nearest = hit.distance;
            *object = world.triangles[i].object;
        }
    }

    world_free(&world);
    return nearest < DBL_MAX;
}
