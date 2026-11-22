 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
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

// With GPU-driven drawing on (FSPerfGPUDriven), the GPU-driven alpha pass draws the splat and the accumulation as
// multi-draws.
    // Whether the splat and the accumulation may go through the GPU-driven alpha pass (inside a VBOIT pass only)
    // The same, deferred to the program's next bind (LLGLSLShader::fsDeferUniform4f), with this pass's values
    void deferUniforms(LLGLSLShader& shader);
    // are ignored), then buildSplatPrograms, which submits the copies with the load's other programs, and at the end
    // finishSplatPrograms, which waits for them. False from either: none was noted, or a copy failed to build; they
    // are all unloaded and the pass stays plain WBOIT (gFSAlphaVBOITShaders).
    bool finishSplatPrograms();
