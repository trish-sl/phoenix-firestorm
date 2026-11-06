//  - fsUpsampleWeight: what the bilateral composites weigh their 4x4 texels by (they weigh every
//    texel themselves, by depth too, so they can't use the hardware trick below). Also exactly zero
//    two texels out, so nothing jumps as the low resolution grid moves under the pixels, but wider
//    than the B-spline: half weight one texel out instead of a quarter. The ray marches start each
//    pixel at its own offset (interleaved gradient noise) and leave it to the composite to average
//    the offsets out; the B-spline's narrow [1 4 1] kept a third of the finest pattern and left a
//    fine diagonal hatching over the sun rays and projector beams.
// (1 - x^2 / 4)^2: smooth (C1), and zero with its slope two texels out
float fsUpsampleWeight(float x)
{
    float q = max(1.0 - 0.25 * x * x, 0.0);
    return q * q;
}

