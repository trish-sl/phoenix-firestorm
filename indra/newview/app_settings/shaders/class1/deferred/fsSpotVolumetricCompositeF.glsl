// FSRenderBicubicUpsample: the 4x4 texels around the point, weighted by fsUpsampleWeight (zero two texels out)
float fsUpsampleWeight(float x); // fsBicubicF.glsl
    for (int k = 0; k < 4; ++k)
    {
        wx[k] = fsUpsampleWeight(float(base.x + k - 1) - low_pos.x);
        wy[k] = fsUpsampleWeight(float(base.y + k - 1) - low_pos.y);
    }
