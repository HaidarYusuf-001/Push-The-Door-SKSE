// Tes matematika arah ayun. Build: cl /std:c++20 /EHsc /I src tests\swing_test.cpp
#include "SwingMath.h"
#include <cstdio>
#include <initializer_list>

using namespace swing;

static Mat3 Yaw(float a)
{
	Mat3 r;
	r.m[0][0] = std::cos(a);
	r.m[0][1] = -std::sin(a);
	r.m[1][0] = std::sin(a);
	r.m[1][1] = std::cos(a);
	return r;
}

int main()
{
	int fail = 0, total = 0;
	const Vec3 up{ 0, 0, 1 };
	// semua kombinasi: arah daun pintu, arah hadap, arah animasi, sisi aktor
	for (float facing = 0.0f; facing < 6.28f; facing += 0.37f) {
		for (float leafX : { 64.0f, -64.0f }) {
			for (float open : { 1.6f, -1.6f }) {
				for (float actorSide : { 100.0f, -100.0f }) {
					Pose rest{ Yaw(facing), { 10, 20, 0 }, 1.0f };
					const Vec3 leaf{ leafX, 0, 60 };
					Vec3 n;
					if (!DoorNormal(rest, leaf, up, n)) return 2;
					const Vec3 actor = rest.pos + rest.rot * Vec3{ leafX, actorSide, 0 };
					Pose now = rest;
					now.rot = Yaw(open) * rest.rot;
					Pose result = SwingsTowardActor(rest, now, leaf, n, actor) ? Mirror(rest, now, &n) : now;
					// hasil akhir harus selalu berada di sisi berlawanan dari aktor
					const float doorSide = (result.rot * leaf).Dot(n);
					const float aSide = (actor - (rest.pos + rest.rot * leaf)).Dot(n);
					++total;
					if (!(doorSide * aSide < 0.0f) || !IsVerticalSwing(Delta(rest, result), up)) ++fail;
				}
			}
		}
	}
	// trapdoor / gagang (sumbu horizontal) tidak boleh dianggap pintu ayun, sekecil apa pun sudutnya
	for (float deg : { 1.0f, 5.0f, 8.0f, 45.0f, 90.0f }) {
		const float a = deg * 0.0174533f;
		Mat3 x;
		x.m[1][1] = std::cos(a);
		x.m[1][2] = -std::sin(a);
		x.m[2][1] = std::sin(a);
		x.m[2][2] = std::cos(a);
		Mat3 y;
		y.m[0][0] = std::cos(a);
		y.m[0][2] = std::sin(a);
		y.m[2][0] = -std::sin(a);
		y.m[2][2] = std::cos(a);
		total += 3;
		if (IsVerticalSwing(x, up)) ++fail;
		if (IsVerticalSwing(y, up)) ++fail;
		if (!IsVerticalSwing(Yaw(a), up)) ++fail;
	}
	std::printf("%d/%d lulus\n", total - fail, total);
	return fail ? 1 : 0;
}
