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
#include "llviewerprecompiledheaders.h"

#include "fsrender/post/fslensflare.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fstargetutil.h" // render-architecture: shared target (re)allocation
        const FSTargetResult result = fsEnsureTarget(target, width, height, format, true);
        made = result == FSTargetResult::Allocated;
        return result != FSTargetResult::Failed;
        fsDeleteTarget(target);
    fsDrawScreenTriangle(tri);
    fsDrawScreenTriangle(tri);
    fsDrawScreenTriangle(tri);
    fsDrawScreenTriangle(tri);
    gFSLensFlarePrepareProgram.unbind();
