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
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "fsrender/core/fsgpu.h"

// camera is inside, and draws each group with one instanced call per ~70 lights.
//
// The volume drawn is not the stock box (a cube of the light's radius around the prim) but an
// oriented box around only what the light can reach: the part of that sphere in front of the
// projector's near plane (see add()). The near plane lies past the sphere's centre, so this is
// under half the stock box, and the shading behind the projector is skipped.
// stock LEQUAL depth test, as the stock box path. Lights the camera is inside of (within the
// box grown by 0.2 m, the stock rule's margin; decided here against the tight box, not by the
// caller) would each be a full screen pass on the stock path; here they draw every face of
// their box with GEQUAL and depth clamping, so only the pixels whose surface lies inside the
// box are shaded. See flush() for why that drops no pixel the stock pass lights. Shadowed
// lights keep the stock paths untouched.
    static constexpr U32 FS_VEC4_PER_LIGHT = 14;
    glm::mat4                 mInvView;         // inverse of the modelview at begin(), for add()
                                                // (its translation is the camera, agent space)
    FSGPUBuffer               mUBO;
