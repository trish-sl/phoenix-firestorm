    vec2 place[PICKS];
        vec4 pick = texelFetch(diffuseRect, ivec2(i, 0), 0);
        energy[i] = pick.z;
        place[i] = pick.xy;
    }
    // One light once: a lamp on a tile corner was every touching tile's peak, and the refinement (which may cross
    // into the next tile) placed them all on the same texel, so it took up to four of the eight slots and its flare
    // was drawn four times over. The strongest keeps it, ties to the lower index.
    for (int i = 0; i < PICKS; ++i)
    {
        for (int j = 0; j < PICKS; ++j)
        {
            if (j != i && energy[j] > 0.0 && (energy[j] > energy[i] || (energy[j] == energy[i] && j < i)) &&
                all(lessThan(abs(place[j] - place[i]), vec2(1e-4))))
            {
                energy[i] = 0.0;
            }
        }
