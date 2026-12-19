#pragma once
#include <cmath>
#include <cstdint>

namespace Net {
// Per simulation tick, not per second. Six signed 10-bit fields; bits 60..62
// carry negative turn, positive turn and motive. Zero is an idle sample.
struct MotionSample {
	float vx, vy, vz, ax, ay, az;
	int turn;
	bool motive;
	static uint64_t field(float value, float scale) {
		if (!std::isfinite(value)) return 0;
		const float q = std::round(value * scale);
		return uint64_t(q < -512 ? -512 : q > 511 ? 511 : int(q)) & 1023u;
	}
	uint64_t pack() const {
		return field(vx,16) | (field(vy,16)<<10) | (field(vz,16)<<20) |
			(field(ax,128)<<30) | (field(ay,128)<<40) | (field(az,128)<<50) |
			(uint64_t(turn<0 ? 1 : turn>0 ? 2 : 0)<<60) | (uint64_t(motive)<<62);
	}
	static MotionSample unpack(uint64_t word) {
		auto read = [word](int shift, float scale) {
			int q = int((word>>shift) & 1023u);
			return (q >= 512 ? q-1024 : q) / scale;
		};
		const int direction = int((word>>60)&3u);
		return {read(0,16),read(10,16),read(20,16),read(30,128),read(40,128),read(50,128),
			direction==1 ? -1 : direction==2 ? 1 : 0, bool((word>>62)&1u)};
	}
};
}
