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

    // probe: a reflection probe face (FSPerfProbeFastLights) with its own camera and target: shading
    // only, no glow, and the lists the main view's glow reads later in the frame stay out of it.
    bool begin(const glm::mat4& modelview, const glm::mat4& projection, U32 width, U32 height, bool probe = false);
    bool mProbe = false;                // collecting for a reflection probe face
    U32 mFrame = 0;                     // frame of the last begin() that collected for the main view
