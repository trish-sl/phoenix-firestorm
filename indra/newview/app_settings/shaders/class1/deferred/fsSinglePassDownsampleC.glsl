// The size of level i of the chain (the source's at 0): halved and rounded down i times, never below 1, which is the
// source's size shifted right by i. Worked out where it is needed: as a per-thread array indexed by the level it sat
// in local memory.
ivec2 fsLevelSize(int i)
{
    return max(fs_spd_src_size >> i, ivec2(1));
}
    ivec2 src_size = fsLevelSize(level - 1);
        ivec2 below = fsLevelSize(base + k - 1);
        ivec2 size = fsLevelSize(level);
