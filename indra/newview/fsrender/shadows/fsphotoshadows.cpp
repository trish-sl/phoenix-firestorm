 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 * $/LicenseInfo$
 */

#include "fsrender/shadows/fsphotoshadows.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsrendermath.h" // render-architecture: fsHalton
#include "fsrender/core/fstargetutil.h" // render-architecture: shared target (re)allocation
        return fsEnsureTarget(target, width, height, GL_RGBA16F, true) != FSTargetResult::Reused;
        fsDeleteTarget(target);
            const F32 a = 2.f * fsHalton(sSample, 2) - 1.f;
            const F32 b = 2.f * fsHalton(sSample, 3) - 1.f;
            sTexelX = fsHalton(sSample, 5) - 0.5f;
            sTexelY = fsHalton(sSample, 7) - 0.5f;
            fsDrawScreenTriangle(screen_triangle);
            fsDrawScreenTriangle(screen_triangle);
