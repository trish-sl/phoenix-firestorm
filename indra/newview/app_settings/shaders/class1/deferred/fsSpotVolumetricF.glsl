                float t = t0 + (float(i) + jitter) * dt;
                vec3 p = view_dir * t;
                vec4 proj_tc = proj_mat[3] + proj_step * t;
                    vec4 lpos = vol_shadow_matrix[3] + shadow_step * t;
