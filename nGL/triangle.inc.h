//This file will be included in gl.cpp for various different versions
#ifdef TRANSPARENCY
    static void nglDrawTransparentTriangleXZClipped(const VERTEX *low, const VERTEX *middle, const VERTEX *high)
    {
#else
    #ifdef FORCE_COLOR
        static void nglDrawTriangleXZClippedForceColor(const VERTEX *low, const VERTEX *middle, const VERTEX *high)
        {
    #else
        void nglDrawTriangleXZClipped(const VERTEX *low, const VERTEX *middle, const VERTEX *high)
        {
            #ifdef TEXTURE_SUPPORT
                if(!texture)
                    return nglDrawTriangleXZClippedForceColor(low, middle, high);

                if(__builtin_expect((low->c & TEXTURE_TRANSPARENT) == TEXTURE_TRANSPARENT, 0))
                    return nglDrawTransparentTriangleXZClipped(low, middle, high);
            #endif
    #endif
#endif
    if((low->y < GLFix(0) && middle->y < GLFix(0) && high->y < GLFix(0))
        || (low->y >= GLFix(SCREEN_HEIGHT) && middle->y >= GLFix(SCREEN_HEIGHT) && high->y >= GLFix(SCREEN_HEIGHT)))
        return;

    if(middle->y > high->y)
        std::swap(middle, high);

    if(low->y > middle->y)
        std::swap(low, middle);

    if(middle->y > high->y)
        std::swap(middle, high);

    if(high->y < GLFix(0) || low->y >= GLFix(SCREEN_HEIGHT))
        return;

    // The ranges of values from here on allows using some more bits for precision:
    // X is clipped to screen coords, Z is >= CLIP_PLANE and the application won't
    // draw primitives that far away.
    // U and V are bounded to the texture size and R, G and B are between 0 - 1.
    // Only issue is Y, but exceeding the range there is not that likely in practice.
    using TriFix = Fix<10, int32_t>;

    int low_y = low->y, middle_y = middle->y, high_y = high->y + 1;

    const int height_upper = high_y - middle_y;

    const TriFix dx_upper = TriFix(high->x - middle->x) / height_upper;
    const TriFix dz_upper = TriFix(high->z - middle->z) / height_upper;

    const int height_lower = middle_y - low_y + 1;

    const TriFix dx_lower = TriFix(middle->x - low->x) / height_lower;
    const TriFix dz_lower = TriFix(middle->z - low->z) / height_lower;

    const int height_far = high_y - low_y;

    const TriFix dx_far = TriFix(high->x - low->x) / height_far;
    const TriFix dz_far = TriFix(high->z - low->z) / height_far;

    #ifdef TEXTURE_SUPPORT
        const TexAcc duq_upper = TexAcc(high->u_over_z - middle->u_over_z) / height_upper;
        const TexAcc dvq_upper = TexAcc(high->v_over_z - middle->v_over_z) / height_upper;
        const TexAcc dq_upper = TexAcc(high->tex_q - middle->tex_q) / height_upper;
        const TexAcc duq_lower = TexAcc(middle->u_over_z - low->u_over_z) / height_lower;
        const TexAcc dvq_lower = TexAcc(middle->v_over_z - low->v_over_z) / height_lower;
        const TexAcc dq_lower = TexAcc(middle->tex_q - low->tex_q) / height_lower;
        const TexAcc duq_far = TexAcc(high->u_over_z - low->u_over_z) / height_far;
        const TexAcc dvq_far = TexAcc(high->v_over_z - low->v_over_z) / height_far;
        const TexAcc dq_far = TexAcc(high->tex_q - low->tex_q) / height_far;
        TexAcc uqstart = low->u_over_z, uqend = low->u_over_z;
        TexAcc vqstart = low->v_over_z, vqend = low->v_over_z;
        TexAcc qstart = low->tex_q, qend = low->tex_q;
    #elif defined(INTERPOLATE_COLORS)
        const RGB high_rgb = rgbColor(high->c);
        const RGB middle_rgb = rgbColor(middle->c);
        const RGB low_rgb = rgbColor(low->c);

        const TriFix dr_upper = TriFix(high_rgb.r - middle_rgb.r) / height_upper;
        const TriFix dg_upper = TriFix(high_rgb.g - middle_rgb.g) / height_upper;
        const TriFix db_upper = TriFix(high_rgb.b - middle_rgb.b) / height_upper;

        const TriFix dr_lower = TriFix(middle_rgb.r - low_rgb.r) / height_lower;
        const TriFix dg_lower = TriFix(middle_rgb.g - low_rgb.g) / height_lower;
        const TriFix db_lower = TriFix(middle_rgb.b - low_rgb.b) / height_lower;

        const TriFix dr_far = TriFix(high_rgb.r - low_rgb.r) / height_far;
        const TriFix dg_far = TriFix(high_rgb.g - low_rgb.g) / height_far;
        const TriFix db_far = TriFix(high_rgb.b - low_rgb.b) / height_far;

        TriFix rstart = low_rgb.r, rend = low_rgb.r;
        TriFix gstart = low_rgb.g, gend = low_rgb.g;
        TriFix bstart = low_rgb.b, bend = low_rgb.b;
    #endif

    int y = low_y;
    TriFix xstart = low->x, zstart = low->z, xend = low->x, zend = low->z;

    //Vertical clipping
    if(y < 0)
    {
        const int diff = -y;
        int diff_lower = diff;
        int diff_upper = 0;
        if(diff_lower > height_lower)
        {
            diff_lower = height_lower;
            diff_upper = diff - diff_lower;
        }

        y = 0;

        xstart += dx_far * diff;
        zstart += dz_far * diff;
        xend += dx_lower * diff_lower;
        zend += dz_lower * diff_lower;
        xend += dx_upper * diff_upper;
        zend += dz_upper * diff_upper;

        #ifdef TEXTURE_SUPPORT
            uqstart += duq_far * diff;
            vqstart += dvq_far * diff;
            qstart += dq_far * diff;
            uqend += duq_lower * diff_lower;
            vqend += dvq_lower * diff_lower;
            qend += dq_lower * diff_lower;
            uqend += duq_upper * diff_upper;
            vqend += dvq_upper * diff_upper;
            qend += dq_upper * diff_upper;
        #elif defined(INTERPOLATE_COLORS)
            rstart += dr_far * diff;
            gstart += dg_far * diff;
            bstart += db_far * diff;
            rend += dr_lower * diff_lower;
            gend += dg_lower * diff_lower;
            bend += db_lower * diff_lower;
            rend += dr_upper * diff_upper;
            gend += dg_upper * diff_upper;
            bend += db_upper * diff_upper;
        #endif
    }

    if(high_y >= SCREEN_HEIGHT)
        high_y = SCREEN_HEIGHT - 1;

    int pitch = y * SCREEN_WIDTH;
    decltype(z_buffer) z_buf_line = z_buffer + pitch;
    decltype(screen) screen_buf_line = screen + pitch;

    TriFix dx_current = dx_lower, dz_current = dz_lower;
#ifdef TEXTURE_SUPPORT
    TexAcc duq_current = duq_lower, dvq_current = dvq_lower, dq_current = dq_lower;
#elif defined(INTERPOLATE_COLORS)
    TriFix dr_current = dr_lower, dg_current = dg_lower, db_current = db_lower;
#endif

    if(__builtin_expect(y > middle_y, false))
    {
        dx_current = dx_upper;
        dz_current = dz_upper;

        #ifdef TEXTURE_SUPPORT
            duq_current = duq_upper;
            dvq_current = dvq_upper;
            dq_current = dq_upper;
        #elif defined(INTERPOLATE_COLORS)
            dr_current = dr_upper;
            dg_current = dg_upper;
            db_current = db_upper;
        #endif
    }

    #ifdef TEXTURE_SUPPORT
        //Stack access is faster
        TEXTURE loc_texture = *texture;
    #endif

    //If xstart will get smaller than xend
    if(dx_lower < dx_far)
        goto otherway;

    for(; y <= high_y; y += 1, z_buf_line += SCREEN_WIDTH, screen_buf_line += SCREEN_WIDTH)
    {
        const int x1 = xstart, x2 = xend;
        const int line_width = x2 - x1;
        if(__builtin_expect(line_width >= 1, true))
        {
            const auto reciprocal = ngl_raster::widthReciprocal(line_width);
            Fix<16, int32_t> inv_l;
            inv_l.value = reciprocal.q16;
            const TriFix dz = (zend - zstart) * inv_l;
            TriFix z = zstart;

            #ifdef TEXTURE_SUPPORT
                TexAcc inv_tex;
                inv_tex.value = reciprocal.q24;
                const TexAcc duq = (uqend - uqstart) * inv_tex;
                const TexAcc dvq = (vqend - vqstart) * inv_tex;
                const TexAcc dq = (qend - qstart) * inv_tex;
                TexAcc uq = uqstart, vq = vqstart, q = qstart;
                const bool constant_depth = dq.value == 0;
                const uint64_t row_q24 = constant_depth ? texelReciprocalQ24(q) : 0;
            #elif defined(INTERPOLATE_COLORS)
                const TriFix dr = (rend - rstart) * inv_l;
                const TriFix dg = (gend - gstart) * inv_l;
                const TriFix db = (bend - bstart) * inv_l;

                TriFix r = rstart, g = gstart, b = bstart;
            #endif

#ifdef TEXTURE_SUPPORT
            decltype(z_buffer) z_buf = z_buf_line + x1;
            decltype(screen) screen_buf = screen_buf_line + x1;
            int x = x1;
            while(x <= x2)
            {
                // Correct UVs at short span endpoints, then interpolate within
                // the span. This avoids reciprocal division for every pixel.
                const int span = std::min(8, x2 - x + 1);
                const int span_steps = span - 1;
                const TexAcc q_end = q + dq * span_steps;
                const TexAcc uq_end = uq + duq * span_steps;
                const TexAcc vq_end = vq + dvq * span_steps;
                TexAcc u_start_acc, v_start_acc, u_end_acc, v_end_acc;
                const uint64_t start_q24 = constant_depth ? row_q24 : texelReciprocalQ24(q);
                texelOverPairWithReciprocal(uq, vq, q, start_q24, u_start_acc, v_start_acc);
                TexFix du, dv;
                if(span_steps)
                {
                    const uint64_t end_q24 = constant_depth ? row_q24 : texelReciprocalQ24(q_end);
                    texelOverPairWithReciprocal(uq_end, vq_end, q_end, end_q24, u_end_acc, v_end_acc);
                    const TexFix u_delta = TexFix(u_end_acc) - TexFix(u_start_acc);
                    const TexFix v_delta = TexFix(v_end_acc) - TexFix(v_start_acc);
                    // Full spans are common. Constant-division code avoids
                    // a software divide for each axis on ARM9.
                    du = span_steps == 7 ? u_delta / 7 : u_delta / span_steps;
                    dv = span_steps == 7 ? v_delta / 7 : v_delta / span_steps;
                }
                TexFix u = TexFix(u_start_acc), v = TexFix(v_start_acc);

                for(int i = 0; i < span; ++i, ++x, ++z_buf, ++screen_buf)
                {
                    if(__builtin_expect(TriFix(*z_buf) > z, true))
                    {
                        const int tex_x = clampTextureTexel(static_cast<int>(u.floor()), static_cast<int>(loc_texture.width));
                        const int tex_y = clampTextureTexel(static_cast<int>(v.floor()), static_cast<int>(loc_texture.height));
                        COLOR c = loc_texture.bitmap[tex_x + tex_y*loc_texture.width];
                        #ifdef TRANSPARENCY
                            if(__builtin_expect(c != 0x0000, 1))
                            {
                                *screen_buf = c;
                                *z_buf = z;
                            }
                        #else
                            *screen_buf = c;
                            *z_buf = z;
                        #endif
                    }
                    u += du;
                    v += dv;
                    z += dz;
                }

                // The next span starts one pixel after this span's endpoint.
                // Avoid three redundant 64-bit accumulations for every pixel.
                uq = uq_end + duq;
                vq = vq_end + dvq;
                q = q_end + dq;
            }
#else
            decltype(z_buffer) z_buf = z_buf_line + x1;
            decltype(screen) screen_buf = screen_buf_line + x1;
            for(int x = x1; x <= x2; x += 1, ++z_buf, ++screen_buf)
            {
                if(__builtin_expect(TriFix(*z_buf) > z, true))
                {
                    #ifdef INTERPOLATE_COLORS
                        *screen_buf = colorRGB(r, g, b);
                    #else
                        *screen_buf = low->c;
                    #endif
                    *z_buf = z;
                }

                #ifdef INTERPOLATE_COLORS
                    r += dr;
                    g += dg;
                    b += db;
                #endif
                z += dz;
            }
#endif
        }

        xstart += dx_far;
        zstart += dz_far;

        xend += dx_current;
        zend += dz_current;

        #ifdef TEXTURE_SUPPORT
                uqstart += duq_far;
                vqstart += dvq_far;
                qstart += dq_far;
                uqend += duq_current;
                vqend += dvq_current;
                qend += dq_current;
        #elif defined(INTERPOLATE_COLORS)
                rstart += dr_far;
                gstart += dg_far;
                bstart += db_far;

                rend += dr_current;
                gend += dg_current;
                bend += db_current;
        #endif

        if(__builtin_expect(y == middle_y, false))
        {
            dx_current = dx_upper;
            dz_current = dz_upper;

            #ifdef TEXTURE_SUPPORT
                duq_current = duq_upper;
                dvq_current = dvq_upper;
                dq_current = dq_upper;
            #elif defined(INTERPOLATE_COLORS)
                dr_current = dr_upper;
                dg_current = dg_upper;
                db_current = db_upper;
            #endif
        }
    }

    return;

    otherway:
    for(; y <= high_y; y += 1, screen_buf_line += SCREEN_WIDTH, z_buf_line += SCREEN_WIDTH)
    {
        const int x1 = xend, x2 = xstart;
        const int line_width = x1 - x2;
        if(__builtin_expect(line_width <= -1, true))
        {
            const auto reciprocal = ngl_raster::widthReciprocal(line_width);
            Fix<16, int32_t> inv_l;
            inv_l.value = reciprocal.q16;
            //Here are the differences
            const TriFix dz = (zend - zstart) * inv_l;
            TriFix z = zend;

            #ifdef TEXTURE_SUPPORT
                TexAcc inv_tex;
                inv_tex.value = reciprocal.q24;
                const TexAcc duq = (uqend - uqstart) * inv_tex;
                const TexAcc dvq = (vqend - vqstart) * inv_tex;
                const TexAcc dq = (qend - qstart) * inv_tex;
                TexAcc uq = uqend, vq = vqend, q = qend;
                const bool constant_depth = dq.value == 0;
                const uint64_t row_q24 = constant_depth ? texelReciprocalQ24(q) : 0;
            #elif defined(INTERPOLATE_COLORS)
                const TriFix dg = (gend - gstart) * inv_l;
                const TriFix db = (bend - bstart) * inv_l;
                const TriFix dr = (rend - rstart) * inv_l;

                TriFix r = rend, g = gend, b = bend;
            #endif

#ifdef TEXTURE_SUPPORT
            decltype(z_buffer) z_buf = z_buf_line + x1;
            decltype(screen) screen_buf = screen_buf_line + x1;
            int x = x1;
            while(x <= x2)
            {
                // Correct UVs at short span endpoints, then interpolate within
                // the span. This avoids reciprocal division for every pixel.
                const int span = std::min(8, x2 - x + 1);
                const int span_steps = span - 1;
                const TexAcc q_end = q + dq * span_steps;
                const TexAcc uq_end = uq + duq * span_steps;
                const TexAcc vq_end = vq + dvq * span_steps;
                TexAcc u_start_acc, v_start_acc, u_end_acc, v_end_acc;
                const uint64_t start_q24 = constant_depth ? row_q24 : texelReciprocalQ24(q);
                texelOverPairWithReciprocal(uq, vq, q, start_q24, u_start_acc, v_start_acc);
                TexFix du, dv;
                if(span_steps)
                {
                    const uint64_t end_q24 = constant_depth ? row_q24 : texelReciprocalQ24(q_end);
                    texelOverPairWithReciprocal(uq_end, vq_end, q_end, end_q24, u_end_acc, v_end_acc);
                    const TexFix u_delta = TexFix(u_end_acc) - TexFix(u_start_acc);
                    const TexFix v_delta = TexFix(v_end_acc) - TexFix(v_start_acc);
                    // Full spans are common. Constant-division code avoids
                    // a software divide for each axis on ARM9.
                    du = span_steps == 7 ? u_delta / 7 : u_delta / span_steps;
                    dv = span_steps == 7 ? v_delta / 7 : v_delta / span_steps;
                }
                TexFix u = TexFix(u_start_acc), v = TexFix(v_start_acc);

                for(int i = 0; i < span; ++i, ++x, ++z_buf, ++screen_buf)
                {
                    if(__builtin_expect(TriFix(*z_buf) > z, true))
                    {
                        const int tex_x = clampTextureTexel(static_cast<int>(u.floor()), static_cast<int>(loc_texture.width));
                        const int tex_y = clampTextureTexel(static_cast<int>(v.floor()), static_cast<int>(loc_texture.height));
                        COLOR c = loc_texture.bitmap[tex_x + tex_y*loc_texture.width];
                        #ifdef TRANSPARENCY
                            if(__builtin_expect(c != 0x0000, 1))
                            {
                                *screen_buf = c;
                                *z_buf = z;
                            }
                        #else
                            *screen_buf = c;
                            *z_buf = z;
                        #endif
                    }
                    u += du;
                    v += dv;
                    z += dz;
                }

                // The next span starts one pixel after this span's endpoint.
                // Avoid three redundant 64-bit accumulations for every pixel.
                uq = uq_end + duq;
                vq = vq_end + dvq;
                q = q_end + dq;
            }
#else
            decltype(z_buffer) z_buf = z_buf_line + x1;
            decltype(screen) screen_buf = screen_buf_line + x1;
            for(int x = x1; x <= x2; x += 1, ++z_buf, ++screen_buf)
            {
                if(__builtin_expect(TriFix(*z_buf) > z, true))
                {
                    #ifdef INTERPOLATE_COLORS
                        *screen_buf = colorRGB(r, g, b);
                    #else
                        *screen_buf = low->c;
                    #endif
                    *z_buf = z;
                }

                #ifdef INTERPOLATE_COLORS
                    r += dr;
                    g += dg;
                    b += db;
                #endif
                z += dz;
            }
#endif
        }

        xstart += dx_far;
        zstart += dz_far;

        xend += dx_current;
        zend += dz_current;

        #ifdef TEXTURE_SUPPORT
                uqstart += duq_far;
                vqstart += dvq_far;
                qstart += dq_far;

                uqend += duq_current;
                vqend += dvq_current;
                qend += dq_current;
        #elif defined(INTERPOLATE_COLORS)
                rstart += dr_far;
                gstart += dg_far;
                bstart += db_far;

                rend += dr_current;
                gend += dg_current;
                bend += db_current;
        #endif

        if(__builtin_expect(y == middle_y, false))
        {
            dx_current = dx_upper;
            dz_current = dz_upper;

            #ifdef TEXTURE_SUPPORT
                duq_current = duq_upper;
                dvq_current = dvq_upper;
                dq_current = dq_upper;
            #elif defined(INTERPOLATE_COLORS)
                dr_current = dr_upper;
                dg_current = dg_upper;
                db_current = db_upper;
            #endif
        }
    }
}
