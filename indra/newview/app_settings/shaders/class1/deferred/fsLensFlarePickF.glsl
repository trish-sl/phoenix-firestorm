// The best scoring texel of the tile [lo, hi), skipping those within 2 texels of skip; its score,
float scanTile(ivec2 lo, ivec2 hi, ivec2 size, ivec2 skip, out ivec2 best, out float best_peak)
    best = lo;
    best_peak = 0.0;
    return best_score;
}
    // a lamp is a peak, a lit wall a plateau. When it turns out to be sky (a bright cloud or the
    // sun's glow), the tile is scanned again for the best one at least 3 texels from it, so a
    // lamp in the same tile still gives a flare. Rescanning around the final winner, rather than
    // keeping a runner-up during the scan, can't lose the lamp to a later winner that lands next
    // to the runner-up.
    ivec2 best;
    float best_peak;
    if (scanTile(lo, hi, size, ivec2(-100), best, best_peak) > 0.0 && !pickAt(best, best_peak, size, pick, color))
        ivec2 second;
        float second_peak;
        if (scanTile(lo, hi, size, best, second, second_peak) > 0.0 && !pickAt(second, second_peak, size, pick, color))
