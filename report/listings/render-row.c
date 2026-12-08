void render_row(const RenderView *view, RayScratch *scratch,
                uint32_t *pixels, int width, int height, int y)
{
    double v = (y + 0.5) / height;
    double aspect = (double)width / height;
    for (int x = 0; x < width; ++x) {
        Ray ray = camera_ray(view, (x + 0.5) / width, v, aspect);
        pixels[x] = rgb_screen(trace(view, scratch, ray));
    }
}
