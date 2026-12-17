#include "scene.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

const Material material_presets[FINISH_COUNT] = {
    { 0.92, 0.00,  1.0,  1.00 },
    { 0.78, 0.52, 48.0,  1.00 },
    { 0.52, 0.60, 72.0,  0.30 }
};

const wchar_t *const model_names[MODEL_COUNT] = {
    L"Сценическая площадка", L"Задник", L"Кулиса", L"Подиум",
    L"Лестница", L"Колонна", L"Декоративная панель", L"Микрофонная стойка"
};

const wchar_t *const finish_names[FINISH_COUNT] = {
    L"Матовый", L"Глянцевый", L"Прозрачный"
};

bool unit_vector(Vec3 value, Vec3 *out)
{

    double maximum = fmax(fabs(value.x), fmax(fabs(value.y), fabs(value.z)));
    if (!isfinite(maximum) || maximum == 0.0)
        return false;

    Vec3 scaled = vec(value.x / maximum, value.y / maximum, value.z / maximum);
    double length = sqrt(dot(scaled, scaled));
    if (!isfinite(length))
        return false;

    *out = mul(scaled, 1.0 / length);
    return true;
}

static double linear_channel(uint32_t channel)
{
    double x = channel / 255.0;
    return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
}

Vec3 rgb_linear(uint32_t rgb)
{
    return vec(linear_channel((rgb >> 16) & 255), linear_channel((rgb >> 8) & 255),
               linear_channel(rgb & 255));
}

static uint32_t screen_channel(double x)
{
    if (!(x > 0.0))
        return 0;
    if (x >= 1.0)
        return 255;

    double srgb = x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1.0 / 2.4) - 0.055;
    return (uint32_t)(255.0 * srgb + 0.5);
}

uint32_t rgb_screen(Vec3 linear)
{
    return screen_channel(linear.x) << 16 | screen_channel(linear.y) << 8
           | screen_channel(linear.z);
}

typedef struct {
    Vec3 vertices[256];
    Face faces[512];
    size_t vertex_count, face_count;
} MeshBuilder;

static unsigned vertex(MeshBuilder *mesh, double x, double y, double z)
{
    unsigned index = (unsigned)mesh->vertex_count++;
    mesh->vertices[index] = vec(x, y, z);
    return index;
}

static void triangle(MeshBuilder *mesh, unsigned a, unsigned b, unsigned c, unsigned slot)
{
    mesh->faces[mesh->face_count++] = (Face){ { a, b, c }, slot };
}

static void quad(MeshBuilder *mesh, unsigned a, unsigned b, unsigned c, unsigned d,
                 unsigned slot)
{
    triangle(mesh, a, b, c, slot);
    triangle(mesh, a, c, d, slot);
}

static void box(MeshBuilder *mesh, double width, double depth, double bottom, double top)
{
    double x = width / 2, y = depth / 2;

    unsigned a = vertex(mesh, -x, -y, bottom), b = vertex(mesh, x, -y, bottom);
    unsigned c = vertex(mesh, x, y, bottom), d = vertex(mesh, -x, y, bottom);

    unsigned e = vertex(mesh, -x, -y, top), f = vertex(mesh, x, -y, top);
    unsigned g = vertex(mesh, x, y, top), h = vertex(mesh, -x, y, top);

    quad(mesh, d, c, b, a, 0);
    quad(mesh, e, f, g, h, 0);
    quad(mesh, a, b, f, e, 0);
    quad(mesh, b, c, g, f, 0);
    quad(mesh, c, d, h, g, 0);
    quad(mesh, d, a, e, h, 0);
}

static void cylinder(MeshBuilder *mesh, double x, double y, double bottom, double top,
                     double radius, unsigned sides, unsigned slot)
{
    unsigned start = (unsigned)mesh->vertex_count;

    for (unsigned i = 0; i < sides; ++i) {
        double angle = 360.0 * DEGREES * i / sides;
        double px = x + radius * cos(angle), py = y + radius * sin(angle);
        vertex(mesh, px, py, bottom);
        vertex(mesh, px, py, top);
    }

    unsigned low = vertex(mesh, x, y, bottom), high = vertex(mesh, x, y, top);

    for (unsigned i = 0; i < sides; ++i) {
        unsigned a = start + 2 * i, b = start + 2 * ((i + 1) % sides);
        quad(mesh, a, b, b + 1, a + 1, slot);
        triangle(mesh, low, b, a, slot);
        triangle(mesh, high, a + 1, b + 1, slot);
    }
}

static void stairs(MeshBuilder *mesh)
{
    const unsigned steps = 4;
    const double half_width = 0.66, run = 0.32, rise = 0.15;
    const double front = -0.64;

    unsigned lower_left = vertex(mesh, -half_width, front, 0);
    unsigned lower_right = vertex(mesh, half_width, front, 0);
    unsigned base_left = lower_left, base_right = lower_right;

    for (unsigned i = 0; i < steps; ++i) {
        double y = front + i * run, z = (i + 1) * rise;
        unsigned a = vertex(mesh, -half_width, y, z);
        unsigned b = vertex(mesh, half_width, y, z);
        unsigned c = vertex(mesh, half_width, y + run, z);
        unsigned d = vertex(mesh, -half_width, y + run, z);

        quad(mesh, lower_left, lower_right, b, a, 0);
        quad(mesh, a, b, c, d, 0);

        triangle(mesh, base_left, a, d, 0);
        triangle(mesh, base_right, c, b, 0);
        if (i > 0) {
            triangle(mesh, base_left, lower_left, a, 0);
            triangle(mesh, base_right, b, lower_right, 0);
        }

        lower_left = d;
        lower_right = c;
    }

    unsigned rear_left = vertex(mesh, -half_width, front + steps * run, 0);
    unsigned rear_right = vertex(mesh, half_width, front + steps * run, 0);
    triangle(mesh, base_left, lower_left, rear_left, 0);
    triangle(mesh, base_right, rear_right, lower_right, 0);
    quad(mesh, rear_right, rear_left, lower_left, lower_right, 0);
    quad(mesh, base_right, base_left, rear_left, rear_right, 0);
}

static bool mesh_publish(Mesh *mesh, const MeshBuilder *builder)
{
    mesh->vertices = malloc(builder->vertex_count * sizeof(*mesh->vertices));
    mesh->faces = malloc(builder->face_count * sizeof(*mesh->faces));
    if (!mesh->vertices || !mesh->faces)
        return false;

    mesh->vertex_count = builder->vertex_count;
    mesh->face_count = builder->face_count;

    memcpy(mesh->vertices, builder->vertices, mesh->vertex_count * sizeof(*mesh->vertices));
    memcpy(mesh->faces, builder->faces, mesh->face_count * sizeof(*mesh->faces));
    return true;
}

bool models_init(ModelLibrary *library)
{
    *library = (ModelLibrary){ 0 };

    for (Model model = MODEL_STAGE; model < MODEL_COUNT; ++model) {
        MeshBuilder m = { 0 };

        switch (model) {
            case MODEL_STAGE:
                box(&m, 12.0, 7.8, -0.32, 0.0);
                break;
            case MODEL_BACKDROP:
                box(&m, 12.0, 0.16, 0.0, 4.65);
                break;
            case MODEL_WING:
                box(&m, 1.55, 0.18, 0.0, 4.3);
                break;
            case MODEL_PLATFORM:
                box(&m, 2.55, 2.1, 0.0, 0.6);
                break;
            case MODEL_STAIRS:
                stairs(&m);
                break;
            case MODEL_COLUMN:
                cylinder(&m, 0, 0, 0, 2.9, 0.39, 20, 0);
                break;
            case MODEL_PANEL:
                box(&m, 1.45, 0.12, 0.0, 2.8);
                break;
            case MODEL_MIC:
                cylinder(&m, 0, 0, 0, 0.055, 0.22, 16, 0);

                cylinder(&m, 0, 0, 0.055, 0.68, 0.019, 8, 1);
                cylinder(&m, 0, 0, 0.68, 1.50, 0.013, 8, 1);
                cylinder(&m, 0, 0, 1.50, 1.65, 0.037, 10, 0);
                break;
            case MODEL_COUNT:
                break;
        }

        if (!mesh_publish(&library->meshes[model], &m)) {
            models_free(library);
            return false;
        }
    }
    return true;
}

void models_free(ModelLibrary *library)
{
    for (size_t i = 0; i < MODEL_COUNT; ++i) {
        free(library->meshes[i].vertices);
        free(library->meshes[i].faces);
    }
    *library = (ModelLibrary){ 0 };
}

Camera camera_default(void)
{
    return (Camera){ vec(5.1, -12.9, 5.35), vec(-0.45, 3.65, 1.33), 33.0 };
}

bool camera_valid(Camera camera)
{
    Vec3 forward, right;
    return camera.vertical_fov > 0.0 && camera.vertical_fov < 180.0
           && unit_vector(sub(camera.target, camera.eye), &forward)
           && unit_vector(cross(forward, vec(0, 0, 1)), &right);
}

void scene_init(Scene *scene)
{
    *scene = (Scene){ 0 };
    scene->camera = camera_default();
    scene->background = rgb_linear(0x171C29);
    scene->ambient = 0.19;
}

bool scene_add_object(Scene *scene, Model model)
{
    static const uint32_t colors[MODEL_COUNT] = { 0x726057, 0x303856, 0x512440, 0xB67A51,
                                                  0xAF764F, 0xDDD0AA, 0x48979B, 0x252A37 };

    if (scene->object_count == SCENE_MAX_OBJECTS || model < 0 || model >= MODEL_COUNT)
        return false;

    size_t index = scene->object_count++;
    scene->objects[index] =
        (Object){ .position = { 0, 1.7, 0 },
                  .scale = { 1, 1, 1 },
                  .model = model,
                  .finish = FINISH_MATTE,
                  .color = colors[model],
                  .id = ++scene->next_object_id,
                  .editable_finish = model >= MODEL_PLATFORM && model <= MODEL_PANEL };

    ++scene->geometry_revision;
    return true;
}

bool scene_add_light(Scene *scene)
{
    if (scene->light_count == SCENE_MAX_LIGHTS)
        return false;

    size_t index = scene->light_count++;
    scene->lights[index] = (Spotlight){ .position = { 0, -0.8, 5.5 },
                                        .direction = { 0, 0.6, -1 },
                                        .intensity = 35,
                                        .inner = 14,
                                        .outer = 27,
                                        .color = 0xFFF0D7,
                                        .id = ++scene->next_light_id };
    return true;
}

void scene_remove_object(Scene *scene, size_t index)
{
    if (index >= scene->object_count)
        return;

    --scene->object_count;
    memmove(scene->objects + index, scene->objects + index + 1,
            (scene->object_count - index) * sizeof(*scene->objects));
    ++scene->geometry_revision;
}

void scene_remove_light(Scene *scene, size_t index)
{
    if (index >= scene->light_count)
        return;

    --scene->light_count;
    memmove(scene->lights + index, scene->lights + index + 1,
            (scene->light_count - index) * sizeof(*scene->lights));
}

static void place(Scene *scene, Model model, Vec3 position, Vec3 scale, double yaw,
                  uint32_t color, Finish finish)
{
    if (!scene_add_object(scene, model))
        return;

    Object *object = &scene->objects[scene->object_count - 1];
    object->position = position;
    object->scale = scale;
    object->rotation.z = yaw;
    object->color = color;
    object->finish = finish;
}

static void aim(Scene *scene, Vec3 position, Vec3 target, uint32_t color, double intensity,
                double inner, double outer)
{
    if (!scene_add_light(scene))
        return;

    Spotlight *light = &scene->lights[scene->light_count - 1];
    light->position = position;

    light->direction = sub(target, position);
    light->color = color;
    light->intensity = intensity;
    light->inner = inner;
    light->outer = outer;
}

void scene_demo(Scene *scene)
{
    scene_init(scene);
    Vec3 one = vec(1, 1, 1);

    place(scene, MODEL_STAGE, vec(0, 3.55, 0), one, 0, 0x79686A, FINISH_MATTE);
    place(scene, MODEL_BACKDROP, vec(0, 7.37, 0), one, 0, 0x515C7D, FINISH_MATTE);
    place(scene, MODEL_WING, vec(-5.18, 4.15, 0), one, -7, 0x652744, FINISH_MATTE);
    place(scene, MODEL_WING, vec(-5.17, 6.46, 0), one, 4, 0x56213D, FINISH_MATTE);
    place(scene, MODEL_WING, vec(5.18, 4.7, 0), one, 7, 0x652744, FINISH_MATTE);
    place(scene, MODEL_WING, vec(5.17, 6.55, 0), one, -4, 0x56213D, FINISH_MATTE);

    place(scene, MODEL_PLATFORM, vec(-0.49, 3.65, 0), one, 0, 0xAC775C, FINISH_GLOSS);
    place(scene, MODEL_STAIRS, vec(-0.49, 1.97, 0), one, 0, 0xAC775C, FINISH_MATTE);
    place(scene, MODEL_COLUMN, vec(-3.23, 3.9, 0), one, 0, 0xD5BF98, FINISH_MATTE);
    place(scene, MODEL_COLUMN, vec(2.56, 5.6, 0), vec(0.88, 0.88, 1.12), 0, 0xC0CACC,
          FINISH_GLOSS);

    place(scene, MODEL_PANEL, vec(-1.51, 6.45, 0), vec(1.05, 0.9, 1.30), -13, 0xB3745F,
          FINISH_MATTE);
    place(scene, MODEL_PANEL, vec(0.30, 6.14, 0), vec(0.9, 0.9, 1.12), 12, 0xDDA273,
          FINISH_MATTE);
    place(scene, MODEL_PANEL, vec(2.76, 3.55, 0), vec(1.14, 0.7, 1.04), -19, 0x68C4CD,
          FINISH_GLASS);
    place(scene, MODEL_MIC, vec(-0.32, 3.34, 0.6), one, 0, 0x252A37, FINISH_MATTE);

    aim(scene, vec(-3.8, -0.9, 6.1), vec(-1.0, 3.5, 0.6), 0xFFD4AA, 58, 18, 35);
    aim(scene, vec(4.0, 1.1, 5.4), vec(1.65, 5.05, 0.55), 0x8ECFFF, 58, 16, 32);
    aim(scene, vec(0.4, 3.2, 4.9), vec(-0.6, 7.32, 2.0), 0xD7A0FF, 23, 17, 33);
}
