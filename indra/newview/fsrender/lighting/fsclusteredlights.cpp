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

#include "llviewerprecompiledheaders.h"

#include "fsrender/lighting/fsclusteredlights.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/shadows/fspointlightshadows.h"
#include "fsrender/environment/fswindfield.h"
bool FSClusteredLights::begin(const glm::mat4& modelview, const glm::mat4& projection, U32 width, U32 height, bool probe)
    mProbe = probe;
    if (probe)
    {   // a probe face's lights are no main view frame's: prepareScatter must not take them
        mFrame = U32_MAX;
    }
    const bool scatter = !probe && scatterWanted();
    mFrame = probe ? U32_MAX : LLFrameTimer::getFrameCount();
    // The glow's tile lists are binned with the clusters, while the lights are at hand (not for
    // a probe face, which has no glow)
    mTileLists = !mProbe && scatterWanted();
    fsDrawScreenTriangle(screen_tri);
        fsDrawScreenTriangle(screen_tri);
    LLEnvironment& environment = LLEnvironment::instance();
    LLSettingsSky::ptr_t psky = environment.getCurrentSky();
