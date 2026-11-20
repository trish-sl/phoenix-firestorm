uniform vec3 sun_screen;        // xy in 0..1, z 1 when the sun is in front of the camera

// How much of the sun's disc is not covered by geometry: depth samples on two rings around it
float sunVisibility(vec2 sun)
{
    if (sun_screen.z < 0.5)
    {
        return 0.0;
    }
    float aspect = screen_res.x / screen_res.y;
    float visible = 0.0;
    const int TAPS = 12;
    for (int i = 0; i < TAPS; ++i)
    {
        float a = float(i) / float(TAPS) * 6.2831853;
        vec2 dir = vec2(cos(a) / aspect, sin(a));
        for (int ring = 1; ring <= 2; ++ring)
        {
            vec2 p = sun + dir * 0.006 * float(ring);
            if (p.x >= 0.0 && p.x <= 1.0 && p.y >= 0.0 && p.y <= 1.0)
            {
#ifdef REVERSE_Z
#endif
            }
        }
    }
    visible /= float(TAPS * 2);

    // Fade out as the sun leaves the frame instead of cutting off at the edge
    vec2 outside = max(abs(sun - 0.5) - 0.5, vec2(0.0));
    return visible * clamp(1.0 - length(outside) * 8.0, 0.0, 1.0);
}

