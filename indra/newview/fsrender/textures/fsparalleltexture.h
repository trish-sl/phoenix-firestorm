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
    F32 mDistanceScale = 0.f; // FSTextureBiasDistanceScale: per metre, 0 when off
    // stock rule), or with FSTextureBiasRamp a smooth part of it (bias_level is biasLevel()), and at least
    // (desired_bias - 1) * (1 + distance * FSTextureBiasDistanceScale) as the Alchemy viewer does, so far faces
    // distance is the face's distance from the camera in metres (LLFace::getFSCameraDistance()).
    F32 faceDivisor(bool in_view, F32 importance, F32 vsize_bias, F32 bias_level, F32 desired_bias, F32 distance,
                    F32 max_discard) const;
