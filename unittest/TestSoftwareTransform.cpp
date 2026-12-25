// Copyright (c) 2026- PPSSPP Project.

// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, version 2.0 or later versions.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License 2.0 for more details.

// A copy of the GPL 2.0 should have been included with the program.
// If not, see http://www.gnu.org/licenses/

// Official git repository and contact information can be found at
// https://github.com/hrydgard/ppsspp and http://www.ppsspp.org/.

#include <cstdio>
#include <cstring>
#include <vector>

#include "GPU/Common/SoftwareTransformCommon.h"
#include "GPU/Common/VertexDecoderCommon.h"
#include "GPU/Common/VertexReader.h"
#include "GPU/Math3D.h"
#include "unittest/UnitTest.h"

// Checks TransformUnlit against the same steps as RunSoftwareTransform's loop for all kinds of vertices, bit by bit.
bool TestTransformUnlit() {
	u32 state = 0x9E3779B9;
	auto next = [&]() {
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state;
	};
	auto nextFloat = [&](float range) {
		return ((float)(next() & 0xFFFFFF) / (float)0x800000 - 1.0f) * range;
	};

	constexpr int COUNT = 259;
	for (int round = 0; round < 64; round++) {
		const bool hasUV = (round & 1) != 0;
		const bool hasColor = (round & 2) != 0;
		const bool hasNormal = (round & 4) != 0;

		DecVtxFormat fmt{};
		int offset = 0;
		if (hasUV) {
			fmt.uvfmt = DEC_FLOAT_2;
			fmt.uvoff = offset;
			offset += 8;
		}
		if (hasColor) {
			fmt.c0fmt = DEC_U8_4;
			fmt.c0off = offset;
			offset += 4;
		}
		if (hasNormal) {
			fmt.nrmfmt = DEC_S8_3;
			fmt.nrmoff = offset;
			offset += 4;
		}
		fmt.posoff = offset;
		fmt.stride = offset + 12;
		if (!CanTransformUnlit(fmt)) {
			printf("Format not accepted\n");
			return false;
		}

		std::vector<u8> decoded(fmt.stride * COUNT + 16);
		for (int i = 0; i < COUNT; i++) {
			u8 *vert = decoded.data() + i * fmt.stride;
			if (hasUV) {
				const float uv[2] = {nextFloat(4.0f), nextFloat(4.0f)};
				memcpy(vert + fmt.uvoff, uv, sizeof(uv));
			}
			if (hasColor) {
				// All values of a component come by.
				const u32 color = (next() & 0xFFFFFF00) | (i & 0xFF);
				memcpy(vert + fmt.c0off, &color, sizeof(color));
			}
			const float pos[3] = {nextFloat(1000.0f), nextFloat(1000.0f), nextFloat(1000.0f)};
			memcpy(vert + fmt.posoff, pos, sizeof(pos));
		}

		// Vec3ByMatrix43 reads four floats at a time.
		float world[16]{}, view[16]{}, proj[16];
		for (int i = 0; i < 12; i++) {
			world[i] = nextFloat(3.0f);
			view[i] = nextFloat(3.0f);
		}
		for (float &f : proj) {
			f = nextFloat(3.0f);
		}

		UnlitTransformParams params{};
		params.world = world;
		params.view = view;
		params.proj = proj;
		params.fogEnd = nextFloat(100.0f);
		params.fogSlope = nextFloat(1.0f);
		params.uScale = nextFloat(2.0f);
		params.vScale = nextFloat(2.0f);
		params.constColor = next();

		std::vector<TransformedVertex> result(COUNT + 1);
		memset((void *)result.data(), 0xCD, result.size() * sizeof(TransformedVertex));
		TransformUnlit(result.data(), decoded.data(), fmt, COUNT, params);

		VertexReader reader(decoded.data(), fmt, 0);
		for (int i = 0; i < COUNT; i++) {
			reader.Goto(i);
			float pos[3], out[3], v[3], ruv[2] = {0.0f, 0.0f};
			reader.ReadPosNonThrough(pos);
			if (reader.hasUV()) {
				reader.ReadUV(ruv);
			}
			Vec4f color = Vec4f::FromRGBA(params.constColor);
			if (reader.hasColor0()) {
				reader.ReadColor0(color.AsArray());
			}
			TransformedVertex expected{};
			Vec3ByMatrix43(out, pos, world);
			Vec3ByMatrix43(v, out, view);
			Vec3ByMatrix44(expected.pos, v, proj);
			expected.u = ruv[0] * params.uScale;
			expected.v = ruv[1] * params.vScale;
			expected.uv_w = 1.0f;
			expected.fog = (v[2] + params.fogEnd) * params.fogSlope;
			expected.color0_32 = color.ToRGBA();
			expected.color1_32 = 0;
			if (memcmp(&expected, &result[i], sizeof(expected)) != 0) {
				printf("Round %d, vertex %d: got (%f, %f, %f, %f) %08x, expected (%f, %f, %f, %f) %08x\n", round, i,
					result[i].x, result[i].y, result[i].z, result[i].pos_w, result[i].color0_32,
					expected.x, expected.y, expected.z, expected.pos_w, expected.color0_32);
				return false;
			}
		}
		if (result[COUNT].color0_32 != 0xCDCDCDCD) {
			printf("Wrote past the end\n");
			return false;
		}
	}
	return true;
}
