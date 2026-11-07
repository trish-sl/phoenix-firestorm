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

// Batched deferred spotlights without a shadow: one instance per light, drawn as an oriented box
// around the part of its sphere in front of the projector's near plane
// faces of six vertices: -X, +X, -Y, +Y, -Z, +Z, mapped onto the light's box (vec4s 10-13).
#define FS_SPOT_VEC4_PER_LIGHT 14
    // [8] proj_origin, proj_ambiance, [9] proj_focus, proj_lod, proj_ambient_lod,
    vec3 box_center = fs_spot_data[k + 10].xyz;
    vec3 box_x = fs_spot_data[k + 11].xyz;
    vec3 box_y = fs_spot_data[k + 12].xyz;
    vec3 box_z = fs_spot_data[k + 13].xyz;

        int face = gl_VertexID / 6;
        int axis = face / 2;
