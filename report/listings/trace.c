static Vec3 trace(const RenderView *view, RayScratch *scratch, Ray ray)
{
    size_t count = 0;
    Hit opaque = {.distance = DBL_MAX};
    bool found_opaque = false;
    for (size_t i = 0; i < view->world->count; ++i) {
        double alpha = surface_at(view, i)->properties.alpha;
        if (alpha == 0.0) continue;
        Hit hit = {.triangle = i};
        if (!intersect(ray, &view->world->triangles[i], 0.0, opaque.distance, &hit)) continue;
        if (alpha < 1.0) {
            scratch->primary[count++] = hit;
        } else if (!found_opaque || hit.distance < opaque.distance) {
            opaque = hit;
            found_opaque = true;
        }
    }
    if (found_opaque) scratch->primary[count++] = opaque;
    if (count > 1) qsort(scratch->primary, count, sizeof(Hit), compare_hits);
    Vec3 color = vec(0, 0, 0);
    double remaining = 1.0;
    for (size_t i = 0; i < count && remaining > 0.0; ++i) {
        if (duplicate_hit(view->world, scratch->primary, i)) continue;
        Hit hit = scratch->primary[i];
        double alpha = surface_at(view, hit.triangle)->properties.alpha;
        color = add(color, mul(phong(view, scratch, ray, hit), remaining * alpha));
        remaining *= 1.0 - alpha;
    }
    return add(color, mul(view->background, remaining));
}
