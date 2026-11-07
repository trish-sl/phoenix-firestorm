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

    // FSPerfDeepSnowNodeRate: what the last bake was placed by (all bytes set: compared whole), and when it ran
    struct NodeKey
    {
        F32 mGeom[16] {};
        U32 mSerial[4] {};
    };
    NodeKey mNodesKey;
    F64 mNodesBaked = 0.0;
